// SPDX-License-Identifier: GPL-3.0-only
package com.uskali.twirl

import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.util.zip.CRC32

/**
 * How Twirl keeps things in the FM-1's flash (firmware/src/platform.c, store.h, twirl.c): a record is
 * [magic][length][crc32] (little-endian words) and then the bytes. The settings: one record in one 4 KiB sector,
 * magic STORE_MAGIC ("TWRL"). Each of the 8 songs: one record at the start of its 16 KiB slot, magic
 * SLOT_MAGIC ^ STORE_MAGIC. A song is song_t (twirl.c), 8284 bytes (8276 before
 * a track had a wave of its own: version 2, still read); a slot holding a 4-byte record is an erased song.
 */
object Store {
    const val STORE_MAGIC = 0x4C525754           // "TWRL"
    const val SLOT_MAGIC = 0x544F4C53 xor STORE_MAGIC
    const val SECTOR = 0x1000
    const val SLOT_SECT = 4
    const val SLOT_BYTES = SLOT_SECT * SECTOR
    const val NSLOT = 8
    const val SECTOR_MAX = SECTOR - 12           // the data a sector's record can hold (store.h)
    const val SLOT_MAX = SLOT_BYTES - 12
    const val HEADER = 12
    const val SET_VER = 0x54570101               // set_t {ver, cur, learnt, rsv[2]} (twirl.c)
    const val NLESSON = 5

    fun crc32(b: ByteArray, off: Int = 0, len: Int = b.size - off): Int {
        val c = CRC32(); c.update(b, off, len); return c.value.toInt()
    }

    fun le(b: ByteArray, off: Int): Int = ByteBuffer.wrap(b, off, 4).order(ByteOrder.LITTLE_ENDIAN).int

    /** A record (header and data) from what was read: its data, or null when it is not a whole valid record. */
    fun recordData(raw: ByteArray?, magic: Int, max: Int): ByteArray? {
        if (raw == null || raw.size < HEADER || le(raw, 0) != magic) return null
        val n = le(raw, 4)
        if (n < 0 || n > max || raw.size < HEADER + n) return null
        return if (crc32(raw, HEADER, n) == le(raw, 8)) raw.copyOfRange(HEADER, HEADER + n) else null
    }

    fun record(magic: Int, data: ByteArray): ByteArray =
        ByteBuffer.allocate(HEADER + data.size).order(ByteOrder.LITTLE_ENDIAN)
            .putInt(magic).putInt(data.size).putInt(crc32(data)).put(data).array()

    /** The length a record says it has (header included), or -1 when the header is not one of ours. */
    fun recordLength(header: ByteArray, magic: Int, max: Int): Int {
        if (header.size < HEADER || le(header, 0) != magic) return -1
        val n = le(header, 4)
        return if (n in 0..max) HEADER + n else -1
    }

    fun settings(cur: Int, learnt: Int): ByteArray =
        ByteBuffer.allocate(8).order(ByteOrder.LITTLE_ENDIAN).putInt(SET_VER).put(cur.toByte()).put(learnt.toByte())
            .put(0).put(0).array()
}

/** One song (song_t in twirl.c): what the player shows of it. Version 6 (five tracks, a pattern of 1, 2 or 4 bars), or a
 *  song kept by an earlier build: version 5 or 4 (six tracks, laid out the same), version 3 (four tracks, a bar a pattern) or 2 (version 3 but for its last 8 bytes). */
class Song private constructor(val bytes: ByteArray, private val l: Layout) {
    val tempo: Int get() = bytes[4].toInt() and 0xFF
    val chainLen: Int get() = bytes[5].toInt() and 0xFF
    /** The patterns (0..7, A..H) the song plays, one after the other */
    val chain: IntArray get() = IntArray(chainLen) { bytes[l.chain + it].toInt() and 7 }
    /** Pattern p's bars: 1, 2 or 4 (always 1 before version 4) */
    fun bars(p: Int): Int = if (l.bars < 0) 1 else when (bytes[l.bars + p].toInt() and 0xFF) { 2 -> 2; 4 -> 4; else -> 1 }
    /** How many notes pattern p has, all tracks */
    fun notes(p: Int): Int = (0 until l.ntrk).sumOf { bytes[l.pats + p * l.patBytes + it].toInt() and 0xFF }
    val totalNotes: Int get() = chain.sumOf { notes(it) }
    /** One time through, in ms: a bar is 16 steps, four to a beat */
    val ms: Long get() = chain.sumOf { bars(it) } * 240_000L / tempo

    /** Where song_t's parts are, for so many tracks (bars: version 4's bars[8] after the chain) */
    class Layout(val ntrk: Int, withBars: Boolean) {
        val chain = 8 + 7 * ntrk
        val bars = if (withBars) chain + 16 else -1
        val pats = chain + 16 + (if (withBars) NPAT else 0)
        val patBytes = ntrk + ntrk * 64 * 4
        val wav = pats + NPAT * patBytes
        val size = (wav + 2 * ntrk + 3) / 4 * 4
    }

    companion object {
        const val VER = 0x54570007                  // (7: SIREN, MY 1..8 at 40..47; laid out as 6)
        const val VER6 = 0x54570006                 // (6: five tracks again, BELL gone)
        const val VER5 = 0x54570005                 // (5: BOT, so MY 1..8 are 23..30; laid out as 4)
        const val VER4 = 0x54570004
        const val VER3 = 0x54570003
        const val VER2 = 0x54570002
        const val NPAT = 8
        val L6 = Layout(5, true)
        val L4 = Layout(6, true)
        val L3 = Layout(4, false)
        val SIZE = L6.size                      // 10360
        val SIZE4 = L4.size                     // 12424
        val SIZE3 = L3.size                     // 8284
        val SIZE2 = L3.wav                      // 8276

        /** As song_ok() in twirl.c checks the parts the player relies on; null when it is not a song of ours. */
        fun parse(data: ByteArray?): Song? {
            if (data == null) return null
            val ver = Store.le(data, 0)
            val l = when {
                data.size == SIZE && (ver == VER || ver == VER6) -> L6
                data.size == SIZE4 && (ver == VER5 || ver == VER4) -> L4
                data.size == SIZE3 && ver == VER3 -> L3
                data.size == SIZE2 && ver == VER2 -> L3
                else -> return null
            }
            val s = Song(data, l)
            if (s.tempo !in 60..200 || s.chainLen !in 1..16) return null
            for (i in 0 until 16) if ((data[l.chain + i].toInt() and 0xFF) >= NPAT) return null
            if (l.bars >= 0) for (p in 0 until NPAT) if ((data[l.bars + p].toInt() and 0xFF) !in setOf(1, 2, 4)) return null
            for (p in 0 until NPAT) for (t in 0 until l.ntrk) if ((data[l.pats + p * l.patBytes + t].toInt() and 0xFF) > 64) return null
            return s
        }
    }
}
