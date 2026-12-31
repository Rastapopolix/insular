// SPDX-License-Identifier: GPL-3.0-only
// node tests/midirec_test.mjs: RECORD MIDI (docs/install/midirec.js): the clock's time, the computer's, the file it writes. The same file in every firmware's repo
import assert from "assert";
import { MidiRec, smf } from "../docs/install/midirec.js";
const read = (b) => {                                       /* a small reader: [{ name, notes: [tick, on, note, vel], end, tempo }] */
  const s = (i, n) => String.fromCharCode(...b.slice(i, i + n)), u = (i) => (b[i] << 24 | b[i + 1] << 16 | b[i + 2] << 8 | b[i + 3]) >>> 0;
  assert.equal(s(0, 4), "MThd"); assert.deepEqual([...b.slice(8, 14)], [0, 1, b[10], b[11], 1, 224]);
  const out = []; let at = 14;
  while (at < b.length) {
    assert.equal(s(at, 4), "MTrk"); const end = at + 8 + u(at + 4), t = { notes: [] }; let now = 0; at += 8;
    while (at < end) {
      let d = 0; do d = d << 7 | b[at] & 127; while (b[at++] & 128); now += d;
      if (b[at] === 0xFF) { const k = b[at + 1], n = b[at + 2], p = at + 3; if (k === 3) t.name = new TextDecoder().decode(b.slice(p, p + n)); if (k === 0x51) t.tempo = b[p] << 16 | b[p + 1] << 8 | b[p + 2]; if (k === 0x2F) t.end = now; at = p + n; }
      else { t.notes.push([now, (b[at] & 0xF0) === 0x90 ? 1 : 0, b[at + 1], b[at + 2]]); at += 3; }
    }
    assert.equal(at, end); out.push(t);
  }
  assert.equal(out.length, b[10] << 8 | b[11]); return out;
};
const near = (a, b, d = 24) => assert(Math.abs(a - b) <= d, `${a} is not near ${b}`);
/* with a clock: a clip from its Start, ended by STOP; a note from before it is dropped */
let r = new MidiRec(90, 0), ms = 1000; const per = 60000 / 100 / 24;
r.feed([0xF8], ms); r.feed([0x90, 40, 90], ms); r.feed([0xFA], ms += 3);
for (let i = 0; i < 96; i++) { r.feed([0xF8], ms += per); if (i % 24 === 0) r.feed([0x92, 60 + i / 24, 80], ms + 1); if (i % 24 === 12) r.feed([0x82, 60 + (i - 12) / 24, 0], ms + 1); if (i === 48) r.feed([0x99, 36, 100], ms); }
assert(r.feed([0xFC], ms += per)); let f = read(r.smf("Reel", { 10: "Drums" }));
assert.deepEqual(f.map((t) => t.name), ["Reel", "CH 3", "Drums"]); near(60000000 / f[0].tempo, 100, 0.2);
assert.equal(f[1].notes.length, 8); f[1].notes.forEach((n, i) => { near(n[0], i * 240); assert.equal(n[1], i % 2 ? 0 : 1); });
assert.deepEqual(f[2].notes.map((n) => n[1]), [1, 0]); assert.equal(f[1].end, f[2].end);
/* no clock: the first note is the top, at the BPM given; it stops itself after its bars, a held note with it */
r = new MidiRec(120, 1); r.feed([0x90, 60, 100], 5000); r.feed([0x90, 60, 0], 5500); r.feed([0x90, 64, 100], 6000);
assert(!r.due(6900)); assert(r.due(7001)); f = read(r.smf("x"));
assert.deepEqual(f[1].notes.map((n) => [n[0], n[1]]), [[0, 1], [480, 0], [960, 1], [1920, 0]]); assert.equal(f[1].end, 1920); near(f[0].tempo, 500000, 1);
/* the same note again before its off: the first is ended; another channel is another note */
r = new MidiRec(120); r.feed([0x90, 60, 100], 0); r.feed([0x91, 60, 100], 10); r.feed([0x90, 60, 90], 500); r.feed([0x80, 60, 0], 750); f = read(r.smf("x"));
assert.deepEqual(f[1].notes.map((n) => n[1]), [1, 0, 1, 0]); assert.equal(f[2].notes.length, 2);
/* a clock already running (no Start): the clip begins on the beat of its first note */
r = new MidiRec(120); ms = 0; for (let i = 0; i < 100; i++) { r.feed([0xF8], ms += per); if (i === 60) r.feed([0x90, 60, 100], ms); if (i === 72) r.feed([0x80, 60, 0], ms); } f = read(r.smf("x")); near(f[1].notes[0][0], 240);
/* nothing played: no file; CCs, bends and SysEx are left out */
r = new MidiRec(120); r.feed([0xB0, 1, 2], 0); r.feed([0xE0, 1, 2], 1); r.feed([0xF0, 1, 0xF7], 2); r.feed([0xFC], 3); assert.equal(r.smf("x").length, 0);
/* two bytes of a length, and a name that isn't ASCII */
f = read(smf([{ beat: 0, s: 0x90, d1: 60, d2: 1 }, { beat: 100, s: 0x80, d1: 60, d2: 0 }], 60, "Größe", 100)); assert.equal(f[1].notes[1][0], 48000); assert.equal(f[0].name, "Größe");
console.log("midirec: ok");
