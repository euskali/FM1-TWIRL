#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 euskali
"""What Twirl's screens must be: design/screens/*.png, drawn by the prototype (prototype/index.html).

Run it after the look changes (design/twirl-lcd.json and tools/design_gen.py, or the drawing in the prototype); the
firmware is then held to these by tests/look_test.py. Needs Playwright and Pillow:

    pip install playwright pillow && playwright install chromium
    python3 tools/proto_shots.py

The states are the ones the scripts tests/look_test.py names bring the firmware to, and a few more for the documents.
"""
import base64
import io
import os
from pathlib import Path

from PIL import Image
from playwright.sync_api import sync_playwright

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "design" / "screens"

SET = """(name) => {
  const f = window.__fm1; f.fresh(); f.take.snap = null; f.take.ask = false; Object.assign(f.beat, {on:false, i:0, was:null});
  Object.assign(f.ui, {view:'tracks', tr:2, pat:0, cur:0, slot:0, len:2, rec:false, last:[null,null,null,null,null], fitKey:'', lsn:0, sng:0, chord:[0,0,0,0,0], stay:false, gm:0});
  Object.assign(f.play, {on:false, songMode:false, vStep:-1, vPat:0, vChain:0});
  Object.assign(f.lesson, {on:false, which:0, step:0});
  f.shelf.long = false;
  Object.assign(f.gm, {run:false, tune:0, trk:2, judge:0, flash:0, beat:0, hits:0, streak:0, first:0}); f.gm.got.fill(0); f.gm.of.fill(0);
  const o = {}, ui = f.ui, shelf = f.shelf;
  let song = f.song;
  const les = (which, step) => Object.assign(f.lesson, {on:true, which, step});
  const hits = (d, steps) => steps.forEach(s => song.p[2].t[0].push({s, l:1, n:d}));
  const copyA = () => { song.p[2] = JSON.parse(JSON.stringify(song.p[0])); };
  if (name === 'boot') o.boot = true;
  if (name === 'notes-pitched') Object.assign(ui, {view:'edit', tr:2, cur:4});
  if (name === 'notes-drum') Object.assign(ui, {view:'edit', tr:0, cur:4});
  if (name === 'empty') ui.pat = 2;
  if (name === 'song' || name === 'toast') ui.view = 'song';
  if (name === 'toast') o.toast = ['SAVED', 'ok'];
  if (name === 'playing') Object.assign(f.play, {on:true, vStep:6, vPat:0});
  if (name === 'recording') { Object.assign(ui, {view:'edit', tr:3, cur:8, len:4, rec:true}); Object.assign(f.play, {on:true, vStep:9, vPat:0}); }
  if (name === 'song-playing') { song.chain = [0, 0, 1, 0, 2, 2, 1, 3, 4, 5, 6, 7]; Object.assign(ui, {view:'song', slot:6}); Object.assign(f.play, {on:true, songMode:true, vStep:3, vPat:2, vChain:5}); }
  // the lessons' list
  if (name === 'lessons') ui.view = 'lessons';
  if (name === 'lessons-2') Object.assign(ui, {view:'lessons', lsn:1});
  // FIRST STEPS, on the way through (tests/scripts/lesson.txt)
  if (name === 'lesson-1') les(0, 0);
  if (name === 'lesson-4') { ui.tr = 3; les(0, 3); }
  if (name === 'lesson-5') { Object.assign(ui, {view:'edit', tr:3}); les(0, 4); }
  if (name === 'lesson-8') { Object.assign(ui, {view:'edit', tr:3, cur:3}); ui.last[3] = 50; les(0, 7); }
  if (name === 'lesson-10') { Object.assign(ui, {view:'song', tr:3}); les(0, 9); }
  // MAKE A BEAT (tests/scripts/beat.txt): in pattern C, the drums
  if (name.indexOf('beat-') === 0 || name === 'lessons-beat') {
    Object.assign(ui, {view:'edit', pat:2, tr:0});
    const n = name === 'beat-1' ? 1 : name === 'beat-2' ? 2 : name === 'beat-3' ? 3 : name === 'beat-4' ? 4 : 5;
    if (n >= 3) { hits(0, [0, 4, 8, 12]); ui.cur = 13; ui.last[0] = 0; }
    if (n >= 4) { hits(2, [4, 12]); ui.last[0] = 2; }
    if (n >= 5) { hits(4, [2, 6, 10, 14]); ui.cur = 15; ui.last[0] = 4; }
    if (name === 'beat-1') ui.view = 'tracks';
    if (name === 'beat-1' || name === 'beat-2') o.toast = ['MAKE A BEAT', 'info'];   /* (just started: its name) */
    /* the steps shown: the start, the kicks, the kicks heard (PLAY HEARS THE KICK), the hats (with the snares heard:
     * SELECT TO A BOX), the beat heard (PLAY HEARS THE BEAT) */
    if (name === 'beat-done' || name === 'lessons-beat') shelf.learnt = 2; else les(1, [0, 1, 2, 7, 8][n - 1]);
    if (name === 'lessons-beat') ui.view = 'lessons';
  }
  // MAKE A SONG (tests/scripts/songl.txt): A copied to C, a note more in the copy, the copy added as a fifth bar
  if (name.indexOf('songl-') === 0 || name === 'lessons-songl') {
    const n = name === 'songl-1' ? 1 : name === 'songl-5' ? 5 : name === 'songl-7' ? 7 : name === 'songl-9' ? 9 : name === 'songl-10' ? 10 : 11;
    if (n >= 7) { copyA(); Object.assign(ui, {view:'edit', pat:2}); }
    if (n >= 9) { song.p[2].t[2].push({s:0, l:2, n:62}); Object.assign(ui, {view:'song', cur:2}); ui.last[2] = 62; }
    if (n >= 10) ui.slot = 4;
    if (n >= 11) song.chain.push(2);
    if (name === 'songl-1') o.toast = ['MAKE A SONG', 'info'];
    if (name === 'songl-done' || name === 'lessons-songl') shelf.learnt = 4; else les(2, n - 1);
    if (name === 'lessons-songl') ui.view = 'lessons';
  }
  // a sound's screen: LEAD's, as it comes
  if (name === 'sound') ui.view = 'sound';
  // MAKE A SOUND (tests/scripts/soundl.txt): LEAD's sound open; the flute picked; the wave SAW (NEW); its four knobs
  // turned; kept as MY 1
  if (name.indexOf('soundl-') === 0 || name === 'lessons-soundl') {
    const n = name === 'soundl-1' ? 1 : name === 'soundl-2' ? 2 : name === 'soundl-4' ? 4 : 11;
    if (n >= 2) ui.view = 'sound';
    if (n >= 4) { song.snd[2] = 1; song.wav[2] = 3; song.sld[2] = 0; song.shp[2] = [4, 3, 4, 4]; }
    if (n >= 11) { song.wav[2] = 4; song.shp[2] = [6, 2, 6, 7]; }
    if (n <= 4) o.toast = ['MAKE A SOUND', 'info'];
    if (name === 'soundl-done' || name === 'lessons-soundl') {
      shelf.learnt = 8; shelf.mine[0] = {wave:4, slide:0, shp:[6, 2, 6, 7]}; song.snd[2] = 40;   // (MY 1: 40, MY0)
    } else les(3, {1:0, 2:1, 4:3, 11:12}[n]);
    if (name === 'lessons-soundl') ui.view = 'lessons';
  }
  // the songs (tests/scripts/songs.txt): the first day; the cursor on an empty one; a new song in 3, a note put in it;
  // song 1 opened again; song 3 erased; and brought back
  if (name === 'songs' || name === 'songs-new') { ui.view = 'songs'; ui.sng = name === 'songs' ? 0 : 2; }
  if (name === 'song-new' || name === 'songs-two' || name === 'song-1' || name.indexOf('songs-') === 0 && name !== 'songs-new') {
    const three = f.newSong();
    shelf.songs[0] = f.demoSong();
    if (name === 'song-new') { shelf.cur = 2; f.song = three; o.toast = ['NEW SONG', 'ok']; }
    else {
      three.p[0].t[2].push({s:0, l:2, n:60});
      if (name === 'songs-two') { shelf.cur = 2; f.song = three; Object.assign(ui, {view:'songs', sng:2}); }
      else {
        if (name !== 'songs-erased') shelf.songs[2] = three;
        if (name === 'song-1') o.toast = ['SONG 1', 'info']; else Object.assign(ui, {view:'songs', sng:2});
        if (name === 'songs-erased') o.toast = ['SONG 3 ERASED', 'danger'];
        if (name === 'songs-back') o.toast = ['SONG 3 IS BACK', 'ok'];
        if (name === 'songs-copied') { shelf.songs[3] = three; ui.sng = 3; o.toast = ['COPIED TO 4', 'ok']; }
      }
    }
    song = f.song;
  }
  // the count-in (tests/scripts/rec.txt): REC on; PLAY: the first beat, the third; the pattern, on its third step
  if (name === 'rec-armed' || name.indexOf('count-') === 0 || name === 'rec-step-3') {
    ui.rec = true;
    if (name !== 'rec-armed') f.play.on = true;
    if (name === 'count-1') o.count = 1;
    if (name === 'count-3') o.count = 3;
    if (name === 'rec-step-3') Object.assign(f.play, {vStep:2, vPat:0});
  }
  // RECORD A TUNE (tests/scripts/recl.txt): started; REC on; the count-in's first beat; a note recorded (D4 on LEAD's
  // second step) and stopped (KEEP IT, SAVE KEEPS IT); over; the lessons, DONE on it
  if (name.indexOf('recl-') === 0 || name === 'lessons-recl') {
    const n = name === 'recl-1' ? 1 : name === 'recl-2' ? 2 : name === 'recl-count' ? 3 : 5;
    if (n >= 2 && name !== 'recl-done' && name !== 'lessons-recl') ui.rec = true;
    if (name === 'recl-count') { f.play.on = true; o.count = 1; }
    if (n <= 2) o.toast = ['RECORD A TUNE', 'info'];
    if (n >= 5) song.p[0].t[2].push({s:1, l:1, n:62});
    if (n >= 5 && name !== 'recl-done' && name !== 'lessons-recl') f.take.ask = true;   /* (stopped: KEEP IT) */
    if (name === 'recl-done' || name === 'lessons-recl') shelf.learnt = 16; else les(4, n - 1);
    if (name === 'lessons-recl') ui.view = 'lessons';
  }
  // a lesson with no room in the song (tests/scripts/fullbeat.txt): MAKE A BEAT in a new song in place 2
  if (name === 'fullbeat-1' || name === 'fullbeat-2') {
    shelf.songs[0] = f.demoSong(); shelf.cur = 1; f.song = f.newSong(); song = f.song;
    Object.assign(ui, {tr:0, pat:0, cur:0}); les(1, 0);
    if (name === 'fullbeat-1') o.toast = ['MAKE A BEAT', 'info']; else Object.assign(ui, {view:'songs', sng:1});
  }
  // chords and the editor's last step (tests/scripts/chords.txt): LEAD, pattern H, DREAMY, C4 on step 5, then on 16
  if (name === 'chord-1' || name === 'chord-2') {
    Object.assign(ui, {view:'edit', tr:2, pat:7, cur:4, chord:[0, 0, 4, 0]});
    f.frame({});                      /* (drawn once empty, as the firmware has by then: the window fits the empty pattern) */
    f.keyDown(7); f.keyUp(7);
    ui.cur = 4;
    if (name === 'chord-2') { ui.cur = 15; f.keyDown(7); f.keyUp(7); }
  }
  // the cursor staying put (tests/scripts/stay.txt): LEAD, pattern H; C4, then D4 in its place, then C4 and D4 together;
  // then moving on again, E4 added
  if (name === 'stay-1' || name === 'stay-2') {
    Object.assign(ui, {view:'edit', tr:2, pat:7, cur:0, stay:true});
    f.frame({});
    f.keyDown(7); f.keyUp(7); f.keyDown(9); f.keyUp(9);
    f.keyDown(7); f.keyDown(9); f.keyUp(7); f.keyUp(9);
    if (name === 'stay-2') { ui.stay = false; f.keyDown(11); f.keyUp(11); }
  }
  // a take thrown away (tests/scripts/take.txt): D4 recorded on LEAD's second step, stopped: KEEP IT; FX: gone again
  if (name === 'take-ask' || name === 'take-toss') {
    ui.rec = true;
    if (name === 'take-ask') { song.p[0].t[2].push({s:1, l:1, n:62}); f.take.ask = true; }
  }
  // the song's scale (tests/scripts/scale.txt): HAPPY on the song's screen; then LEAD, pattern H: C#4 and F#4 played
  if (name === 'scale-song' || name === 'scale-edit') {
    song.scale = 1;
    if (name === 'scale-song') ui.view = 'song';
    else { Object.assign(ui, {view:'edit', tr:2, pat:7, cur:0}); f.frame({}); f.keyDown(8); f.keyUp(8); f.keyDown(13); f.keyUp(13); }
  }
  // the siren (tests/scripts/siren.txt): LEAD's sound, PRESETS back two: SIREN; LFO: the wobble quick again (NEW)
  if (name === 'siren' || name === 'siren-quick') {
    ui.view = 'sound'; f.sndPick(2, 23);
    if (name === 'siren-quick') song.sld[2] = 0;
  }
  // the bigger kit (tests/scripts/kit.txt): pattern H, the drums, each of the ten put in on its own step, in turn
  if (name === 'kit') {
    Object.assign(ui, {view:'edit', tr:0, pat:7, cur:0}); f.frame({});
    for (const k of [0, 2, 4, 6, 7, 9, 11, 12, 14, 16]) { f.keyDown(k); f.keyUp(k); }
  }
  // accents (tests/scripts/accent.txt): pattern H, the drums: a kick held on (LOUD) on step 1, one tapped on step 5;
  // then LEAD, C4 held on on step 9
  if (name === 'accent-drums' || name === 'accent-lead') {
    Object.assign(ui, {view:'edit', tr:0, pat:7, cur:0}); f.frame({});
    f.keyDown(0); f.keyUp(0); song.p[7].t[0][0].a = 1;
    ui.cur = 4; f.keyDown(0); f.keyUp(0);
    if (name === 'accent-lead') {
      Object.assign(ui, {tr:2, cur:8}); f.frame({});
      f.keyDown(7); f.keyUp(7); song.p[7].t[2][0].a = 1;
    }
  }
  // a picture for each sound (tests/scripts/sndpics.txt): LEAD's sound, UFO, BOT, SEAL; SEAL with the wave before AAH
  if (name.indexOf('sndpic-') === 0) {
    ui.view = 'sound'; f.sndPick(2, {'sndpic-ufo':8, 'sndpic-bot':22, 'sndpic-seal':20, 'sndpic-new':20}[name]);
    if (name === 'sndpic-new') f.turn('SELECT', -1);
  }
  // a picture for each song (tests/scripts/songpic.txt): KNOB 1 gives the open song 1 a heart; a new song in 3 gets a
  // cat; KNOB 1 on song 1 while 3 is open: OPEN IT FIRST
  if (name === 'songpic') { song.pic = 2; ui.view = 'songs'; ui.sng = 0; }
  if (name === 'songpic-two' || name === 'songpic-warn') {
    const one = f.demoSong(), three = f.newSong();
    one.pic = 2; three.pic = 5; shelf.songs[0] = one; shelf.cur = 2; f.song = three;
    Object.assign(ui, {view:'songs', sng:name === 'songpic-two' ? 2 : 0});
    if (name === 'songpic-warn') o.toast = ['OPEN IT FIRST', 'warn'];
  }
  // level 0, a mute (tests/scripts/mute.txt): BASS selected and muted; the toast, then without; a key on it
  if (name === 'mute' || name === 'mute-toast' || name === 'mute-key') {
    ui.tr = 1; song.lvl[1] = 0;
    if (name === 'mute-toast') o.toast = ['BASS MUTED', 'info'];
    if (name === 'mute-key') { f.keyDown(7); f.keyUp(7); o.toast = ['BASS IS MUTED', 'warn']; }
  }
  // swing (tests/scripts/swing.txt): KNOB 3 two on, on the song's screen: SWING 2 under the tempo
  if (name === 'swing-song') { song.swing = 2; ui.view = 'song'; }
  // beats (tests/scripts/grooves.txt): the drums of pattern A; KNOB 4 one on: ROCK; two more: FUNK; FX: as they were
  if (name === 'groove-rock' || name === 'groove-funk' || name === 'groove-undo') {
    Object.assign(ui, {view:'edit', tr:0, pat:0, cur:0});
    f.turn('K4', 1);
    if (name !== 'groove-rock') f.turn('K4', 2);
    if (name === 'groove-undo') f.press('FX');
  }
  // playing along (tests/scripts/along.txt): PLAY ALONG under the lessons; the tunes; TWINKLE counted in; two caught;
  // three; the fourth missed; stopped (the tunes, TWINKLE under the cursor); YOUR SONG gone through, none caught
  if (name === 'lessons-along') Object.assign(ui, {view:'lessons', lsn:8});
  if (name === 'tunes' || name === 'tunes-twinkle' || name === 'tunes-done') ui.view = 'game';
  if (name === 'tunes-twinkle') ui.gm = 1;
  if (name === 'tunes-done') { f.gm.of[0] = 28; }
  if (name.indexOf('along-') === 0) {
    const at = {'along-count':[-90, 1, 0, 0, 0, 0], 'along-caught':[32, 0, 2, 2, 1, 2], 'along-3':[76, 0, 3, 3, 0, 3],
                'along-miss':[94, 0, 3, 0, 2, 4]}[name];
    ui.view = 'game'; ui.gm = 1; f.gmBuild(1);
    Object.assign(f.gm, {run:true, now:at[0], beat:at[1], hits:at[2], streak:at[3], judge:at[4], judgeT:1e12, first:at[5]});
    for (let i = 0; i < at[5]; i++) f.gm.notes[i].st = i < 3 ? 1 : 2;
  }
  // six tracks and long patterns (tests/scripts/long.txt): pattern A two bars, on the song's screen; PAD in the
  // editor, its second bar, C3 put in; the tracks on that bar; playing, on its second bar's fifth step; one bar again
  // (the note gone) and FX (two bars, the note back): the song's screen as at first
  if (name.indexOf('long-') === 0) {
    shelf.long = true; song.bars[0] = 2;
    if (name === 'long-song') Object.assign(ui, {view:'song', slot:0});
    else {
      Object.assign(ui, {view:'edit', tr:4, cur:16}); f.frame({});   /* (the window fitted to the empty bar first) */
      song.p[0].t[4].push({s:16, l:2, n:48}); ui.last[4] = 48;
      Object.assign(ui, {view:name === 'long-edit' ? 'edit' : 'tracks', tr:4, cur:18});
      if (name === 'long-playing') Object.assign(f.play, {on:true, vStep:20, vPat:0});
    }
  }
  // MY SONGS (tests/scripts/mine.txt): started; the songs, the cursor on 3; a new song in 3, C4 put in on LEAD; the
  // songs, the cursor back on 1; song 1 open again; over: the lessons, DONE on it
  if (name.indexOf('mine-') === 0 || name === 'lessons-mine') {
    const three = f.newSong();
    if (name !== 'mine-1' && name !== 'mine-3') shelf.songs[0] = f.demoSong();
    if (name === 'mine-1') o.toast = ['MY SONGS', 'info'];
    if (name === 'mine-3') Object.assign(ui, {view:'songs', sng:2});
    if (name === 'mine-5') {
      shelf.cur = 2; f.song = three; Object.assign(ui, {view:'edit', tr:2, cur:0});
      f.frame({}); f.keyDown(7); f.keyUp(7);
    }
    if (name === 'mine-7' || name === 'mine-8') {
      three.p[0].t[2].push({s:0, l:2, n:60});
      if (name === 'mine-7') { shelf.cur = 2; f.song = three; Object.assign(ui, {view:'songs', sng:0}); }
      else shelf.songs[2] = three;
    }
    song = f.song;
    if (name === 'lessons-mine') { shelf.learnt = 32; ui.view = 'lessons'; }
    else les(5, {'mine-1':0, 'mine-3':2, 'mine-5':4, 'mine-7':6, 'mine-8':7}[name]);
  }
  // BASS AND BEAT (tests/scripts/bassl.txt): started, in pattern C; its drums open; ROCK put in, the bass open: boxes on
  // 1 2 3 4; C on each beat (C2: BASS is two octaves down); over: the lessons, DONE on it
  if (name.indexOf('bassl-') === 0 || name === 'lessons-bassl') {
    Object.assign(ui, {pat:2, tr:0, cur:0, len:4});
    if (name === 'bassl-1') o.toast = ['BASS AND BEAT', 'info'];
    if (name !== 'bassl-1') ui.view = 'edit';
    if (name === 'bassl-4' || name === 'bassl-8') { f.turn('K4', 1); f.turn('ALGORITHM', 1); f.frame({}); }
    if (name === 'bassl-8') for (let i = 0; i < 4; i++) { f.keyDown(7); f.keyUp(7); }
    if (name === 'lessons-bassl') { shelf.learnt = 64; ui.view = 'lessons'; }
    else les(6, {'bassl-1':0, 'bassl-2':1, 'bassl-4':5, 'bassl-8':6}[name]);
  }
  // A TUNE ON TOP (tests/scripts/tunel.txt): started, BASS picked; the song's screen; HAPPY, back to the tracks; LEAD's
  // editor, C4 D4 E4 G4 played (in HAPPY's notes); over: the lessons, DONE on it
  if (name.indexOf('tunel-') === 0 || name === 'lessons-tunel') {
    ui.tr = 1;
    if (name === 'tunel-1') o.toast = ['A TUNE ON TOP', 'info'];
    if (name === 'tunel-2') ui.view = 'song';
    if (name === 'tunel-4' || name === 'tunel-6') song.scale = 1;
    if (name === 'tunel-6') {
      Object.assign(ui, {view:'edit', tr:2, cur:0}); f.frame({});
      for (const k of [7, 9, 11, 14]) { f.keyDown(k); f.keyUp(k); }
    }
    if (name === 'lessons-tunel') { shelf.learnt = 128; ui.view = 'lessons'; }
    else les(7, {'tunel-1':0, 'tunel-2':1, 'tunel-4':3, 'tunel-6':5}[name]);
  }
  // back to new (tests/scripts/new.txt)
  if (name === 'like-new') { les(0, 0); o.toast = ['LIKE NEW', 'danger']; }
  return f.frame(o);
}"""
NAMES = ["boot", "tracks", "notes-pitched", "notes-drum", "empty", "song", "toast", "playing", "recording", "song-playing",
         "lessons", "lessons-2", "lesson-1", "lesson-4", "lesson-5", "lesson-8", "lesson-10",
         "beat-1", "beat-2", "beat-3", "beat-4", "beat-5", "beat-done", "lessons-beat",
         "songl-1", "songl-5", "songl-7", "songl-9", "songl-10", "songl-11", "songl-done", "lessons-songl",
         "sound", "soundl-1", "soundl-2", "soundl-4", "soundl-11", "soundl-done", "lessons-soundl",
         "songs", "songs-new", "song-new", "songs-two", "song-1", "songs-erased", "songs-back", "songs-open-1", "songs-copied",
         "recl-1", "recl-2", "recl-count", "recl-5", "recl-done", "lessons-recl",
         "rec-armed", "count-1", "count-3", "rec-step-3", "like-new", "fullbeat-1", "fullbeat-2", "chord-1", "chord-2", "stay-1", "stay-2", "take-ask", "take-toss", "scale-song", "scale-edit", "swing-song", "siren", "siren-quick", "kit", "mute", "mute-toast", "mute-key", "songpic", "songpic-two", "songpic-warn", "sndpic-ufo", "sndpic-bot", "sndpic-seal", "sndpic-new", "accent-drums", "accent-lead", "groove-rock", "groove-funk", "groove-undo",
         "lessons-along", "tunes", "along-count", "along-caught", "along-3", "along-miss", "tunes-twinkle", "tunes-done",
         "long-song", "long-edit", "long-tracks", "long-playing",
         "mine-1", "mine-3", "mine-5", "mine-7", "mine-8", "lessons-mine",
         "bassl-1", "bassl-2", "bassl-4", "bassl-8", "lessons-bassl",
         "tunel-1", "tunel-2", "tunel-4", "tunel-6", "lessons-tunel"]


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    with sync_playwright() as pw:
        browser = pw.chromium.launch(**({"executable_path": os.environ["PW_CHROMIUM"]} if os.environ.get("PW_CHROMIUM") else {}))   # (PW_CHROMIUM: a Chromium of your own)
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
