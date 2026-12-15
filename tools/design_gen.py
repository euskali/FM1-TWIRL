#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 euskali
"""Twirl's design, baked: design/twirl-lcd.json (the palette, the three bitmap faces, the icons and the mark, as the
design system hands them over) -> the firmware's tables (firmware/src/twirl_art.h) and the prototype's
(prototype/index.html, between its ART-BEGIN and ART-END lines). Both are drawn from the same dots.

    python3 tools/design_gen.py            write both
    python3 tools/design_gen.py --check    change nothing; fail if either is not what this would write
"""
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "design" / "twirl-lcd.json"
OUT_C = ROOT / "firmware" / "src" / "twirl_art.h"
OUT_JS = ROOT / "prototype" / "index.html"

# what the firmware draws (the prototype gets every icon, for its page as well)
C_ICONS = ["drum", "bass", "lead", "keys", "kick", "tom-mid", "snare", "clap", "hat", "hat-open", "beep", "flute", "buzz", "bell",
           "tom-low", "tom-high", "crash", "ride",
           "game", "honk", "moon", "ufo", "horn", "bees", "star", "xylo", "harp", "pipes", "tuba", "zap", "jump", "bomb",
           "slide", "seal", "sax", "bot", "siren", "clav", "heart", "flower", "cat"]
DRUMS = ["kick", "tom", "snare", "clap", "hat", "hat-open", "tom-low", "tom-high", "crash", "ride"]   # as the song numbers them
FACES = ["display", "small", "tiny"]


def pack(rows, ink="#"):
    """Rows of dots -> bytes, a row at a time, the left dot in the top bit."""
    out = bytearray()
    for row in rows:
        for i in range(0, len(row), 8):
            b = 0
            for k, ch in enumerate(row[i:i + 8]):
                if ch in ink:
                    b |= 0x80 >> k
            out.append(b)
    return bytes(out)


def c_bytes(data, indent="    ", per=24):
    lines = []
    for i in range(0, len(data), per):
        lines.append(indent + " ".join("0x%02X," % b for b in data[i:i + per]))
    return "\n".join(lines)


def c_ident(name):
    return re.sub(r"[^A-Z0-9]", "_", name.upper())


def make_c(d):
    o = []
    o.append("/* SPDX-License-Identifier: GPL-3.0-only")
    o.append(" * Copyright (C) 2026 euskali")
    o.append(" * Twirl's look as tables: the 16 colours, the three bitmap faces, the icons and the mark.")
    o.append(" * Written by tools/design_gen.py from design/twirl-lcd.json: change that, not this.")
    o.append(" * The faces are baked from Unbounded and Atkinson Hyperlegible (SIL Open Font License 1.1,")
    o.append(" * design/licenses/); the smallest is hand-set. A bitmap is rows of bytes, the left dot in the top bit.")
    o.append(" * The name Twirl and the mark below: additional terms under section 7 of the GPL, in LICENSING.md. */")
    o.append("enum { " + ", ".join("K_" + c_ident(p["name"]) for p in d["palette"]) + ", K_N };")
    o.append("static const uint16_t TW_PAL[K_N] = {" + ", ".join(p["rgb565"] for p in d["palette"]) + "};")
    for p in d["palette"]:
        h = p["hex"]
        r, g, b = int(h[1:3], 16), int(h[3:5], 16), int(h[5:7], 16)
        want = ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)
        if int(p["rgb565"], 16) != want:
            raise SystemExit("palette %s: %s is not %s as RGB565" % (p["name"], p["rgb565"], h))
    o.append("")
    o.append("typedef struct { uint8_t adv, w, h, top; uint16_t ofs; } tw_glyph_t;   /* ofs: into the face's bits */")
    o.append("typedef struct { uint8_t line, gap, space; const char *chars; const tw_glyph_t *g; const uint8_t *bits; } tw_face_t;")
    for name in FACES:
        f = d["faces"][name]
        bits = bytearray()
        gl = []
        chars = ""
        for ch, g in f["glyphs"].items():
            if len(g["rows"]) != g["h"] or any(len(r) != g["w"] for r in g["rows"]):
                raise SystemExit("face %s, glyph %r: its rows are not %d x %d" % (name, ch, g["w"], g["h"]))
            gl.append("{%d, %d, %d, %d, %d}" % (g["adv"], g["w"], g["h"], g["top"], len(bits)))
            bits += pack(g["rows"])
            chars += ch
        if len(bits) > 0xFFFF:
            raise SystemExit("face %s: more bits than a 16-bit offset reaches" % name)
        up = name.upper()
        o.append("")
        o.append("/* %s: %s */" % (name, f["source"]))
        o.append("static const uint8_t TW_%s_BITS[%d] = {" % (up, len(bits)))
        o.append(c_bytes(bits))
        o.append("};")
        o.append("static const tw_glyph_t TW_%s_G[%d] = {" % (up, len(gl)))
        for i in range(0, len(gl), 6):
            o.append("    " + ", ".join(gl[i:i + 6]) + ",")
        o.append("};")
        cs = chars.replace("\\", "\\\\").replace('"', '\\"')
        o.append('static const tw_face_t TW_%s = {%d, %d, %d, "%s", TW_%s_G, TW_%s_BITS};'
                 % (up, f["line"], f["gapAfterGlyph"], f["spaceAdvance"], cs, up, up))
    o.append("")
    o.append("/* the icons, 24 x 24, one ink: three bytes a row */")
    o.append("enum { " + ", ".join("IC_" + c_ident(n) for n in C_ICONS) + ", IC_N };")
    o.append("static const uint8_t TW_ICON[IC_N][72] = {")
    for n in C_ICONS:
        rows = d["icons"]["rows"][n]
        if len(rows) != 24 or any(len(r) != 24 for r in rows):
            raise SystemExit("icon %s is not 24 x 24" % n)
        o.append("    {   /* %s */" % n)
        o.append(c_bytes(pack(rows), "        "))
        o.append("    },")
    o.append("};")
    o.append("")
    o.append("/* the six drums again, 11 x 11, for a hit in a lane: two bytes a row; low to high, as the song numbers them */")
    o.append("static const uint8_t TW_DRUM11[%d][22] = {" % len(DRUMS))
    for n in DRUMS:
        rows = d["drumIcons"]["11"][n]
        if len(rows) != 11 or any(len(r) != 11 for r in rows):
            raise SystemExit("drum icon %s is not 11 x 11" % n)
        o.append("    {" + " ".join("0x%02X," % b for b in pack(rows)) + "},   /* %s */" % n)
    o.append("};")
    o.append("")
    m = d["marks"]["64"]
    if len(m) != 64 or any(len(r) != 64 for r in m):
        raise SystemExit("the mark is not 64 x 64")
    o.append("/* the mark, 64 x 64, in two inks: the headphones (play), then the nose and the mustache (text) */")
    o.append("static const uint8_t TW_MARK64[2][512] = {")
    for ink, what in (("G", "play"), ("W", "text")):
        o.append("    {   /* %s */" % what)
        o.append(c_bytes(pack(m, ink), "        "))
        o.append("    },")
    o.append("};")
    return "\n".join(o) + "\n"


def hexrows(rows, ink="#"):
    return pack(rows, ink).hex().upper()


def make_js(d):
    art = {
        "palette": [[p["name"], p["hex"]] for p in d["palette"]],
        "faces": {},
        "icons": {n: hexrows(r) for n, r in d["icons"]["rows"].items()},
        "drum11": [hexrows(d["drumIcons"]["11"][n]) for n in DRUMS],
        "mark64": [hexrows(d["marks"]["64"], "G"), hexrows(d["marks"]["64"], "W")],
        "mark32": [hexrows(d["marks"]["32"], "G"), hexrows(d["marks"]["32"], "W")],
    }
    for name in FACES:
        f = d["faces"][name]
        art["faces"][name] = {
            "line": f["line"], "gap": f["gapAfterGlyph"], "space": f["spaceAdvance"],
            "glyphs": {ch: [g["adv"], g["w"], g["h"], g["top"], hexrows(g["rows"])] for ch, g in f["glyphs"].items()},
        }
    return "const ART = " + json.dumps(art, separators=(",", ":")) + ";"


def splice(page, js):
    a, b = "/* ART-BEGIN", "/* ART-END */"
    i, j = page.find(a), page.find(b)
    if i < 0 or j < i:
        raise SystemExit("prototype/index.html has no ART-BEGIN ... ART-END block")
    head = page[:i] + "/* ART-BEGIN: written by tools/design_gen.py from design/twirl-lcd.json; change that, not this */\n"
    return head + js + "\n" + page[j:]


def main():
    check = "--check" in sys.argv[1:]
    d = json.loads(SRC.read_text(encoding="utf-8"))
    want_c = make_c(d)
    want_page = splice(OUT_JS.read_text(encoding="utf-8"), make_js(d))
    stale = []
    for path, want in ((OUT_C, want_c), (OUT_JS, want_page)):
        have = path.read_text(encoding="utf-8") if path.exists() else ""
        if have == want:
            continue
        if check:
            stale.append(str(path.relative_to(ROOT)))
        else:
            path.write_text(want, encoding="utf-8")
            print("wrote", path.relative_to(ROOT))
    if stale:
        raise SystemExit("not what design/twirl-lcd.json gives (run tools/design_gen.py): " + ", ".join(stale))
    if check:
        print("the firmware's tables and the prototype's match design/twirl-lcd.json")


if __name__ == "__main__":
    main()
