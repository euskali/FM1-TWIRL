// SPDX-License-Identifier: GPL-3.0-only
package com.uskali.twirl

import android.content.ContentValues
import android.content.Context
import android.media.MediaCodec
import android.media.MediaCodecInfo
import android.media.MediaFormat
import android.media.MediaMuxer
import android.media.MediaScannerConnection
import android.os.Build
import android.os.Environment
import android.provider.MediaStore
import android.util.Log
import java.io.File
import java.security.MessageDigest
import java.util.concurrent.TimeUnit

/**
 * A song played by the Twirl firmware itself: the FM-1's code built for the player (libtwirlfm1.so, see
 * app/build.gradle.kts) is run with the backup as its storage and a script that opens the song and presses PLAY; out
 * comes the sound exactly as the FM-1 sends it over USB. Kept per song (by its bytes), so a second play is instant.
 */
class Renderer(private val ctx: Context) {
    private val exe = File(ctx.applicationInfo.nativeLibraryDir, "libtwirlfm1.so")
    private val cache = File(ctx.cacheDir, "songs").apply { mkdirs() }

    val available: Boolean get() = exe.canExecute()

    fun cached(b: BackupFile, i: Int): File? = file(b, i)?.takeIf { it.isFile }

    private fun file(b: BackupFile, i: Int): File? {
        val data = b.songData(i) ?: return null
        val md = MessageDigest.getInstance("SHA-1").digest(data)
        return File(cache, md.joinToString("") { "%02x".format(it) } + ".wav")
    }

    /** The song in slot [i] as a WAV file (start trimmed to PLAY, end faded), made once */
    fun render(b: BackupFile, i: Int): File {
        val song = b.song(i) ?: throw IllegalArgumentException("no song in place ${i + 1}")
        val out = file(b, i)!!
        if (out.isFile) return out
        val work = File(ctx.cacheDir, "render").apply { deleteRecursively(); mkdirs() }
        val plan = RenderPlan(song)
        val store = File(work, "store.bin").apply { writeBytes(b.hostStore(i)) }
        val script = File(work, "song.txt").apply { writeText(plan.script()) }
        val pb = ProcessBuilder(exe.path, File(work, "twirl").path, script.path).directory(work).redirectErrorStream(true)
        pb.environment()["DINGHY_STORE"] = store.path
        val p = pb.start()
        val log = p.inputStream.bufferedReader().readText()          // (drained, or the program blocks on a full pipe)
        if (!p.waitFor(3, TimeUnit.MINUTES)) { p.destroy(); throw IllegalStateException("the song took too long") }
        if (p.exitValue() != 0) { Log.w(TAG, log); throw IllegalStateException("the firmware stopped (${p.exitValue()})") }
        val pcm = Pcm.readWav(File(work, "twirl.wav").readBytes()) ?: throw IllegalStateException("no sound came out")
        val cut = pcm.cut(RenderPlan.PLAY_AT, 600)
        val tmp = File(cache, out.name + ".part")
        tmp.writeBytes(cut.toWav())
        tmp.renameTo(out)
        work.deleteRecursively()
        return out
    }

    companion object { const val TAG = "TwirlRender" }
}

/** A song into Music/Twirl as an .m4a (AAC), where Spotify's "Show audio files from this device" finds it. */
object Export {
    fun fileName(slot: Int) = "Twirl song ${slot + 1}.m4a"

    /** Writes the WAV [wav] as [name]; replaces an earlier file of that name. Returns where it went, for the user. */
    fun toMusic(ctx: Context, wav: File, name: String): String {
        val pcm = Pcm.readWav(wav.readBytes()) ?: throw IllegalStateException("bad sound file")
        return if (Build.VERSION.SDK_INT >= 29) {
            val r = ctx.contentResolver
            val coll = MediaStore.Audio.Media.getContentUri(MediaStore.VOLUME_EXTERNAL_PRIMARY)
            runCatching { r.delete(coll, "${MediaStore.MediaColumns.DISPLAY_NAME}=? AND ${MediaStore.MediaColumns.RELATIVE_PATH}=?", arrayOf(name, "Music/Twirl/")) }
            val v = ContentValues().apply {
                put(MediaStore.MediaColumns.DISPLAY_NAME, name)
                put(MediaStore.MediaColumns.MIME_TYPE, "audio/mp4")
                put(MediaStore.MediaColumns.RELATIVE_PATH, "Music/Twirl")
                put(MediaStore.Audio.Media.TITLE, name.removeSuffix(".m4a"))
                put(MediaStore.Audio.Media.ARTIST, "Twirl")
                put(MediaStore.MediaColumns.IS_PENDING, 1)
            }
            val uri = r.insert(coll, v) ?: throw IllegalStateException("could not make the file")
            r.openFileDescriptor(uri, "rw")!!.use { encode(pcm, MediaMuxer(it.fileDescriptor, MediaMuxer.OutputFormat.MUXER_OUTPUT_MPEG_4)) }
            r.update(uri, ContentValues().apply { put(MediaStore.MediaColumns.IS_PENDING, 0) }, null, null)
            "Music/Twirl/$name"
        } else {
            @Suppress("DEPRECATION")
            val dir = File(Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_MUSIC), "Twirl").apply { mkdirs() }
            val f = File(dir, name)
            f.delete()
            encode(pcm, MediaMuxer(f.path, MediaMuxer.OutputFormat.MUXER_OUTPUT_MPEG_4))
            MediaScannerConnection.scanFile(ctx, arrayOf(f.path), arrayOf("audio/mp4"), null)
            "Music/Twirl/$name"
        }
    }

    private fun encode(pcm: Pcm, mux: MediaMuxer) {
        val fmt = MediaFormat.createAudioFormat(MediaFormat.MIMETYPE_AUDIO_AAC, pcm.rate, pcm.channels).apply {
            setInteger(MediaFormat.KEY_AAC_PROFILE, MediaCodecInfo.CodecProfileLevel.AACObjectLC)
            setInteger(MediaFormat.KEY_BIT_RATE, 160_000)
            setInteger(MediaFormat.KEY_MAX_INPUT_SIZE, 16384)
        }
        val codec = MediaCodec.createEncoderByType(MediaFormat.MIMETYPE_AUDIO_AAC)
        codec.configure(fmt, null, null, MediaCodec.CONFIGURE_FLAG_ENCODE)
        codec.start()
        val info = MediaCodec.BufferInfo()
        val bytes = java.nio.ByteBuffer.allocate(pcm.samples.size * 2).order(java.nio.ByteOrder.LITTLE_ENDIAN)
        bytes.asShortBuffer().put(pcm.samples)
        val src = bytes.array()
        val frameBytes = pcm.channels * 2
        var inPos = 0
        var inDone = false
        var track = -1
        var muxing = false
        try {
            while (true) {
                if (!inDone) {
                    val ix = codec.dequeueInputBuffer(10_000)
                    if (ix >= 0) {
                        val buf = codec.getInputBuffer(ix)!!
                        buf.clear()
                        val n = minOf(buf.capacity() / frameBytes * frameBytes, src.size - inPos)
                        val us = inPos.toLong() / frameBytes * 1_000_000L / pcm.rate
                        if (n <= 0) {
                            codec.queueInputBuffer(ix, 0, 0, us, MediaCodec.BUFFER_FLAG_END_OF_STREAM)
                            inDone = true
                        } else {
                            buf.put(src, inPos, n)
                            codec.queueInputBuffer(ix, 0, n, us, 0)
                            inPos += n
                        }
                    }
                }
                val ox = codec.dequeueOutputBuffer(info, 10_000)
                when {
                    ox == MediaCodec.INFO_OUTPUT_FORMAT_CHANGED -> { track = mux.addTrack(codec.outputFormat); mux.start(); muxing = true }
                    ox >= 0 -> {
                        val out = codec.getOutputBuffer(ox)!!
                        if (info.flags and MediaCodec.BUFFER_FLAG_CODEC_CONFIG != 0) info.size = 0
                        if (info.size > 0 && muxing) {
                            out.position(info.offset); out.limit(info.offset + info.size)
                            mux.writeSampleData(track, out, info)
                        }
                        codec.releaseOutputBuffer(ox, false)
                        if (info.flags and MediaCodec.BUFFER_FLAG_END_OF_STREAM != 0) break
                    }
                }
            }
        } finally {
            runCatching { codec.stop() }; codec.release()
            if (muxing) runCatching { mux.stop() }
            mux.release()
        }
    }
}
