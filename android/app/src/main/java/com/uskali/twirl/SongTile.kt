// SPDX-License-Identifier: GPL-3.0-only
package com.uskali.twirl

import android.content.Context
import android.graphics.Canvas
import android.graphics.Paint
import android.graphics.Path
import android.graphics.RectF
import android.graphics.Typeface
import android.view.View

/**
 * One of the eight songs, as a tile: its number, its bars as small blocks in their patterns' colours (as the FM-1's
 * songs screen draws them), how long it lasts. White outline: the one you picked (white is you); green: it plays.
 */
class SongTile(ctx: Context, val slot: Int, private val display: Typeface, private val mono: Typeface, private val text: Typeface) : View(ctx) {
    var song: Song? = null; set(v) { field = v; invalidate() }
    var picked = false; set(v) { field = v; invalidate() }
    var playing = false; set(v) { field = v; invalidate() }
    var note: String? = null; set(v) { field = v; invalidate() }
    var openOnFm1 = false; set(v) { field = v; invalidate() }

    private val d = resources.displayMetrics.density
    private val p = Paint(Paint.ANTI_ALIAS_FLAG)
    private val r = RectF()

    init { isClickable = true; isFocusable = true; contentDescription = "Song ${slot + 1}" }

    override fun onDraw(c: Canvas) {
        val w = width.toFloat(); val h = height.toFloat()
        val s = song
        r.set(1 * d, 1 * d, w - 1 * d, h - 1 * d)
        p.style = Paint.Style.FILL
        p.color = if (s == null) Ui.BG else Ui.SURFACE
        c.drawRoundRect(r, 12 * d, 12 * d, p)
        p.style = Paint.Style.STROKE
        p.strokeWidth = 2 * d
        p.color = when { playing -> Ui.PLAY; picked -> Ui.TEXT; s == null -> Ui.OUTLINE; else -> Ui.SURFACE }
        if (playing || picked || s == null) c.drawRoundRect(r, 12 * d, 12 * d, p)
        p.style = Paint.Style.FILL

        // the number; the song that is open on the FM-1 has it on a white block, as on the FM-1
        p.typeface = display; p.fontVariationSettings = "'wght' 700"
        p.textSize = 22 * d * resources.configuration.fontScale.coerceAtMost(1.15f)
        val num = "${slot + 1}"
        val nx = 12 * d; val ny = 30 * d
        if (openOnFm1 && s != null) {
            val tw = p.measureText(num)
            p.color = Ui.TEXT
            c.drawRoundRect(RectF(nx - 5 * d, ny - 22 * d, nx + tw + 5 * d, ny + 5 * d), 6 * d, 6 * d, p)
            p.color = Ui.BG
        } else p.color = if (s == null) Ui.TEXT_DIM else Ui.TEXT
        c.drawText(num, nx, ny, p)

        // what plays: green glyph, or the note (getting ready...)
        if (playing) {
            p.color = Ui.PLAY
            val gx = w - 26 * d; val gy = 12 * d
            val tri = Path().apply { moveTo(gx, gy); lineTo(gx + 14 * d, gy + 8 * d); lineTo(gx, gy + 16 * d); close() }
            c.drawPath(tri, p)
        }

        p.typeface = mono; p.fontVariationSettings = null
        p.textSize = 9 * d
        if (s == null) {
            p.color = Ui.TEXT_DIM
            p.typeface = text; p.textSize = 11 * d
            c.drawText("empty", 12 * d, h - 12 * d, p)
            return
        }
        // the bars: 10 x 8 blocks, 8 to a row
        val bx = 12 * d; val by = 42 * d
        val chain = s.chain
        for (i in chain.indices) {
            val x = bx + (i % 8) * 13 * d
            val y = by + (i / 8) * 11 * d
            p.color = if (s.notes(chain[i]) == 0) Ui.OUTLINE else Ui.PATTERN[chain[i]]
            c.drawRoundRect(RectF(x, y, x + 10 * d, y + 8 * d), 2 * d, 2 * d, p)
        }
        p.color = Ui.TEXT_2
        val sec = (s.ms + 500) / 1000
        val len = "%d:%02d".format(sec / 60, sec % 60)
        c.drawText(len, w - 12 * d - p.measureText(len), h - 10 * d, p)
        note?.let {
            p.color = Ui.TEXT_2; p.typeface = text; p.textSize = 10 * d
            c.drawText(it, 12 * d, h - 10 * d, p)
        } ?: run {
            if (s.totalNotes == 0) { p.color = Ui.TEXT_DIM; p.typeface = text; p.textSize = 10 * d; c.drawText("no notes yet", 12 * d, h - 10 * d, p) }
        }
    }
}

/** MustacheOS's palette (SpotKiosk colors.xml) and Twirl's pattern colours (design/twirl-lcd.json) */
object Ui {
    const val BG = 0xFF000000.toInt()
    const val SURFACE = 0xFF141414.toInt()
    const val SURFACE_2 = 0xFF1F1F1F.toInt()
    const val OUTLINE = 0xFF2A2A2A.toInt()
    const val PLAY = 0xFF3BD36E.toInt()
    const val WARN = 0xFFF5B335.toInt()
    const val DANGER = 0xFFFF5C5C.toInt()
    const val TEXT = 0xFFF2F2F2.toInt()
    const val TEXT_2 = 0xFF9A9A9A.toInt()
    const val TEXT_DIM = 0xFF5C5C5C.toInt()
    const val TEXT_MONO = 0xFF8A8A8A.toInt()
    /** A pink, B cobalt, C aqua, D berry, E lilac, F teal, G sky, H grape */
    val PATTERN = intArrayOf(
        0xFFFF59C6.toInt(), 0xFF1059C6.toInt(), 0xFF29E7F7.toInt(), 0xFFBD1C6B.toInt(),
        0xFFD6BAFF.toInt(), 0xFF00716B.toInt(), 0xFF4A9EFF.toInt(), 0xFF9418E7.toInt(),
    )
}
