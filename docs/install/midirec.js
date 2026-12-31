/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis
 * RECORD MIDI, for every firmware's install page: what the FM-1 sends over USB MIDI, as a Standard MIDI File in your
 * downloads. After Tessera's web editor (web/editor.html MidiRec). One file, the same everywhere: change it in one place,
 * then copy it. After a change: node tests/midirec_test.mjs.
 *   midiRecorder({ root, Updater, id, name, file, tracks, log })
 *     root: the element it fills; Updater: fm1ota.js's; id: the firmware's identity ("FM-1_733"); name: "Reel"; file: the
 *     file's name before the date; tracks: { 10: "Drums" }, names for channels 1 to 16 (else CH n) */
export const PPQ = 480;

/* The notes are kept as they come. Time is the FM-1's clock when it sends one (24 a quarter; its Start puts the clip's top on
 * the bar), otherwise the computer's clock at bpm, from the first note. bars: stop after that many 4/4 bars (0: until stop) */
export class MidiRec {
  constructor(bpm = 120, bars = 0) {
    this.bpm = bpm > 0 ? bpm : 120; this.bars = bars;
    this.ev = [];                  /* { beat, s, d1, d2 } in the order they came */
    this.on = new Map();           /* ch << 7 | note: how many times it is held */
    this.base = null;              /* "clock" or "ms": what times the clip */
    this.t0 = 0; this.ticks = -1; this.tickMs = 0; this.tick0Ms = 0; this.tickN = 0; this.shift = 0;
    this.started = false; this.endBeat = null;
  }
  beatAt(ms) {
    if (this.base === "clock") {
      if (this.ticks < 0) return 0;
      const per = this.tickN > 1 ? (this.tickMs - this.tick0Ms) / (this.tickN - 1) : 60000 / this.bpm / 24;
      return (this.ticks + Math.min(Math.max((ms - this.tickMs) / per, 0), 0.999)) / 24 - this.shift;
    }
    return this.base === "ms" ? (ms - this.t0) * this.bpm / 60000 : 0;
  }
  /* a message at ms (Web MIDI's timeStamp): true once the recording has ended */
  feed(data, ms) {
    if (this.endBeat !== null || !data || !data.length) return this.endBeat !== null;
    const s = data[0];
    if (s === 0xFA) {              /* Start: the top of the clip; what came before it is dropped */
      this.ev = []; this.on.clear(); this.base = "clock"; this.ticks = -1; this.tickN = 0; this.shift = 0; this.started = true;
      return false;
    }
    if (s === 0xF8) {
      if (this.base === null) this.base = "clock";
      if (this.base !== "clock") return this.due(ms);
      this.ticks++; if (!this.tickN) this.tick0Ms = ms;
      this.tickMs = ms; this.tickN++;
      return this.due(ms);
    }
    if (s === 0xFC) { if (this.started || this.ev.length) this.end(this.beatAt(ms)); return this.endBeat !== null; }
    const kind = s & 0xF0, ch = s & 15;
    if ((kind !== 0x90 && kind !== 0x80) || data.length < 3 || this.due(ms)) return this.endBeat !== null;
    const note = data[1] & 127, vel = data[2] & 127, key = ch << 7 | note, held = this.on.get(key);
    if (kind === 0x90 && vel) {
      if (this.base === null) { this.base = "ms"; this.t0 = ms; }
      if (this.base === "clock" && !this.started && !this.ev.length) this.shift = Math.floor(this.beatAt(ms));
      if (held) this.ev.push({ beat: this.beatAt(ms), s: 0x80 | ch, d1: note, d2: 0 });
      this.on.set(key, 1); this.ev.push({ beat: this.beatAt(ms), s: 0x90 | ch, d1: note, d2: vel });
    } else if (held) { this.on.delete(key); this.ev.push({ beat: this.beatAt(ms), s: 0x80 | ch, d1: note, d2: 0 }); }
    return false;
  }
  due(ms) {
    if (this.endBeat === null && this.bars > 0 && (this.ev.length || this.started) && this.beatAt(ms) >= this.bars * 4) this.end(this.bars * 4);
    return this.endBeat !== null;
  }
  end(beat) {                      /* a note still held ends here */
    if (this.endBeat !== null) return;
    this.endBeat = Math.max(beat, this.ev.length ? this.ev[this.ev.length - 1].beat : 0);
    for (const key of this.on.keys()) this.ev.push({ beat: this.endBeat, s: 0x80 | key >> 7, d1: key & 127, d2: 0 });
    this.on.clear();
  }
  notes() { return this.ev.reduce((n, e) => n + ((e.s & 0xF0) === 0x90 ? 1 : 0), 0); }
  tempo() {                        /* the clock's when it was timed for a beat or more, else bpm */
    return this.base === "clock" && this.tickN > 24 ? Math.round(6000000 / ((this.tickMs - this.tick0Ms) / (this.tickN - 1) * 24)) / 100 : this.bpm;
  }
  smf(name = "", tracks = {}) {    /* empty if no note came */
    if (this.endBeat === null) this.end(0);
    return this.notes() ? smf(this.ev, this.tempo(), name, this.endBeat, tracks) : new Uint8Array(0);
  }
}

/* a Standard MIDI File: format 1, 480 a quarter; the tempo, 4/4 and the name, then a track for each channel with notes.
 * ev: { beat, s, d1, d2 }; at the same tick an off goes before an on */
export function smf(ev, bpm, name, endBeat, tracks = {}) {
  const vlq = (n) => { const b = [n & 127]; while ((n >>= 7) > 0) b.unshift(n & 127 | 128); return b; };
  const text = (s) => [...new TextEncoder().encode(String(s).slice(0, 64))], u32 = (n) => [n >>> 24, n >> 16 & 255, n >> 8 & 255, n & 255];
  const chunk = (id, body) => [...text(id), ...u32(body.length), ...body], tick = (b) => Math.max(Math.round(b * PPQ), 0), endTick = tick(endBeat);
  const track = (items) => {
    const out = []; let at = 0;
    for (const [t, bytes] of items) { for (const b of vlq(Math.max(t - at, 0))) out.push(b); for (const b of bytes) out.push(b); at = Math.max(t, at); }
    out.push(...vlq(Math.max(endTick - at, 0)), 0xFF, 0x2F, 0);
    return chunk("MTrk", out);
  };
  const us = Math.round(60000000 / bpm), named = (s) => { const t = text(s); return [0, [0xFF, 3, t.length, ...t]]; };
  const chans = [...new Set(ev.map((e) => e.s & 15))].sort((a, b) => a - b);
  const all = [track([named(name), [0, [0xFF, 0x51, 3, us >> 16 & 255, us >> 8 & 255, us & 255]], [0, [0xFF, 0x58, 4, 4, 2, 24, 8]]])];
  for (const ch of chans) {
    const mine = ev.filter((e) => (e.s & 15) === ch).map((e, i) => ({ e, i, t: tick(e.beat) })).sort((a, b) => a.t - b.t || a.i - b.i);
    all.push(track([named(tracks[ch + 1] || `CH ${ch + 1}`), ...mine.map(({ e, t }) => [t, [e.s, e.d1, e.d2]])]));
  }
  const out = chunk("MThd", [0, 1, all.length >> 8, all.length & 255, PPQ >> 8, PPQ & 255]);
  for (const t of all) for (const b of t) out.push(b);
  return Uint8Array.from(out);
}

export function midiRecorder({ root, Updater, id, name, file, tracks = {}, log = () => {} }) {
  const el = (tag, o = {}, ...kids) => { const e = Object.assign(document.createElement(tag), o); e.append(...kids); return e; };
  const len = el("select"), bpm = el("input", { type: "number", min: 20, max: 300, value: 120 });
  for (const n of [0, 4, 8, 16, 32, 64]) len.append(el("option", { value: String(n), textContent: n ? `${n} bars` : "Until STOP" }));
  const go = el("button", { type: "button", className: "btn", textContent: "RECORD" }), stop = el("button", { type: "button", className: "btn", textContent: "STOP AND SAVE", disabled: true });
  const status = el("p", { className: "mr-status" }); status.setAttribute("role", "status"); status.setAttribute("aria-live", "polite");
  root.classList.add("midirec");
  root.append(el("style", { textContent: ".midirec .mr-row { display: flex; flex-wrap: wrap; gap: 12px; align-items: center; margin: 12px 0; } .midirec select, .midirec input { font: inherit; padding: 6px 8px; border: 2px solid; background: transparent; color: inherit; border-radius: 0; } .midirec option { color: #000; background: #fff; } .midirec input { width: 5.5em; } .midirec .mr-status:empty { display: none; }" }),
    el("div", { className: "mr-row" }, el("label", {}, "Length ", len), el("label", {}, "BPM, if no clock comes ", bpm)), el("div", { className: "mr-row" }, go, stop), status);
  const say = (s) => { status.textContent = s; };
  let rec = null, port = null, timer = 0, was = "";
  const free = () => { if (!port) return; port.input.onmidimessage = null; for (const p of [port.input, port.output]) if (p.close) Promise.resolve(p.close()).catch(() => {}); port = null; };
  const show = () => { go.disabled = !!rec || !!was; stop.disabled = !rec; len.disabled = bpm.disabled = !!rec; };
  function save(why = "") {
    const r = rec; if (!r) return;
    rec = null; clearInterval(timer);
    if (r.endBeat === null) r.end(r.beatAt(performance.now()));
    free(); show();
    const bytes = r.smf(name, tracks);
    if (!bytes.length) { say(`${why}No notes came. Check that ${name} sends them out over MIDI, as above, and that something plays.`); return; }
    const d = new Date(), p2 = (n) => String(n).padStart(2, "0"), f = `${file}-${d.getFullYear()}-${p2(d.getMonth() + 1)}-${p2(d.getDate())}-${p2(d.getHours())}${p2(d.getMinutes())}${p2(d.getSeconds())}.mid`;
    const a = el("a", { href: URL.createObjectURL(new Blob([bytes], { type: "audio/midi" })), download: f });
    a.click(); setTimeout(() => URL.revokeObjectURL(a.href), 4000);
    say(`${why}Saved: ${f}, ${r.notes()} notes at ${r.tempo()} BPM, in your downloads.`);
  }
  go.addEventListener("click", async () => {
    if (rec || was) return;
    was = "looking"; show();
    try {
      if (!navigator.requestMIDIAccess) throw new Error("This browser has no Web MIDI. Use Chrome or Edge.");
      let midi;
      say(`Looking for ${name}...`);
      try { midi = await navigator.requestMIDIAccess({ sysex: true }); }
      catch (_) { throw new Error("The browser refused MIDI access. Allow it (the icon in the address bar) and try again."); }
      const up = new Updater(midi, log), d = await up.find((i) => i.text === id);
      if (!d) throw new Error(up.scan && up.scan.busy && up.scan.busy.length ? "Another app holds the FM-1's MIDI port. Close it (a DAW, the editor, another tab) and try again."
        : `No FM-1 running ${name} found. Connect it by USB, with USB HOST off, and try again.`);
      d.link.close(); port = d.link;
      rec = new MidiRec(+bpm.value, +len.value);
      port.input.onmidimessage = (e) => { if (rec && rec.feed(e.data, e.timeStamp || performance.now())) save(); };
      midi.addEventListener?.("statechange", (e) => { if (rec && port && e.port.state === "disconnected" && (e.port === port.input || e.port === port.output)) save("The FM-1 was disconnected. "); });
      timer = setInterval(() => { if (!rec) return; if (rec.due(performance.now())) { save(); return; } const n = rec.notes(); if (n || rec.started) say(`Recording: ${n} note${n === 1 ? "" : "s"}.`); }, 250);
      say("Ready. Press PLAY on the FM-1.");
    } catch (e) { say(e.message); log(String(e && e.stack || e)); free(); }
    was = ""; show();
  });
  stop.addEventListener("click", () => save());
  addEventListener("pagehide", free);
  show();
}
