// SPDX-License-Identifier: GPL-3.0-only
package com.uskali.twirl

import java.io.ByteArrayOutputStream
import java.nio.ByteBuffer
import java.nio.ByteOrder

/**
 * A backup: the FM-1's Twirl records exactly as they were in its flash, so they can be written back as they were.
 * The file (".twirl"), little-endian:
 *   "TWIRLBK1", u32 1 (version), i64 when (ms since 1970), u16 n + n bytes of UTF-8 (what HELLO said, e.g.
 *   "TWIRL 0.2"), u32 the settings' address, u32 the slots' address, u8 slot count,
 *   then the settings and each slot: u32 n + n bytes (the record, header included; 0 = nothing there)
 */
class BackupFile(
    val whenMs: Long,
    val firmware: String,
    val settingsAt: Int,
    val slotsAt: Int,
    val settings: ByteArray?,            // the settings record (header included), or null
    val slots: List<ByteArray?>,         // Store.NSLOT records (header included), null where nothing was saved
) {
    /** The open song and the lessons done, as the settings say (0, 0 when they are not there) */
    val cur: Int get() = Store.recordData(settings, Store.STORE_MAGIC, Store.SECTOR_MAX)?.let { if (it.size >= 6 && Store.le(it, 0) == Store.SET_VER) it[4].toInt() and 0xFF else 0 } ?: 0

    fun songData(i: Int): ByteArray? = Store.recordData(slots.getOrNull(i), Store.SLOT_MAGIC, Store.SLOT_MAX)
    fun song(i: Int): Song? = Song.parse(songData(i))
    val songCount: Int get() = (0 until Store.NSLOT).count { song(it) != null }

    /** Same songs and settings as another backup (when it was made does not count) */
    fun sameAs(o: BackupFile?): Boolean =
        o != null && eq(settings, o.settings) && slots.size == o.slots.size && slots.indices.all { eq(slots[it], o.slots[it]) }

    private fun eq(a: ByteArray?, b: ByteArray?) = (a == null && b == null) || (a != null && b != null && a.contentEquals(b))

    fun toBytes(): ByteArray {
        val o = ByteArrayOutputStream()
        fun u32(v: Int) = o.write(ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN).putInt(v).array())
        fun blob(b: ByteArray?) { u32(b?.size ?: 0); if (b != null) o.write(b) }
        o.write(MAGIC)
        u32(1)
        o.write(ByteBuffer.allocate(8).order(ByteOrder.LITTLE_ENDIAN).putLong(whenMs).array())
        val name = firmware.toByteArray(Charsets.UTF_8)
        o.write(ByteBuffer.allocate(2).order(ByteOrder.LITTLE_ENDIAN).putShort(name.size.toShort()).array())
        o.write(name)
        u32(settingsAt); u32(slotsAt)
        o.write(slots.size)
        blob(settings)
        for (s in slots) blob(s)
        return o.toByteArray()
    }

    /**
     * The storage file the firmware's computer harness reads (tests/host.c, DINGHY_STORE): the settings, the blobs
     * and the slots, each [used][length, 3 bytes][the data, padded to the most it can hold]. The settings are made
     * so that song [open] is the open one and no lesson starts by itself.
     */
    fun hostStore(open: Int): ByteArray {
        val setSz = Store.SECTOR_MAX + 4
        val slotSz = Store.SLOT_MAX + 4
        val out = ByteArray(setSz + 8 * setSz + Store.NSLOT * slotSz)
        fun put(at: Int, data: ByteArray) {
            out[at] = 1
            out[at + 1] = data.size.toByte(); out[at + 2] = (data.size shr 8).toByte(); out[at + 3] = (data.size shr 16).toByte()
            System.arraycopy(data, 0, out, at + 4, data.size)
        }
        put(0, Store.settings(open, (1 shl Store.NLESSON) - 1))
        for (i in 0 until Store.NSLOT) songData(i)?.let { put(setSz + 8 * setSz + i * slotSz, it) }
        return out
    }

    companion object {
        private val MAGIC = "TWIRLBK1".toByteArray(Charsets.US_ASCII)
        const val EXT = ".twirl"

        fun fromBytes(b: ByteArray): BackupFile? = runCatching {
            val bb = ByteBuffer.wrap(b).order(ByteOrder.LITTLE_ENDIAN)
            val m = ByteArray(8); bb.get(m)
            if (!m.contentEquals(MAGIC) || bb.int != 1) return null
            val whenMs = bb.long
            val name = ByteArray(bb.short.toInt() and 0xFFFF); bb.get(name)
            val settingsAt = bb.int; val slotsAt = bb.int
            val n = bb.get().toInt() and 0xFF
            fun blob(): ByteArray? { val k = bb.int; if (k < 0 || k > Store.SLOT_BYTES) throw IllegalStateException(); return if (k == 0) null else ByteArray(k).also { bb.get(it) } }
            val settings = blob()
            val slots = (0 until n).map { blob() }
            BackupFile(whenMs, String(name, Charsets.UTF_8), settingsAt, slotsAt, settings, slots)
        }.getOrNull()

        /** The other way: what the harness saved (a store file) as a backup, as if read from an FM-1 (for tests) */
        fun fromHostStore(b: ByteArray, settingsAt: Int = 0x9D000, slotsAt: Int = 0xC2000): BackupFile {
            val setSz = Store.SECTOR_MAX + 4
            val slotSz = Store.SLOT_MAX + 4
            fun take(at: Int, magic: Int): ByteArray? {
                if (b[at].toInt() == 0) return null
                val n = (b[at + 1].toInt() and 0xFF) or ((b[at + 2].toInt() and 0xFF) shl 8) or ((b[at + 3].toInt() and 0xFF) shl 16)
                return Store.record(magic, b.copyOfRange(at + 4, at + 4 + n))
            }
            return BackupFile(0, "TWIRL host", settingsAt, slotsAt, take(0, Store.STORE_MAGIC),
                (0 until Store.NSLOT).map { take(setSz + 8 * setSz + it * slotSz, Store.SLOT_MAGIC) })
        }
    }
}

/**
 * What the firmware is told to do to play song [open] from start to end: wait for the opening screen to go, SEQ (the
 * song's screen, so PLAY plays the whole song), PLAY; PLAY again after [loops] times through, then let it ring.
 * A song shorter than half a minute goes round more than once: Spotify lists a file only when it is over 20 s.
 */
class RenderPlan(song: Song) {
    val loops: Int = maxOf(1, ((MIN_MS + song.ms - 1) / song.ms).toInt()).coerceAtMost(64)
    val playMs: Long = loops * song.ms
    val stopAt: Long = PLAY_AT + playMs
    val endAt: Long = stopAt + TAIL_MS

    fun script(): String = buildString {
        append("# Twirl for MustacheOS: the song, start to end\n")
        append("$SEQ_AT btn $BTN_SEQ\n")
        append("$PLAY_AT btn $BTN_PLAY\n")
        append("$stopAt btn $BTN_PLAY\n")
        append("$endAt end\n")
    }

    companion object {
        const val SEQ_AT = 2000L
        const val PLAY_AT = 2200L
        const val TAIL_MS = 2000L
        const val MIN_MS = 30_000L
        const val BTN_SEQ = 11
        const val BTN_PLAY = 12
        const val RATE = 44100
    }
}

/** A 16-bit stereo WAV, as the harness writes it: the samples, interleaved. */
class Pcm(val rate: Int, val channels: Int, val samples: ShortArray) {
    val frames: Int get() = samples.size / channels

    /** From [fromMs] on, the last [fadeMs] faded out */
    fun cut(fromMs: Long, fadeMs: Long): Pcm {
        val skip = (fromMs * rate / 1000).toInt().coerceIn(0, frames) * channels
        val s = samples.copyOfRange(skip, samples.size)
        val n = s.size / channels
        val fade = (fadeMs * rate / 1000).toInt().coerceAtMost(n)
        for (f in 0 until fade) {
            val g = f.toFloat() / fade
            for (c in 0 until channels) { val i = (n - 1 - f) * channels + c; s[i] = (s[i] * g).toInt().toShort() }
        }
        return Pcm(rate, channels, s)
    }

    fun peak(): Int = samples.maxOfOrNull { kotlin.math.abs(it.toInt()) } ?: 0

    companion object {
        fun readWav(b: ByteArray): Pcm? {
            if (b.size < 44 || String(b, 0, 4, Charsets.US_ASCII) != "RIFF" || String(b, 8, 4, Charsets.US_ASCII) != "WAVE") return null
            var p = 12
            var rate = 0; var ch = 0; var bits = 0
            while (p + 8 <= b.size) {
                val id = String(b, p, 4, Charsets.US_ASCII)
                val n = Store.le(b, p + 4)
                if (id == "fmt ") { ch = (b[p + 10].toInt() and 0xFF); rate = Store.le(b, p + 12); bits = b[p + 22].toInt() and 0xFF }
                if (id == "data") {
                    if (bits != 16 || ch < 1) return null
                    val len = minOf(n, b.size - p - 8) / 2
                    val s = ShortArray(len)
                    ByteBuffer.wrap(b, p + 8, len * 2).order(ByteOrder.LITTLE_ENDIAN).asShortBuffer().get(s)
                    return Pcm(rate, ch, s)
                }
                p += 8 + n + (n and 1)
            }
            return null
        }
    }

    fun toWav(): ByteArray {
        val data = samples.size * 2
        val bb = ByteBuffer.allocate(44 + data).order(ByteOrder.LITTLE_ENDIAN)
        bb.put("RIFF".toByteArray()).putInt(36 + data).put("WAVE".toByteArray())
        bb.put("fmt ".toByteArray()).putInt(16).putShort(1).putShort(channels.toShort()).putInt(rate)
            .putInt(rate * channels * 2).putShort((channels * 2).toShort()).putShort(16)
        bb.put("data".toByteArray()).putInt(data)
        bb.asShortBuffer().put(samples)
        return bb.array()
    }
}
