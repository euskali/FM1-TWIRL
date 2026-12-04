// SPDX-License-Identifier: GPL-3.0-only
package com.uskali.twirl

import android.content.Context
import android.content.pm.PackageManager
import android.media.midi.MidiDevice
import android.media.midi.MidiDeviceInfo
import android.media.midi.MidiInputPort
import android.media.midi.MidiManager
import android.media.midi.MidiOutputPort
import android.media.midi.MidiReceiver
import android.os.Handler
import android.util.Log
import java.io.Closeable
import java.util.concurrent.CountDownLatch
import java.util.concurrent.LinkedBlockingQueue
import java.util.concurrent.TimeUnit

/** The FM-1 over USB MIDI (Android's MIDI service), talking kit_backup.h's protocol. Blocking: call off the UI thread. */
class FmLink(private val ctx: Context, private val handler: Handler) {
    val midi: MidiManager? =
        if (ctx.packageManager.hasSystemFeature(PackageManager.FEATURE_MIDI)) ctx.getSystemService(MidiManager::class.java) else null

    @Suppress("DEPRECATION")
    fun usbDevices(): List<MidiDeviceInfo> =
        midi?.devices.orEmpty().filter { it.type == MidiDeviceInfo.TYPE_USB && it.inputPortCount > 0 && it.outputPortCount > 0 }

    fun name(i: MidiDeviceInfo): String =
        i.properties.getString(MidiDeviceInfo.PROPERTY_PRODUCT) ?: i.properties.getString(MidiDeviceInfo.PROPERTY_NAME) ?: "USB MIDI"

    /** Opens the device and finds the port pair that answers HELLO; null when nothing answers as Twirl. */
    fun connect(info: MidiDeviceInfo): Session? {
        val m = midi ?: return null
        val latch = CountDownLatch(1)
        var dev: MidiDevice? = null
        m.openDevice(info, { d -> dev = d; latch.countDown() }, handler)
        if (!latch.await(3, TimeUnit.SECONDS) || dev == null) return null
        val d = dev!!
        val n = minOf(info.inputPortCount, info.outputPortCount)
        for (port in 0 until n) {
            val s = Session.open(d, port) ?: continue
            val h = s.hello()
            if (h != null) { s.hello = h; return s }
            s.closePorts()
        }
        runCatching { d.close() }
        return null
    }

    class Session private constructor(
        private val device: MidiDevice,
        private val input: MidiInputPort,         // we send into it
        private val output: MidiOutputPort,       // the FM-1 sends out of it
    ) : Closeable {
        private val replies = LinkedBlockingQueue<ByteArray>()
        private val asm = SysexAssembler { replies.offer(it) }
        private val receiver = object : MidiReceiver() {
            override fun onSend(msg: ByteArray, offset: Int, count: Int, timestamp: Long) = asm.feed(msg, offset, count)
        }
        var hello: Bk.Hello? = null

        init { output.connect(receiver) }

        /** One request, its reply (same cmd; for READ/ERASE/WRITE the same address), tried [tries] times. */
        fun ask(req: ByteArray, cmd: Int, at: Int = -1, timeoutMs: Long = 1000, tries: Int = 3): Bk.Reply? {
            repeat(tries) {
                replies.clear()
                input.send(req, 0, req.size)
                val until = System.currentTimeMillis() + timeoutMs
                while (true) {
                    val left = until - System.currentTimeMillis()
                    if (left <= 0) break
                    val m = replies.poll(left, TimeUnit.MILLISECONDS) ?: break
                    val r = Bk.parse(m) ?: continue
                    if (r.cmd == cmd && (at < 0 || (r.body.size >= 4 && r.at == at))) return r
                }
                Log.w(TAG, "no reply to cmd $cmd at $at (try ${it + 1})")
            }
            return null
        }

        fun hello(): Bk.Hello? = ask(Bk.hello(), Bk.CMD_HELLO, timeoutMs = 700, tries = 2)?.let { Bk.hello(it) }

        fun read(at: Int, n: Int): ByteArray? {
            val out = java.io.ByteArrayOutputStream(n)
            var p = 0
            while (p < n) {
                val k = minOf(256, n - p)
                val r = ask(Bk.read(at + p, k), Bk.CMD_READ, at + p) ?: return null
                if (r.rc != 0) return null
                val d = r.data()
                if (d.size != k) return null
                out.write(d)
                p += k
            }
            return out.toByteArray()
        }

        fun erase(at: Int): Boolean = ask(Bk.erase(at), Bk.CMD_ERASE, at, timeoutMs = 2000)?.rc == 0

        fun write(at: Int, data: ByteArray): Boolean {
            var p = 0
            while (p < data.size) {
                val k = minOf(256, data.size - p)
                if (ask(Bk.write(at + p, data, p, k), Bk.CMD_WRITE, at + p)?.rc != 0) return false
                p += k
            }
            return true
        }

        fun done(): Boolean = ask(Bk.done(), Bk.CMD_DONE, tries = 1) != null

        fun closePorts() {
            runCatching { output.disconnect(receiver) }
            runCatching { output.close() }
            runCatching { input.close() }
        }

        override fun close() { closePorts(); runCatching { device.close() } }

        companion object {
            fun open(d: MidiDevice, port: Int): Session? {
                val i = d.openInputPort(port) ?: return null
                val o = d.openOutputPort(port) ?: run { i.close(); return null }
                return Session(d, i, o)
            }
        }
    }

    companion object { const val TAG = "TwirlLink" }
}

/** Reading all of Twirl's songs off the FM-1, and writing a backup back. */
object Transfer {
    class NotTwirl(msg: String) : Exception(msg)

    private fun regions(h: Bk.Hello): Pair<Int, Int> {
        // HELLO lists the settings, the blobs and the slots (the SMK-37 adds its owner tag before the slots)
        if (h.board != 0 || h.regions.size < 3) throw NotTwirl("This isn't an FM-1 running Twirl (${h.name}).")
        if (!h.name.startsWith("TWIRL")) throw NotTwirl("This FM-1 runs ${h.name}, not Twirl.")
        val slots = h.regions.last()
        if (slots.sectors != Store.NSLOT * Store.SLOT_SECT) throw NotTwirl("This Twirl keeps its songs in a way this app doesn't know.")
        return h.regions[0].at to slots.at
    }

    /** One record at [at]: its header first, then the rest; null when there is none of ours there. A record whose
     *  bytes do not match its CRC is being saved right now (the FM-1 saves by itself): read again a moment later,
     *  and give up rather than keep a backup with a song missing. */
    private fun readRecord(s: FmLink.Session, at: Int, magic: Int, max: Int): ByteArray? {
        repeat(4) { tryNo ->
            if (tryNo > 0) Thread.sleep(400)
            val head = s.read(at, Store.HEADER) ?: throw java.io.IOException("the FM-1 stopped answering")
            val n = Store.recordLength(head, magic, max)
            if (n < 0) return null
            val rest = if (n > Store.HEADER) s.read(at + Store.HEADER, n - Store.HEADER) ?: throw java.io.IOException("the FM-1 stopped answering") else ByteArray(0)
            val rec = head + rest
            if (Store.recordData(rec, magic, max) != null) return rec
        }
        throw java.io.IOException("a song would not read whole (was the FM-1 saving?)")
    }

    fun backup(s: FmLink.Session, progress: (Int, Int) -> Unit): BackupFile {
        val h = s.hello ?: throw NotTwirl("The FM-1 didn't answer.")
        val (setAt, slotsAt) = regions(h)
        progress(0, Store.NSLOT + 1)
        val settings = readRecord(s, setAt, Store.STORE_MAGIC, Store.SECTOR_MAX)
        val slots = (0 until Store.NSLOT).map { i ->
            progress(i + 1, Store.NSLOT + 1)
            readRecord(s, slotsAt + i * Store.SLOT_BYTES, Store.SLOT_MAGIC, Store.SLOT_MAX)
        }
        progress(Store.NSLOT + 1, Store.NSLOT + 1)
        return BackupFile(System.currentTimeMillis(), h.name, setAt, slotsAt, settings, slots)
    }

    /** Writes [b] back: the settings sector and every slot as they were (a slot that was empty is erased). The FM-1
     *  shows RESTORE from the first erase on, and starts again when DONE is sent. */
    fun restore(s: FmLink.Session, b: BackupFile, progress: (Int, Int) -> Unit): Boolean {
        val h = s.hello ?: return false
        val (setAt, slotsAt) = regions(h)
        val steps = Store.NSLOT + 1
        progress(0, steps)
        if (!s.erase(setAt)) return false
        b.settings?.let { if (!s.write(setAt, it)) return false }
        for (i in 0 until Store.NSLOT) {
            progress(i + 1, steps)
            val at = slotsAt + i * Store.SLOT_BYTES
            val rec = b.slots.getOrNull(i)
            val sectors = if (rec == null) 1 else (rec.size + Store.SECTOR - 1) / Store.SECTOR
            for (k in 0 until sectors) if (!s.erase(at + k * Store.SECTOR)) return false
            if (rec != null && !s.write(at, rec)) return false
        }
        return s.done()
    }
}
