/* SPDX-License-Identifier: GPL-3.0-only
 * The install's picture: a street along three shores, laid as the install goes, with the firmware's landmarks (src/shore.c: the
 * same cells) and a signal at its head, which crosses from shore to shore by boat. 120 x 120 cells, a tone each, as on the
 * FM-1: 0 the ground, 1 the ink, 2 its dim, 3 faint. */
const FONT = { "%": [24, 25, 2, 4, 8, 19, 3], "0": [14, 17, 19, 21, 25, 17, 14], "1": [4, 12, 4, 4, 4, 4, 14], "2": [14, 17, 1, 2, 4, 8, 31], "3": [31, 2, 4, 2, 1, 17, 14], "4": [2, 6, 10, 18, 31, 2, 2], "5": [31, 16, 30, 1, 1, 17, 14], "6": [6, 8, 16, 30, 17, 17, 14], "7": [31, 1, 2, 4, 8, 8, 8], "8": [14, 17, 17, 14, 17, 17, 14], "9": [14, 17, 17, 15, 1, 2, 12], A: [14, 17, 17, 31, 17, 17, 17], D: [28, 18, 17, 17, 17, 18, 28], E: [31, 16, 16, 30, 16, 16, 31], I: [14, 4, 4, 4, 4, 4, 14], L: [16, 16, 16, 16, 16, 16, 31], N: [17, 17, 25, 21, 19, 17, 17], O: [14, 17, 17, 17, 17, 17, 14], P: [30, 17, 17, 30, 16, 16, 16], R: [30, 17, 17, 30, 20, 18, 17], S: [15, 16, 16, 14, 1, 1, 30], T: [31, 4, 4, 4, 4, 4, 4], U: [17, 17, 17, 17, 17, 17, 14] };
const PIC = {
  gate: [0x401, 0x7FF, 0x3FE, 0x124, 0x7FF, 0x104, 0x104, 0x104, 0x104, 0x38E],
  lantern: [0x20, 0xF8, 0x3FE, 0x18C, 0x1FC, 0x70, 0x70, 0x70, 0x1FC, 0x3FE],
  pine: [0x78, 0x1FE, 0x20, 0x3E0, 0x7F7, 0x5F, 0x60, 0x20, 0x20, 0x70],
  fountain: [0, 0, 0, 0, 0x70, 0x20, 0x20, 0x7FF, 0x3FE, 0xF8],
};
const ARCH = [0x5, 0x17, 0x58, 0x60, 0x187, 0x118, 0x220, 0x440, 0x40, 0x80, 0x80, 0x80];      /* the bridge's left half, mirrored */
const WATER = [[0, 0xD8, 0x124, 0x222, 0x202, 0, 0, 0], [0x1AC, 0x272, 0x451, 0x421, 0x401, 0x401, 0, 0]];   /* the fountain's: low; leaping as the signal leaves */
const TILE = [[0, 1], [4, 0], [8, 0], [0, 4], [4, 4], [8, 5], [0, 8], [4, 9], [8, 8]], ROUND = [0, 1, 2, 7, -1, 3, 6, 5, 4];   /* a court's tiles; the walk round them */
const BOAT = ["...#..", ".###..", "######", ".####."];
/* the three shores: their lines, and what stands on each, by its left column. The middle one is walked right to left */
const LINE = [50, 81, 112], LEFT = 5, RIGHT = 114, RUN = RIGHT - LEFT, CROSS = LINE[1] - LINE[0], ROW = RUN + CROSS;
export const ALL = 3 * RUN + 2 * CROSS;                         /* the street's length, in cells */
export const STOPS = [
  [["fountain", 8], ["lantern", 27], ["court", 50], ["lantern", 74], ["gate", 97]],
  [["court", 96], ["lantern", 73], ["arch", 38], ["pine", 12]],
  [["lantern", 12], ["gate", 35], ["court", 59], ["lantern", 83], ["pine", 102]],
].flatMap((r, row) => r.map(([kind, x]) => { const mid = x + (kind === "arch" ? 12 : 5); return { kind, x, row, at: row * ROW + (row === 1 ? RIGHT - mid : mid - LEFT) }; }));
const clamp = (v, a = 0, b = 1) => Math.max(a, Math.min(b, v));

/* at: how much of the street is laid; run: where the signal is (at its head, unless told); none: no signal; stopped: ms since
 * the install failed; word: what stands over it. Returns the 14400 cells */
export function street({ at, run = at, none = false, stopped = 0, word = "" }) {
  const f = new Uint8Array(14400);
  const px = (x, y, c, top = 0) => { if (x >= 0 && x < 120 && y >= top && y < 120) f[y * 120 + x] = c; };
  const box = (x, y, w, h, c) => { for (let j = 0; j < h; j++) for (let i = 0; i < w; i++) px(x + i, y + j, c); };
  for (let row = 0; row < 3; row++) {
    const s = row * ROW;
    for (let i = 0; i <= RUN; i++) {
      const x = row === 1 ? RIGHT - i : LEFT + i;
      if (s + i <= at) px(x, LINE[row], 1);
      else if (i % 7 === 3 || (stopped && i % 2 === 0 && s + i < at + 90)) px(x, LINE[row], 3);   /* (stopped: dotted on, as a street that doesn't arrive) */
    }
    if (row < 2) for (let i = 3; i < CROSS - 2; i += 3) px((row ? LEFT : RIGHT) + (i % 2 ? 0 : 1), LINE[row] + i, s + RUN + i <= at ? 2 : 3);
  }
  for (const { kind, x, row, at: here } of STOPS) {
    const up = clamp((at - here + 8) / 12), near = none ? 0 : clamp(1 - (Math.abs(run - here) - 3) / 16);   /* (how far it has risen; how near the signal is) */
    if (up <= 0) continue;
    const y = LINE[row], tall = kind === "court" || kind === "arch" ? 12 : 10, whole = up >= 1, top = whole ? 0 : y - Math.ceil(tall * up);
    const put = (a, b, c) => { if (whole || b < y) px(a, b, c, top); };
    if (kind === "court") {                            /* its tiles sound one after the other as the signal passes */
      TILE.forEach(([u, v], i) => {
        const solid = ROUND[i] >= 0 && ROUND[i] === Math.floor(near * 8);
        for (let b = 0; b < 3; b++) for (let a = 0; a < 3; a++) put(x + u + a, y - 12 + v + b, !solid && a === 1 && b === 1 ? 0 : i === 4 ? 2 : 1);
      });
    } else if (kind === "arch") {
      ARCH.forEach((r, v) => { for (let u = 0; u < 21; u++) if (r >> (10 - (u < 11 ? u : 20 - u)) & 1) put(x + u + 2, y - 12 + v, 1); });
      for (let v = 8; v < 12; v++) { const u = v < 10 ? 1 : 0; put(x + u, y - 12 + v, 1); put(x + 24 - u, y - 12 + v, 1); }
    } else {
      const p = PIC[kind], each = (go) => p.forEach((r, v) => { for (let u = 0; u < 11; u++) if (r >> (10 - u) & 1) go(u, v); });
      if (kind === "lantern" && near > 0) {                      /* the lantern: its window lights, a glow round it */
        const r = 4 + Math.round(3 * near);
        for (let v = -r; v <= r && v < 7; v++) for (let u = -r; u <= r; u++) if (!((u + v) & 1) && u * u + v * v <= r * r + 1) put(x + 5 + u, y - 7 + v, near > 0.5 ? 1 : 2);
        each((u, v) => { for (let b = -1; b < 2; b++) for (let a = -1; a < 2; a++) if (y - 10 + v + b < y) put(x + u + a, y - 10 + v + b, 0); });
      }
      each((u, v) => put(x + u, y - 10 + v, kind === "gate" || kind === "fountain" ? 1 : 2));
      if (kind === "fountain") WATER[near > 0 ? 1 : 0].forEach((r, v) => { for (let u = 0; u < 11; u++) if (r >> (10 - u) & 1) put(x + u, y - 10 + v, near > 0.5 ? 1 : 2); });
      if (kind === "lantern" && at >= here) for (let u = 4; u < 7; u++) put(x + u, y - 7, 1);
      if (whole) each((u, v) => { const b = y + 11 - v; if (!((x + u + 9 - v) & 1)) px(x + u, b, 3); });   /* upside down in the water, every other cell */
    }
  }
  if (!none) {
    const row = Math.min(2, Math.floor(run / ROW)), d = run - row * ROW, on = d <= RUN || row === 2;
    const x = Math.round(on ? (row === 1 ? RIGHT - d : LEFT + Math.min(d, RUN)) : row ? LEFT : RIGHT), y = Math.round(on ? LINE[row] : LINE[row] + d - RUN);
    if (stopped) {                                            /* it goes out */
      const r = 1 + Math.min(4, Math.floor(stopped / 90));
      if (stopped < 600) for (const [u, v] of [[-1, -1], [1, -1], [-1, 1], [1, 1]]) px(x + u * r, y - 3 + v * r, 1);
    } else if (on) { box(x - 2, y - 5, 5, 5, 0); box(x - 1, y - 4, 3, 3, 1); }
    else {
      const l = clamp(x, 4, 116); box(l - 4, y - 3, 8, 6, 0);
      BOAT.forEach((r, v) => [...r].forEach((h, u) => { if (h === "#") px(l - 3 + u, y - 2 + v, 1); })); px(l - 1, y + 3, 2);
    }
  }
  const x0 = 61 - word.length * 6;
  [...word].forEach((ch, n) => FONT[ch].forEach((r, v) => { for (let b = 0; b < 5; b++) if (r & (16 >> b)) box(x0 + (n * 6 + b) * 2, 8 + v * 2, 2, 2, 1); }));
  return f;
}

/* onto a 120 x 120 canvas, in the page's ink over its ground ("#rrggbb"), the dims as the firmware's (src/ui.c INKS, ui_pal) */
export function paint(c, f, ink, ground, day) {
  const rgb = (h) => [1, 3, 5].map((i) => parseInt(h.slice(i, i + 2), 16)), a = rgb(ink), g = rgb(ground), k = day ? 0.7 : 0.84;
  const tone = [0, 1, k, k / 2].map((s) => a.map((v, i) => Math.round(v * s + g[i] * (1 - s)))), im = c.createImageData(120, 120);
  f.forEach((t, i) => { im.data.set(tone[t], i * 4); im.data[i * 4 + 3] = 255; });
  c.putImageData(im, 0, 0);
}
