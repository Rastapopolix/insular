/* SPDX-License-Identifier: GPL-3.0-only
 * The firmware's own engine and voice in the page (src/, as WebAssembly): play it, read and change its map. */
export const HEAD = 13, CELL = 21, SEA = HEAD + 128 * CELL, SIZE = SEA + 2;
/* a cell's bytes (insular.h cell_t) and the map's */
export const F = { type: 0, ports: 1, rate: 2, late: 3, note: 4, vel: 12, size: 13, walk: 14, net: 17, out: 18, och: 19, len: 20 };
const F_LANTERN = 3;                                       /* insular.h T_BELL */
export const G = { bpm: 1, root: 2, scale: 3, echo: 4, home: 5, ink: 6, mclk: 7, cclk: 8, cin: 9, verb: 10, tail: 11, swing: 12, tide: SEA, deep: SEA + 1 };

export async function engine(url) {
  const r = await fetch(url); if (!r.ok) throw new Error(`HTTP ${r.status}`);
  const x = (await WebAssembly.instantiate(await r.arrayBuffer(), {})).instance.exports;
  x.boot(44100);
  if (x.mapsize() !== SIZE) throw new Error("the page and its engine differ: reload");
  const u8 = () => new Uint8Array(x.memory.buffer);
  let ac = null, gain = null, heard = 0, vol = 0.8, node = null, last = performance.now();
  const e = {
    x,
    g: (k) => u8()[x.map() + k], setG: (k, v) => { u8()[x.map() + k] = v; },
    c: (i, k) => u8()[x.map() + HEAD + i * CELL + k], setC: (i, k, v) => { u8()[x.map() + HEAD + i * CELL + k] = v; },
    cell: (i) => u8().slice(x.map() + HEAD + i * CELL, x.map() + HEAD + (i + 1) * CELL),
    setCell: (i, b) => { u8().set(b, x.map() + HEAD + i * CELL); },
    bytes: () => u8().slice(x.map(), x.map() + SIZE),
    load: (b) => { if (b.length !== SIZE) return false; u8().set(b, x.in_buf()); return !!x.take(); },
    playing: () => !!x.is_playing(),
    play: () => { e.wake(); x.btn(10, 1); },
    hear: (i, step = 0) => { e.wake(); x.goto_(i); for (let k = 0; k < step; k++) x.enc(4, 1); x.key(25, 1); },
    volume: (v) => { vol = v; if (gain) gain.gain.value = v; },
    /* sound, from a press: a script node (it needs no second file); with none, frame() runs the map by the clock */
    wake: () => {
      if (!ac) {
        const A = window.AudioContext || window.webkitAudioContext; if (!A) return;
        ac = new A(); const m = e.bytes(); x.rate(ac.sampleRate); e.load(m);
        gain = ac.createGain(); gain.gain.value = vol; node = ac.createScriptProcessor(1024, 0, 2);
        node.onaudioprocess = (ev) => {
          heard = performance.now(); x.render(1024);
          const f = new Float32Array(x.memory.buffer), l = x.left() >> 2, q = x.right() >> 2;
          ev.outputBuffer.getChannelData(0).set(f.subarray(l, l + 1024)); ev.outputBuffer.getChannelData(1).set(f.subarray(q, q + 1024));
        };
        node.connect(gain); gain.connect(ac.destination);
      }
      if (ac.state !== "running") ac.resume().catch(() => {});
    },
    /* time on, when no sound carries it */
    run: () => {
      const now = performance.now(), dt = Math.min(now - last, 100); last = now;
      if (now - heard > 250) for (let n = Math.round(dt * 44.1); n > 0; n -= 1024) x.render(Math.min(n, 1024));
    },
    /* each frame: the map's state for site.js's drawMap */
    frame: (cur = -1, ghost = null) => {
      e.run();
      const m = u8(), h = m.slice(x.hits(), x.hits() + 128), d = m.slice(x.ends(), x.ends() + 128), b = m.slice(x.map() + HEAD, x.map() + SEA), sigs = [], takes = b.some((v, i) => i % CELL === F.net && v > 8 && b[i - F.net] === F_LANTERN);
      for (let k = 0, p = x.sigs(), n = x.sig_n(); k < n; k++) sigs.push([m[p + 4 * k], m[p + 4 * k + 1], m[p + 4 * k + 2], takes ? m[p + 4 * k + 3] >> 1 : 0]);
      x.draw();                                          /* (counts the flashes down, as on the FM-1) */
      return { type: (i) => b[i * CELL], ports: (i) => b[i * CELL + 1], hit: (i) => h[i] > 0, end: (i) => d[i], sigs, phase: x.phase(), sea: x.sea(), run: x.step_n() >> 1 & 3, cur, ghost };
    },
    /* what it would send since last asked: lines of text */
    sent: () => {
      const out = [], k = x.crow_text(), n = x.midi_n();
      if (k) out.push(...new TextDecoder().decode(u8().slice(x.crow_buf(), x.crow_buf() + k)).trim().split("\n").map((l) => `crow  ${l}`));
      const q = new Uint32Array(x.memory.buffer, x.midi_buf(), 64);
      for (let i = 0; i < n; i++) { const s = q[i] >> 8 & 255; if (s >= 0x90 && s < 0xA0) out.push(`MIDI  ch ${s - 143}  note ${q[i] >> 16 & 127}  velocity ${q[i] >>> 24}`); }
      return out;
    },
  };
  return e;
}
