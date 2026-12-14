// SPDX-License-Identifier: GPL-3.0-only
package com.uskali.twirl

import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test
import java.io.File
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.util.concurrent.TimeUnit

/** The player's side of kit_backup.h, Twirl's records and the backup file; and, when TWIRL_HOST names the firmware
 *  built for this computer, a song played start to end by it as the player does (RenderPlan, hostStore). */
class TransferTest {
    @Test fun pack7_as_kit_backup() {
        // 7 bytes after one byte with their top bits; the last group shorter
        val src = byteArrayOf(0x80.toByte(), 0x01, 0x7F, 0xFF.toByte(), 0, 0, 0, 0x81.toByte(), 0x02)
        val p = Bk.pack7(src)
        assertArrayEquals(byteArrayOf(0x09, 0x00, 0x01, 0x7F, 0x7F, 0, 0, 0, 0x01, 0x01, 0x02), p)
        assertArrayEquals(src, Bk.unpack7(p, 0, p.size))
        val all = ByteArray(256) { it.toByte() }
        assertArrayEquals(all, Bk.unpack7(Bk.pack7(all), 0, Bk.pack7(all).size))
        assertTrue(Bk.pack7(all).all { it >= 0 })
    }

    @Test fun requests_and_replies() {
        assertArrayEquals(byteArrayOf(0xF0.toByte(), 0x7D, 'T'.code.toByte(), 'W'.code.toByte(), 0, 0xF7.toByte()), Bk.hello())
        // READ 256 at the slots (0xC2000): address LSB first in 7-bit pieces, n = 256 as 0, 2
        assertArrayEquals(byteArrayOf(0xF0.toByte(), 0x7D, 0x54, 0x57, 1, 0x00, 0x40, 0x30, 0x00, 0x02, 0xF7.toByte()), Bk.read(0xC2000, 256))
        // a HELLO reply as the FM-1 sends it: protocol 1, FM-1, 3 regions, the name
        val h = byteArrayOf(0xF0.toByte(), 0x7D, 0x54, 0x57, 0, 1, 0, 3,
            0x00, 0x20, 0x27, 1, 0x00, 0x40, 0x27, 8, 0x00, 0x40, 0x30, 32) + "TWIRL 0.2".toByteArray() + byteArrayOf(0, 0xF7.toByte())
        val hello = Bk.hello(Bk.parse(h)!!)!!
        assertEquals(listOf(Bk.Region(0x9D000, 1), Bk.Region(0x9E000, 8), Bk.Region(0xC2000, 32)), hello.regions)
        assertEquals("TWIRL 0.2", hello.name)
        // a READ reply: address, rc 0, the data packed
        val data = ByteArray(12) { (it * 37).toByte() }
        val r = Bk.parse(byteArrayOf(0xF0.toByte(), 0x7D, 0x54, 0x57, 1, 0x00, 0x40, 0x30, 0) + Bk.pack7(data) + byteArrayOf(0xF7.toByte()))!!
        assertEquals(0xC2000, r.at); assertEquals(0, r.rc); assertArrayEquals(data, r.data())
        assertNull(Bk.parse(byteArrayOf(0xF0.toByte(), 0x7D, 'D'.code.toByte(), 'Y'.code.toByte(), 0, 0xF7.toByte())))   // Dinghy's, not ours
    }

    @Test fun sysex_in_pieces() {
        val got = ArrayList<ByteArray>()
        val a = SysexAssembler { got.add(it) }
        val m = Bk.read(0x9D000, 12)
        a.feed(byteArrayOf(0xF8.toByte()) + m.copyOfRange(0, 4), 0, 5)            // a clock, then half of it
        a.feed(byteArrayOf(0xF8.toByte()) + m.copyOfRange(4, m.size), 0, m.size - 3)
        assertEquals(1, got.size); assertArrayEquals(m, got[0])
    }

    @Test fun records_and_crc() {
        assertEquals(0xCBF43926.toInt(), Store.crc32("123456789".toByteArray()))   // the CRC of platform.c is CRC-32
        assertEquals(0x181D1B07, Store.SLOT_MAGIC)
        val rec = Store.record(Store.SLOT_MAGIC, byteArrayOf(1, 2, 3))
        assertArrayEquals(byteArrayOf(1, 2, 3), Store.recordData(rec, Store.SLOT_MAGIC, Store.SLOT_MAX))
        assertEquals(15, Store.recordLength(rec, Store.SLOT_MAGIC, Store.SLOT_MAX))
        rec[13] = 9
        assertNull(Store.recordData(rec, Store.SLOT_MAGIC, Store.SLOT_MAX))
        assertNull(Store.recordData(Store.record(Store.SLOT_MAGIC, ByteArray(4)), Store.STORE_MAGIC, Store.SECTOR_MAX))
    }

    private fun song(tempo: Int, chain: IntArray, notes: Int = 3, l: Song.Layout = Song.L6, ver: Int = Song.VER): ByteArray {
        val b = ByteBuffer.allocate(l.size).order(ByteOrder.LITTLE_ENDIAN)
        b.putInt(0, ver); b.put(4, tempo.toByte()); b.put(5, chain.size.toByte())
        chain.forEachIndexed { i, p -> b.put(l.chain + i, p.toByte()) }
        if (l.bars >= 0) for (p in 0 until Song.NPAT) b.put(l.bars + p, 1)
        b.put(l.pats + chain[0] * l.patBytes + 1, notes.toByte())
        return b.array()
    }

    @Test fun songs_and_plans() {
        val s = Song.parse(song(120, intArrayOf(0, 0, 1, 0)))!!
        assertEquals(8000L, s.ms)                         // 4 bars of 2 s at 120
        assertEquals(3 * 3, s.totalNotes)
        assertNull(Song.parse(ByteArray(4)))              // an erased place: a 4-byte record
        assertEquals(10360, Song.SIZE)
        val v5 = song(120, intArrayOf(0, 1), l = Song.L4, ver = Song.VER5)   // six tracks
        assertEquals(12424, v5.size); assertEquals(2, Song.parse(v5)!!.chainLen)
        assertNull(Song.parse(song(120, intArrayOf(0), l = Song.L4)))   // (six tracks but version 6: not)
        val v3 = song(120, intArrayOf(0), l = Song.L3, ver = Song.VER3)   // four tracks, a bar a pattern
        assertEquals(8284, v3.size); assertEquals(1, Song.parse(v3)!!.chainLen)
        val old = v3.copyOf(Song.SIZE2)                   // a song from before waves: version 2, shorter
        ByteBuffer.wrap(old).order(ByteOrder.LITTLE_ENDIAN).putInt(0, Song.VER2)
        assertEquals(1, Song.parse(old)!!.chainLen)
        assertNull(Song.parse(song(120, intArrayOf(0)).copyOf(Song.SIZE2)))   // (the new version, cut short: not)
        val long = song(120, intArrayOf(0, 1))            // pattern A two bars: three bars in all
        long[Song.L6.bars] = 2
        assertEquals(6000L, Song.parse(long)!!.ms)
        long[Song.L6.bars] = 3
        assertNull(Song.parse(long))                      // (1, 2 or 4 bars only)
        val plan = RenderPlan(s)
        assertEquals(4, plan.loops)                       // over half a minute: 4 times through
        assertEquals(RenderPlan.PLAY_AT + 32_000, plan.stopAt)
        assertTrue(plan.script().contains("2000 btn 11\n2200 btn 12\n34200 btn 12\n36200 end"))
        assertEquals(1, RenderPlan(Song.parse(song(60, IntArray(16)))!!).loops)   // 64 s: once
    }

    @Test fun backup_file_round_trip_and_host_store() {
        val slots = (0 until Store.NSLOT).map { i -> if (i == 0 || i == 3) Store.record(Store.SLOT_MAGIC, song(100 + i, intArrayOf(i % 8))) else null }
        val b = BackupFile(1_765_000_000_000, "TWIRL test", 0x9D000, 0xC2000, Store.record(Store.STORE_MAGIC, Store.settings(3, 1)), slots)
        val back = BackupFile.fromBytes(b.toBytes())!!
        assertTrue(b.sameAs(back))
        assertEquals("TWIRL test", back.firmware); assertEquals(1_765_000_000_000, back.whenMs)
        assertEquals(3, back.cur); assertEquals(2, back.songCount); assertEquals(103, back.song(3)!!.tempo)
        val hs = b.hostStore(3)
        assertEquals(4088 + 8 * 4088 + 8 * 16376, hs.size)      // tests/host.c: host_set, host_blob, host_slot
        assertEquals(1, hs[0].toInt()); assertEquals(8, hs[1].toInt())   // the settings: 8 bytes, song 3 open, lessons done
        assertEquals(3, hs[8].toInt()); assertEquals(0xFF, hs[9].toInt() and 0xFF)
        val again = BackupFile.fromHostStore(hs)               // and back: the same songs
        assertTrue((0 until Store.NSLOT).all { (again.slots[it] == null) == (slots[it] == null) && (slots[it] == null || again.slots[it]!!.contentEquals(slots[it]!!)) })
        assertNull(BackupFile.fromBytes(ByteArray(20)))
    }

    /** TWIRL_HOST=<the firmware built for this computer (tests/run_host.sh's build)>: the first day's demo song is
     *  saved by the firmware, taken as a backup, and played back start to end as the player does it. */
    @Test fun the_firmware_plays_a_song() {
        val exe = System.getenv("TWIRL_HOST") ?: return
        val dir = File(System.getProperty("java.io.tmpdir"), "twirl-player-test").apply { deleteRecursively(); mkdirs() }
        fun run(script: String, store: File): String {
            val sf = File(dir, "s.txt").apply { writeText(script) }
            val pb = ProcessBuilder(exe, File(dir, "out").path, sf.path).directory(dir).redirectErrorStream(true)
            pb.environment()["DINGHY_STORE"] = store.path
            val p = pb.start()
            val log = p.inputStream.bufferedReader().readText()
            assertTrue(p.waitFor(120, TimeUnit.SECONDS)); assertEquals(log, 0, p.exitValue())
            return log
        }
        // 1. the first day: the demo song (and SAVE so it is written now)
        val store = File(dir, "store.bin")
        run("300 btn 7\n1000 btn 9\n3000 end\n", store)
        val b = BackupFile.fromHostStore(store.readBytes())
        val song = b.song(0)
        assertNotNull("the demo song was saved in place 1", song)
        // 2. played by the firmware as the player plays it
        val plan = RenderPlan(song!!)
        File(dir, "play.bin").writeBytes(b.hostStore(0))
        val log = run(plan.script(), File(dir, "play.bin"))
        assertTrue(log, log.contains("sound"))
        val pcm = Pcm.readWav(File(dir, "out.wav").readBytes())!!
        assertEquals(44100, pcm.rate); assertEquals(2, pcm.channels)
        assertEquals(plan.endAt.toDouble(), pcm.frames * 1000.0 / pcm.rate, 50.0)
        val cut = pcm.cut(RenderPlan.PLAY_AT, 600)
        // silent before PLAY, sound from the first bar on, and quiet again after the tail
        val before = pcm.cut(0, 0).samples.copyOfRange(0, (RenderPlan.SEQ_AT * 44100 / 1000 * 2).toInt())
        assertTrue("silent before PLAY", before.all { it.toInt() == 0 })
        val firstBar = Pcm(44100, 2, cut.samples.copyOfRange(0, (song.ms / song.chainLen * 44100 / 1000 * 2).toInt()))
        assertTrue("the first bar sounds (peak ${firstBar.peak()})", firstBar.peak() > 1000)
        assertTrue("over 20 s for Spotify", cut.frames > 20 * 44100)
        File(dir, "song.wav").writeBytes(cut.toWav())
        println("the demo song: ${song.chainLen} bars at ${song.tempo}, ${plan.loops} times, ${cut.frames / 44100.0} s, peak ${cut.peak()}")
    }
}
