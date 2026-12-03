#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 euskali
"""What Twirl's screens must be: design/screens/*.png, drawn by the prototype (prototype/index.html).

Run it after the look changes (design/twirl-lcd.json and tools/design_gen.py, or the drawing in the prototype); the
firmware is then held to these by tests/look_test.py. Needs Playwright and Pillow:

    pip install playwright pillow && playwright install chromium
    python3 tools/proto_shots.py

The states are the ones tests/scripts/look.txt and lesson.txt bring the firmware to, and a few more for the documents.
"""
import base64
import io
from pathlib import Path

from PIL import Image
from playwright.sync_api import sync_playwright

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "design" / "screens"

SET = """(name) => {
  const f = window.__fm1; f.song = f.demoSong();
  Object.assign(f.ui, {view:'tracks', tr:2, pat:0, cur:0, slot:0, len:2, rec:false, last:[null,null,null,null], fitKey:''});
  Object.assign(f.play, {on:false, songMode:false, vStep:-1, vPat:0, vChain:0});
  Object.assign(f.lesson, {on:false, step:0});
  const o = {};
  if (name === 'boot') o.boot = true;
  if (name === 'notes-pitched') Object.assign(f.ui, {view:'edit', tr:2, cur:4});
  if (name === 'notes-drum') Object.assign(f.ui, {view:'edit', tr:0, cur:4});
  if (name === 'empty') f.ui.pat = 2;
  if (name === 'song' || name === 'toast') f.ui.view = 'song';
  if (name === 'toast') o.toast = ['SAVED', 'ok'];
  if (name === 'playing') Object.assign(f.play, {on:true, vStep:6, vPat:0});
  if (name === 'recording') { Object.assign(f.ui, {view:'edit', tr:3, cur:8, len:4, rec:true}); Object.assign(f.play, {on:true, vStep:9, vPat:0}); }
  if (name === 'song-playing') { f.song.chain = [0, 0, 1, 0, 2, 2, 1, 3, 4, 5, 6, 7]; Object.assign(f.ui, {view:'song', slot:6}); Object.assign(f.play, {on:true, songMode:true, vStep:3, vPat:2, vChain:5}); }
  if (name === 'lesson-1') Object.assign(f.lesson, {on:true, step:0});
  if (name === 'lesson-4') { f.ui.tr = 3; Object.assign(f.lesson, {on:true, step:3}); }
  if (name === 'lesson-5') { Object.assign(f.ui, {view:'edit', tr:3}); Object.assign(f.lesson, {on:true, step:4}); }
  if (name === 'lesson-8') { Object.assign(f.ui, {view:'edit', tr:3, cur:3}); f.ui.last[3] = 50; Object.assign(f.lesson, {on:true, step:7}); }
  if (name === 'lesson-10') { Object.assign(f.ui, {view:'song', tr:3}); Object.assign(f.lesson, {on:true, step:9}); }
  return f.frame(o);
}"""
NAMES = ["boot", "tracks", "notes-pitched", "notes-drum", "empty", "song", "toast", "playing", "recording", "song-playing",
         "lesson-1", "lesson-4", "lesson-5", "lesson-8", "lesson-10"]


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    with sync_playwright() as pw:
        browser = pw.chromium.launch()
        ctx = browser.new_context()
        ctx.route("**/*", lambda r: r.continue_() if r.request.url.startswith("file:") else r.abort())   # (the page's fonts: not needed)
        page = ctx.new_page()
        page.goto((ROOT / "prototype" / "index.html").as_uri(), wait_until="domcontentloaded")
        page.wait_for_function("window.__fm1 !== undefined")
        for name in NAMES:
            url = page.evaluate(SET, name)
            im = Image.open(io.BytesIO(base64.b64decode(url.split(",", 1)[1]))).convert("RGB")
            assert im.size == (240, 240), im.size
            im.save(OUT / (name + ".png"), optimize=True)
            print("design/screens/%s.png" % name)
        browser.close()


if __name__ == "__main__":
    main()
