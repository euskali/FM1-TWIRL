// SPDX-License-Identifier: GPL-3.0-only
// web/backup.html's protocol and file, under Node, against a pretend FM-1 that answers as firmware/src/kit_backup.h
// does (HELLO, READ, ERASE, WRITE, DONE over SysEx, flash that only clears bits until erased). Backs up two songs and
// the settings, checks the file round trip, then spoils the flash and puts the backup back.
//     node tests/web_backup_test.mjs
import { readFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';

const html = readFileSync(fileURLToPath(new URL('../web/backup.html', import.meta.url)), 'utf8');
const src = html.match(/<script id="lib">([\s\S]*?)<\/script>/)[1];
const module = { exports: null };
new Function('module', src)(module);
const B = module.exports;
let bad = 0;
const check = (ok, what) => { console.log((ok ? '  ok   ' : '  NOT  ') + what); if (!ok) bad++; };
const eq = (a, b) => !!a === !!b && (!a || (a.length === b.length && a.every((x, i) => x === b[i])));

// pack7 as kit_backup.h: the top bits first
check(eq(B.pack7([0x80, 1, 2, 0xFF]), [0x09, 0, 1, 2, 0x7F]), 'pack7 puts the top bits first');
check(eq(B.unpack7(B.pack7([...Array(300).keys()].map(i => i * 37 & 255))), [...Array(300).keys()].map(i => i * 37 & 255)), 'unpack7 undoes pack7');
check(B.crc32(new TextEncoder().encode('123456789')) === 0xCBF43926, 'crc32 is the usual one (zlib, java.util.zip)');

// the pretend FM-1
const SET_AT = 0x9D000, BLOB_AT = 0x9E000, SLOTS_AT = 0xC2000;
const REG = [[SET_AT, 1], [BLOB_AT, 8], [SLOTS_AT, 32]];
const flash = new Uint8Array(0x100000).fill(0xFF);
let done = 0, erased = 0;
const inReg = (a, n) => REG.some(([at, s]) => a >= at && a + n <= at + s * 0x1000);
function fm1(m) {                                     // a request in -> the reply (or nothing)
  if (m[0] !== 0xF0 || m[1] !== 0x7D || m[2] !== 0x54 || m[3] !== 0x57) return null;
  const p = m.slice(4, m.length - 1), cmd = p[0], at = p[1] | p[2] << 7 | p[3] << 14, o = [0xF0, 0x7D, 0x54, 0x57, cmd];
  const a3 = [at & 127, at >> 7 & 127, at >> 14 & 127];
  if (cmd === 0) { o.push(1, 0, REG.length); for (const [a, s] of REG) o.push(a & 127, a >> 7 & 127, a >> 14 & 127, s); for (const c of 'TWIRL 0.2') o.push(c.charCodeAt(0)); o.push(0); }
  if (cmd === 1) { const n = p[4] | p[5] << 7; o.push(...a3); if (!inReg(at, n)) o.push(1); else o.push(0, ...B.pack7([...flash.slice(at, at + n)])); }
  if (cmd === 2) { o.push(...a3); if (at & 0xFFF || !inReg(at, 0x1000)) o.push(1); else { flash.fill(0xFF, at, at + 0x1000); erased++; o.push(0); } }
  if (cmd === 3) { const d = B.unpack7(p.slice(4)); o.push(...a3); if (!inReg(at, d.length)) o.push(1); else { d.forEach((x, i) => { flash[at + i] &= x; }); o.push(0); } }
  if (cmd === 4) { o.push(0); done++; }
  o.push(0xF7);
  return Uint8Array.from(o);
}
function record(magic, data) {
  const r = new Uint8Array(12 + data.length), v = new DataView(r.buffer);
  v.setUint32(0, magic, true); v.setUint32(4, data.length, true); v.setUint32(8, B.crc32(data), true); r.set(data, 12);
  return r;
}
function songData(tempo, len) { const d = new Uint8Array(3000).map((_, i) => i * 7 & 255); new DataView(d.buffer).setUint32(0, 0x54570007, true); d[4] = tempo; d[5] = len; return d; }
const setRec = record(B.STORE_MAGIC, Uint8Array.from([0x01, 0x01, 0x57, 0x54, 2, 0x1F, 0, 0]));
const s0 = record(B.SLOT_MAGIC, songData(100, 4)), s2 = record(B.SLOT_MAGIC, songData(132, 9));
flash.set(setRec, SET_AT); flash.set(s0, SLOTS_AT); flash.set(s2, SLOTS_AT + 2 * B.SLOT_BYTES);

// a link whose messages reach the FM-1 a moment later, and one in three times not at all the first time
let n = 0;
const L = B.link(m => { const r = fm1(m); if (r && n++ % 3 !== 1) setTimeout(() => L.feed(r), 1); });
const h = await B.sayHello(L);
check(h && h.name === 'TWIRL 0.2' && h.regions.length === 3 && h.regions[2].at === SLOTS_AT, 'HELLO: Twirl, its three regions');
const f = await B.backup(L);
check(eq(f.settings, setRec) && eq(f.slots[0], s0) && eq(f.slots[2], s2) && f.slots.filter(Boolean).length === 2, 'backup: the settings and the two songs, as they were');
check(B.openSong(f.settings) === 2 && B.song(f.slots[2]).tempo === 132 && B.song(f.slots[2]).len === 9 && !B.song(f.slots[1]), 'the file says song 3 is open, 132 BPM, 9 bars');
const g = B.fromBytes(B.toBytes(f));
check(g && g.firmware === f.firmware && g.whenMs === f.whenMs && g.slotsAt === SLOTS_AT && g.slots.every((s, i) => eq(s, f.slots[i])) && eq(g.settings, f.settings), 'the file reads back the same');
check(B.fromBytes(new Uint8Array(40)) === null, 'anything else is not a backup');

// spoil it: another song in place 2, song 1 gone, the settings changed; then put the backup back
flash.fill(0xFF, SLOTS_AT, SLOTS_AT + 3 * B.SLOT_BYTES);
flash.set(record(B.SLOT_MAGIC, songData(90, 1)), SLOTS_AT + B.SLOT_BYTES);
flash.set(record(B.STORE_MAGIC, Uint8Array.from([0x01, 0x01, 0x57, 0x54, 1, 0, 0, 0])), SET_AT);
const ok = await B.restore(L, g);
const at = (a, k) => flash.slice(a, a + k);
check(ok && done >= 1, 'restore: every step answered, DONE sent');
check(eq(at(SET_AT, setRec.length), setRec) && eq(at(SLOTS_AT, s0.length), s0) && eq(at(SLOTS_AT + 2 * B.SLOT_BYTES, s2.length), s2), 'the settings and both songs are back');
check(at(SLOTS_AT + B.SLOT_BYTES, 12).every(x => x === 0xFF), 'the place that was free in the backup is free again');
console.log(bad ? `${bad} NOT` : 'all ok');
process.exit(bad ? 1 : 0);
