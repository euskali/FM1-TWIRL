// SPDX-License-Identifier: GPL-3.0-only
package com.uskali.twirl

import android.Manifest
import android.app.Activity
import android.app.AlertDialog
import android.content.Intent
import android.content.pm.PackageManager
import android.graphics.Typeface
import android.graphics.drawable.GradientDrawable
import android.media.AudioAttributes
import android.media.MediaPlayer
import android.media.midi.MidiDeviceInfo
import android.media.midi.MidiManager
import android.os.Build
import android.os.Bundle
import android.os.Handler
import android.os.HandlerThread
import android.os.Looper
import android.text.format.DateFormat
import android.util.Log
import android.util.TypedValue
import android.view.Gravity
import android.view.View
import android.view.ViewGroup
import android.widget.Button
import android.widget.ImageView
import android.widget.LinearLayout
import android.widget.ProgressBar
import android.widget.TextView
import android.widget.Toast
import java.io.File
import java.util.Date
import java.util.concurrent.Executors

/**
 * Twirl for MustacheOS: the FM-1's eight songs on the player. Plug the FM-1 in and its songs are backed up and shown;
 * tap one to hear it (the Twirl firmware itself plays it, see Renderer); Save to Spotify puts it in Music/Twirl.
 * Grown-ups: long-press the status line for the backups, and to put one back on the FM-1.
 */
class MainActivity : Activity() {
    private val ui = Handler(Looper.getMainLooper())
    private val midiThread = HandlerThread("midi").apply { start() }
    private val work = Executors.newSingleThreadExecutor()
    private lateinit var link: FmLink
    private lateinit var renderer: Renderer
    private lateinit var display: Typeface
    private lateinit var text: Typeface
    private lateinit var textBold: Typeface
    private lateinit var mono: Typeface

    private lateinit var title: TextView
    private lateinit var sub: TextView
    private lateinit var bar: ProgressBar
    private lateinit var tiles: List<SongTile>
    private lateinit var playBtn: Button
    private lateinit var saveBtn: Button
    private lateinit var status: TextView

    private var backup: BackupFile? = null
    private var picked = -1
    private var playing = -1
    private var player: MediaPlayer? = null
    private var busy = false
    private var fm1: MidiDeviceInfo? = null
    private var fm1Name = ""
    private var backedUpId = -1
    private var pendingSave = -1
    private var notice: String? = null          // why the instrument plugged in gave no songs (kept until one does)

    private val backups: File get() = File(filesDir, "backups").apply { mkdirs() }

    private val devices = object : MidiManager.DeviceCallback() {
        override fun onDeviceAdded(info: MidiDeviceInfo) { if (info.type == MidiDeviceInfo.TYPE_USB) ui.post { lookForFm1() } }
        override fun onDeviceRemoved(info: MidiDeviceInfo) {
            ui.post { if (fm1?.id == info.id || backedUpId == info.id) { fm1 = null; backedUpId = -1; notice = null; render() } }
        }
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        link = FmLink(this, Handler(midiThread.looper))
        renderer = Renderer(this)
        display = resources.getFont(R.font.unbounded)
        text = resources.getFont(R.font.atkinson_regular)
        textBold = resources.getFont(R.font.atkinson_bold)
        mono = resources.getFont(R.font.martian_mono)
        setContentView(build())
        backup = latestBackup()
        link.midi?.registerDeviceCallback(devices, ui)
        render()
    }

    override fun onResume() { super.onResume(); lookForFm1() }

    override fun onNewIntent(intent: Intent) { super.onNewIntent(intent); setIntent(intent); lookForFm1() }

    override fun onPause() { super.onPause(); stop() }

    override fun onDestroy() {
        link.midi?.unregisterDeviceCallback(devices)
        midiThread.quitSafely()
        work.shutdown()
        super.onDestroy()
    }

    // ---- the screen

    private fun dp(v: Float) = TypedValue.applyDimension(TypedValue.COMPLEX_UNIT_DIP, v, resources.displayMetrics).toInt()

    private fun label(size: Float, color: Int, face: Typeface, weight: Int = 0): TextView = TextView(this).apply {
        setTextSize(TypedValue.COMPLEX_UNIT_SP, size)
        setTextColor(color)
        typeface = face
        if (weight > 0) fontVariationSettings = "'wght' $weight"
        includeFontPadding = false
    }

    private fun pill(fill: Int, stroke: Int): GradientDrawable = GradientDrawable().apply {
        cornerRadius = dp(9f).toFloat()
        setColor(fill)
        if (stroke != 0) setStroke(dp(1.5f), stroke)
    }

    private fun button(text: String, filled: Boolean): Button = Button(this).apply {
        this.text = text
        isAllCaps = false
        typeface = textBold
        letterSpacing = 0.02f
        setTextSize(TypedValue.COMPLEX_UNIT_SP, 12f)
        setTextColor(if (filled) Ui.BG else Ui.TEXT)
        background = pill(if (filled) Ui.PLAY else Ui.BG, if (filled) 0 else Ui.OUTLINE)
        minHeight = 0; minWidth = 0; setPadding(0, 0, 0, 0)
        stateListAnimator = null
    }

    private fun build(): View {
        val root = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setBackgroundColor(Ui.BG)
            setPadding(dp(19f), dp(16f), dp(19f), 0)
        }
        // wordmark: the MustacheOS mark and TWIRL
        val head = LinearLayout(this).apply { orientation = LinearLayout.HORIZONTAL; gravity = Gravity.CENTER_VERTICAL }
        head.addView(ImageView(this).apply { setImageResource(R.drawable.ic_mark) }, LinearLayout.LayoutParams(dp(17f), dp(17f)))
        head.addView(label(8f, Ui.TEXT, display, 700).apply { text = "TWIRL"; letterSpacing = 0.06f },
            LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT).apply { marginStart = dp(6f) })
        root.addView(head)

        title = label(17f, Ui.TEXT, display, 700)
        root.addView(title, LinearLayout.LayoutParams(-1, -2).apply { topMargin = dp(18f) })
        sub = label(12f, Ui.TEXT_2, text)
        root.addView(sub, LinearLayout.LayoutParams(-1, -2).apply { topMargin = dp(6f) })
        bar = ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal).apply {
            progressTintList = android.content.res.ColorStateList.valueOf(Ui.PLAY)
            progressBackgroundTintList = android.content.res.ColorStateList.valueOf(Ui.OUTLINE)
            visibility = View.INVISIBLE
        }
        root.addView(bar, LinearLayout.LayoutParams(-1, dp(4f)).apply { topMargin = dp(8f) })

        // the eight songs, two to a row
        val grid = LinearLayout(this).apply { orientation = LinearLayout.VERTICAL }
        val all = ArrayList<SongTile>()
        for (row in 0 until 4) {
            val line = LinearLayout(this).apply { orientation = LinearLayout.HORIZONTAL }
            for (col in 0 until 2) {
                val t = SongTile(this, row * 2 + col, display, mono, text)
                t.setOnClickListener { tapped(t.slot) }
                all.add(t)
                line.addView(t, LinearLayout.LayoutParams(0, -1, 1f).apply { if (col == 1) marginStart = dp(6f) })
            }
            grid.addView(line, LinearLayout.LayoutParams(-1, 0, 1f).apply { if (row > 0) topMargin = dp(6f) })
        }
        tiles = all
        root.addView(grid, LinearLayout.LayoutParams(-1, 0, 1f).apply { topMargin = dp(10f) })

        val actions = LinearLayout(this).apply { orientation = LinearLayout.HORIZONTAL }
        playBtn = button("Play", true).apply { setOnClickListener { if (playing >= 0) stop() else if (picked >= 0) play(picked) } }
        saveBtn = button("Save to Spotify", false).apply { setOnClickListener { if (picked >= 0) save(picked) } }
        actions.addView(playBtn, LinearLayout.LayoutParams(0, -1, 1f))
        actions.addView(saveBtn, LinearLayout.LayoutParams(0, -1, 1f).apply { marginStart = dp(6f) })
        root.addView(actions, LinearLayout.LayoutParams(-1, dp(40f)).apply { topMargin = dp(10f) })

        status = label(8f, Ui.TEXT_MONO, mono).apply {
            gravity = Gravity.CENTER
            setPadding(0, dp(8f), 0, dp(10f))
            setOnLongClickListener { grownUps(); true }
        }
        root.addView(status, LinearLayout.LayoutParams(-1, -2))
        return root
    }

    private fun render() {
        val b = backup
        val count = b?.songCount ?: 0
        when {
            busy -> {}
            fm1 == null && notice != null -> { title.text = if (b == null) "Plug in your FM-1" else "My songs"; sub.text = notice }
            fm1 == null && b == null -> { title.text = "Plug in your FM-1"; sub.text = "Your songs come over the USB cable." }
            fm1 == null -> { title.text = "My songs"; sub.text = "$count ${if (count == 1) "song" else "songs"} · from ${whenText(b!!.whenMs)}" }
            else -> { title.text = "My songs"; sub.text = "$count ${if (count == 1) "song" else "songs"} · safe on this player" }
        }
        for (t in tiles) {
            t.song = b?.song(t.slot)
            t.picked = t.slot == picked
            t.playing = t.slot == playing
            t.openOnFm1 = b != null && b.cur == t.slot
        }
        val hasPick = picked >= 0 && b?.song(picked) != null
        playBtn.text = if (playing >= 0) "Stop" else "Play"
        playBtn.isEnabled = hasPick || playing >= 0
        playBtn.alpha = if (playBtn.isEnabled) 1f else 0.35f
        saveBtn.isEnabled = hasPick && !busy
        saveBtn.alpha = if (saveBtn.isEnabled) 1f else 0.35f
        status.text = buildString {
            append(if (link.midi == null) "no midi on this player" else if (fm1 != null) "fm-1 · ${fm1Name.lowercase()}" else "no fm-1")
            if (!renderer.available) append(" · player missing")
            append(" · v${BuildConfig.VERSION_NAME}")
        }
        status.setTextColor(if (link.midi == null || !renderer.available) Ui.WARN else Ui.TEXT_MONO)
    }

    private fun whenText(ms: Long): String {
        val d = Date(ms)
        val today = DateFormat.format("yyyyMMdd", Date()).toString() == DateFormat.format("yyyyMMdd", d).toString()
        return if (today) "today, " + DateFormat.getTimeFormat(this).format(d) else DateFormat.format("EEE MMM d, h:mm a", d).toString()
    }

    private fun progress(what: String, i: Int, n: Int) = ui.post {
        title.text = what
        bar.visibility = View.VISIBLE
        bar.max = n; bar.progress = i
    }

    private fun idle() = ui.post { busy = false; bar.visibility = View.INVISIBLE; render() }

    private fun say(s: String) = ui.post { Toast.makeText(this, s, Toast.LENGTH_LONG).show() }

    // ---- the FM-1

    private fun lookForFm1() {
        if (busy) return
        val dev = link.usbDevices().firstOrNull() ?: run { if (fm1 != null) { fm1 = null; render() }; return }
        if (dev.id == backedUpId) return
        busy = true
        stop()
        progress("Getting your songs…", 0, 1)
        sub.text = "Keep the FM-1 plugged in."
        work.execute {
            try {
                val s = link.connect(dev)
                if (s == null) {
                    ui.post { fm1 = null; backedUpId = dev.id; notice = "${link.name(dev)} isn't running Twirl." }
                    return@execute
                }
                s.use {
                    val b = Transfer.backup(it) { i, n -> progress("Getting your songs…", i, n) }
                    keep(b)
                    ui.post { fm1 = dev; fm1Name = it.hello?.name ?: "twirl"; backedUpId = dev.id; backup = b; notice = null }
                }
            } catch (e: Transfer.NotTwirl) {
                ui.post { backedUpId = dev.id; notice = e.message ?: "This FM-1 isn't running Twirl." }
            } catch (e: Exception) {
                Log.w(TAG, "backup", e)
                say("Couldn't get the songs: ${e.message}")
            } finally { idle() }
        }
    }

    /** A new backup file, unless the songs are the same as in the last one */
    private fun keep(b: BackupFile) {
        val last = latestBackup()
        if (b.sameAs(last)) return
        val name = "twirl-" + DateFormat.format("yyyyMMdd-HHmmss", Date(b.whenMs)) + BackupFile.EXT
        File(backups, name).writeBytes(b.toBytes())
        backupFiles().drop(KEEP).forEach { it.delete() }
    }

    private fun backupFiles(): List<File> =
        backups.listFiles { f -> f.name.endsWith(BackupFile.EXT) }.orEmpty().sortedByDescending { it.name }

    private fun latestBackup(): BackupFile? = backupFiles().firstNotNullOfOrNull { BackupFile.fromBytes(it.readBytes()) }

    // ---- playing and saving

    private fun tapped(slot: Int) {
        val b = backup ?: return
        if (b.song(slot) == null) { say("Song ${slot + 1} is empty. Make it on your FM-1!"); return }
        if (playing == slot) { stop(); return }
        picked = slot
        play(slot)
    }

    private fun play(slot: Int) {
        val b = backup ?: return
        stop()
        val ready = renderer.cached(b, slot)
        if (ready != null) { start(slot, ready); return }
        if (busy) return
        busy = true
        tiles[slot].note = "getting ready…"
        render()
        work.execute {
            try {
                val f = renderer.render(b, slot)
                ui.post { tiles[slot].note = null; if (picked == slot) start(slot, f) }
            } catch (e: Exception) {
                Log.w(TAG, "render", e)
                ui.post { tiles[slot].note = null }
                say("Couldn't play song ${slot + 1}: ${e.message}")
            } finally { idle() }
        }
    }

    private fun start(slot: Int, f: File) {
        stop()
        val mp = MediaPlayer()
        mp.setAudioAttributes(AudioAttributes.Builder().setUsage(AudioAttributes.USAGE_MEDIA).setContentType(AudioAttributes.CONTENT_TYPE_MUSIC).build())
        mp.setDataSource(f.path)
        mp.setOnCompletionListener { stop() }
        mp.prepare()
        mp.start()
        player = mp
        playing = slot
        render()
    }

    private fun stop() {
        player?.let { runCatching { it.stop() }; it.release() }
        player = null
        if (playing >= 0) { playing = -1; render() }
    }

    private fun save(slot: Int) {
        val b = backup ?: return
        if (Build.VERSION.SDK_INT < 29 && checkSelfPermission(Manifest.permission.WRITE_EXTERNAL_STORAGE) != PackageManager.PERMISSION_GRANTED) {
            pendingSave = slot
            requestPermissions(arrayOf(Manifest.permission.WRITE_EXTERNAL_STORAGE), REQ_SAVE)
            return
        }
        if (busy) return
        busy = true
        tiles[slot].note = "saving…"
        render()
        work.execute {
            try {
                val wav = renderer.render(b, slot)
                val where = Export.toMusic(this, wav, Export.fileName(slot))
                say("Saved! In Spotify: Your Library > Local Files ($where)")
            } catch (e: Exception) {
                Log.w(TAG, "save", e)
                say("Couldn't save song ${slot + 1}: ${e.message}")
            } finally { ui.post { tiles[slot].note = null }; idle() }
        }
    }

    override fun onRequestPermissionsResult(requestCode: Int, permissions: Array<out String>, grantResults: IntArray) {
        if (requestCode == REQ_SAVE && grantResults.firstOrNull() == PackageManager.PERMISSION_GRANTED && pendingSave >= 0) save(pendingSave)
        pendingSave = -1
    }

    // ---- grown-ups: the backups, and putting one back

    private fun grownUps() {
        val files = backupFiles()
        val list = files.mapNotNull { f -> BackupFile.fromBytes(f.readBytes())?.let { f to it } }
        if (list.isEmpty()) { say("No backups yet: plug in the FM-1."); return }
        val names = list.map { (_, b) -> "${whenText(b.whenMs)} · ${b.songCount} songs · ${b.firmware}" }.toTypedArray()
        AlertDialog.Builder(this, android.R.style.Theme_DeviceDefault_Dialog_Alert)
            .setTitle("Backups")
            .setItems(names) { _, i -> backupChosen(list[i].second) }
            .setNegativeButton("Close", null)
            .show()
    }

    private fun backupChosen(b: BackupFile) {
        val opts = arrayListOf("Show these songs")
        if (fm1 != null) opts.add("Put these songs back on the FM-1")
        AlertDialog.Builder(this, android.R.style.Theme_DeviceDefault_Dialog_Alert)
            .setTitle(whenText(b.whenMs))
            .setItems(opts.toTypedArray()) { _, i ->
                if (i == 0) { stop(); backup = b; picked = -1; render() } else confirmRestore(b)
            }
            .setNegativeButton("Cancel", null)
            .show()
    }

    private fun confirmRestore(b: BackupFile) {
        AlertDialog.Builder(this, android.R.style.Theme_DeviceDefault_Dialog_Alert)
            .setTitle("Put these songs back?")
            .setMessage("All 8 song places on the FM-1 become what they were on ${whenText(b.whenMs)}. Songs made since then are lost (this player keeps a backup of them first). Keep the FM-1 plugged in until it starts again.")
            .setPositiveButton("Put back") { _, _ -> restore(b) }
            .setNegativeButton("Cancel", null)
            .show()
    }

    private fun restore(b: BackupFile) {
        val dev = fm1 ?: return
        if (busy) return
        busy = true
        stop()
        progress("Putting songs back…", 0, 1)
        sub.text = "Keep the FM-1 plugged in."
        work.execute {
            try {
                val s = link.connect(dev) ?: throw IllegalStateException("the FM-1 didn't answer")
                s.use {
                    keep(Transfer.backup(it) { i, n -> progress("Saving what's there first…", i, n) })
                    if (!Transfer.restore(it, b) { i, n -> progress("Putting songs back…", i, n) }) throw IllegalStateException("the FM-1 stopped answering")
                }
                ui.post { backup = b; backedUpId = dev.id; picked = -1 }
                say("Done. The FM-1 starts again with these songs.")
            } catch (e: Exception) {
                Log.w(TAG, "restore", e)
                say("Couldn't put the songs back: ${e.message}. Try again with the FM-1 plugged in.")
            } finally { idle() }
        }
    }

    companion object {
        const val TAG = "Twirl"
        const val KEEP = 30
        const val REQ_SAVE = 1
    }
}
