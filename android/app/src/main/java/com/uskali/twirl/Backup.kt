// SPDX-License-Identifier: GPL-3.0-only
package com.uskali.twirl

/**
 * The FM-1's side of this is firmware/src/kit_backup.h (OberVave's backup protocol, through Dinghy), with Twirl's two
 * letters "TW". Over USB-MIDI SysEx, F0 7D 'T' 'W' cmd ... F7, every request answered once with the same cmd:
 *   0 HELLO                      -> 0, protocol, board, region count, per region: address (3 x 7 bit, LSB first),
 *                                   sectors (4 KiB each), then APP_NAME " " APP_VER, 0
 *   1 READ  addr(3) n(2, 1..256) -> 1, addr(3), rc, pack7 data (rc: 0 ok, 1 not in a region, 2 flash)
 *   2 ERASE addr(3)              -> 2, addr(3), rc (one 4 KiB sector; the first one stops the FM-1: RESTORE)
 *   3 WRITE addr(3) pack7 data   -> 3, addr(3), rc (<= 256 bytes, into an erased sector)
 *   4 DONE                       -> 4, 0, then the firmware starts again and reads what was written
 * pack7: groups of up to 7 bytes, each after one byte with their top bits (bit j = bit 7 of byte j).
 * Everything here is plain bytes, so the tests run on the computer (app/src/test).
 */
object Bk {
    const val CMD_HELLO = 0
    const val CMD_READ = 1
    const val CMD_ERASE = 2
    const val CMD_WRITE = 3
    const val CMD_DONE = 4
    private const val NONCOMMERCIAL = 0x7D
    private val TAG = byteArrayOf('T'.code.toByte(), 'W'.code.toByte())

    fun pack7(src: ByteArray, off: Int = 0, len: Int = src.size - off): ByteArray {
        val out = ArrayList<Byte>(len + len / 7 + 1)
        var i = 0
        while (i < len) {
            val k = minOf(7, len - i)
            var hi = 0
            for (j in 0 until k) hi = hi or (((src[off + i + j].toInt() shr 7) and 1) shl j)
            out.add(hi.toByte())
            for (j in 0 until k) out.add((src[off + i + j].toInt() and 0x7F).toByte())
            i += k
        }
        return out.toByteArray()
    }

    fun unpack7(src: ByteArray, off: Int, len: Int): ByteArray {
        val out = ArrayList<Byte>(len)
        var i = 0
        while (i < len) {
            val hi = src[off + i].toInt() and 0x7F
            i++
            val k = minOf(7, len - i)
            for (j in 0 until k) out.add(((src[off + i + j].toInt() and 0x7F) or (((hi shr j) and 1) shl 7)).toByte())
            i += k
        }
        return out.toByteArray()
    }

    private fun addr(a: Int) = byteArrayOf((a and 0x7F).toByte(), ((a shr 7) and 0x7F).toByte(), ((a shr 14) and 0x7F).toByte())
    private fun msg(cmd: Int, vararg parts: ByteArray): ByteArray {
        var body = byteArrayOf(0xF0.toByte(), NONCOMMERCIAL.toByte()) + TAG + byteArrayOf(cmd.toByte())
        for (p in parts) body += p
        return body + byteArrayOf(0xF7.toByte())
    }

    fun hello() = msg(CMD_HELLO)
    fun read(at: Int, n: Int): ByteArray {
        require(n in 1..256)
        return msg(CMD_READ, addr(at), byteArrayOf((n and 0x7F).toByte(), ((n shr 7) and 0x7F).toByte()))
    }
    fun erase(at: Int) = msg(CMD_ERASE, addr(at))
    fun write(at: Int, data: ByteArray, off: Int, len: Int): ByteArray {
        require(len in 1..256)
        return msg(CMD_WRITE, addr(at), pack7(data, off, len))
    }
    fun done() = msg(CMD_DONE)

    /** A reply of ours (F0 7D T W cmd ... F7), or null. */
    class Reply(val cmd: Int, val body: ByteArray) {
        /** READ / ERASE / WRITE: the address the reply is about */
        val at: Int get() = (body[0].toInt() and 0x7F) or ((body[1].toInt() and 0x7F) shl 7) or ((body[2].toInt() and 0x7F) shl 14)
        val rc: Int get() = body[3].toInt() and 0x7F
        /** READ: the bytes read */
        fun data(): ByteArray = Bk.unpack7(body, 4, body.size - 4)
    }

    fun parse(m: ByteArray): Reply? {
        if (m.size < 6 || m[0] != 0xF0.toByte() || m[1] != NONCOMMERCIAL.toByte() || m[2] != TAG[0] || m[3] != TAG[1] ||
            m[m.size - 1] != 0xF7.toByte()) return null
        return Reply(m[4].toInt(), m.copyOfRange(5, m.size - 1))
    }

    data class Region(val at: Int, val sectors: Int)
    data class Hello(val protocol: Int, val board: Int, val regions: List<Region>, val name: String)

    fun hello(r: Reply): Hello? {
        val b = r.body
        if (r.cmd != CMD_HELLO || b.size < 3) return null
        val n = b[2].toInt()
        if (b.size < 3 + 4 * n) return null
        val regions = (0 until n).map { i ->
            val p = 3 + 4 * i
            Region((b[p].toInt() and 0x7F) or ((b[p + 1].toInt() and 0x7F) shl 7) or ((b[p + 2].toInt() and 0x7F) shl 14), b[p + 3].toInt())
        }
        var e = 3 + 4 * n
        val sb = StringBuilder()
        while (e < b.size && b[e] != 0.toByte()) sb.append(b[e++].toInt().toChar())
        return Hello(b[0].toInt(), b[1].toInt(), regions, sb.toString())
    }
}

/** Collects SysEx messages out of a MIDI byte stream that may arrive in pieces (realtime bytes may sit in between). */
class SysexAssembler(private val onMessage: (ByteArray) -> Unit) {
    private val buf = java.io.ByteArrayOutputStream()
    private var inside = false

    fun feed(data: ByteArray, off: Int, len: Int) {
        for (i in off until off + len) {
            val b = data[i].toInt() and 0xFF
            when {
                b == 0xF0 -> { buf.reset(); buf.write(b); inside = true }
                b == 0xF7 -> if (inside) { buf.write(b); inside = false; onMessage(buf.toByteArray()) }
                b >= 0xF8 -> {}                              // clock and the like: not part of the message
                b >= 0x80 -> inside = false                  // another status: the message was cut
                inside -> buf.write(b)
            }
        }
    }
}
