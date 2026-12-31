/* SPDX-License-Identifier: GPL-3.0-only
 * Every page's: the INK button (the FM-1's six inks, remembered; on paper by day) and the drawing of a map, as the firmware draws it. */
export const INKS = [["ORANGE", "#ff9028", "#643c08"], ["WHITE", "#f0f0f0", "#000000"], ["GREEN", "#60ff80", "#105422"], ["BLUE", "#88c0ff", "#1e328c"], ["LILAC", "#c096ff", "#642882"], ["PINK", "#ffb0d8", "#8c102e"]];   /* each on black, and on paper (theme.js: day) */
export const inkNo = () => ink;
const day = () => document.documentElement.classList.contains("day");
let ink = 0;
try { ink = Math.max(0, INKS.findIndex((i) => i[0] === localStorage.getItem("insular-ink"))); } catch (e) {}
export const inkNow = () => INKS[ink][day() ? 2 : 1];
const wear = () => {
  document.documentElement.style.setProperty("--ink", inkNow());
  const b = document.getElementById("ink"); if (b) b.setAttribute("aria-label", `Ink: ${INKS[ink][0].toLowerCase()}. Change it`);
};
wear();
document.getElementById("ink")?.addEventListener("click", () => {
  ink = (ink + 1) % INKS.length; wear();
  try { localStorage.setItem("insular-ink", INKS[ink][0]); } catch (e) {}
});
addEventListener("themechange", wear);

export const GLYPH = [[0, 0, 0, 0, 0], [10, 21, 21, 4, 31], [31, 10, 31, 10, 10], [14, 31, 10, 14, 31], [21, 0, 21, 0, 21], [0, 14, 31, 27, 17], [14, 31, 4, 31, 31]];
export const NAME = ["", "FOUNTAIN", "GATE", "LANTERN", "COURT", "BRIDGE", "WELL"];
export const [N, E, S, W] = [1, 2, 4, 8];
export const glyph = (t, ports = E | W) => `<svg viewBox="0 0 7 7" shape-rendering="crispEdges" aria-hidden="true"><path d="${
  [[N, "M3 0h1v1H3z"], [S, "M3 6h1v1H3z"], [W, "M0 3h1v1H0z"], [E, "M6 3h1v1H6z"]].filter(([b]) => ports & b).map((a) => a[1]).join("")}${
  GLYPH[t].map((r, y) => [0, 1, 2, 3, 4].map((x) => (r & (16 >> x) ? `M${1 + x} ${1 + y}h1v1h-1z` : "")).join("")).join("")}"/></svg>`;
document.querySelectorAll("[data-cell]").forEach((el) => { el.insertAdjacentHTML("afterbegin", glyph(+el.dataset.cell, +(el.dataset.ports ?? 10))); });

/* the map on a 120 x 64 canvas: 4 dots of margin, 7 a square. st: {type(i), ports(i), sigs: [[x, y, h]..], phase, hit(i), end(i), cur, ghost} */
const back = (h) => (h === N ? S : h === S ? N : h === E ? W : E), dx = (h) => (h === E) - (h === W), dy = (h) => (h === S) - (h === N);
export function drawMap(c, st) {
  const ink = inkNow(), ground = day() ? "#ece8dc" : "#000", px = (x, y, w = 1, h = 1) => c.fillRect(x, y, w, h);
  const tone = (k) => { c.globalAlpha = k; };
  c.globalAlpha = 1; c.fillStyle = ground; px(0, 0, 120, 64); c.fillStyle = ink;
  for (let i = 0; i < 128; i++) { const x = i % 16, y = i >> 4; tone(st.cur >= 0 && (x === st.cur % 16 || y === st.cur >> 4) ? 1 : 0.4); px(4 + x * 7 + 3, 4 + y * 7 + 3); }
  tone(0.75);
  for (let i = 0; i < 128; i++) for (let h = 1; h < 16; h <<= 1) if (st.type(i) && st.ports(i) & h) {
    const run = []; let x = i % 16, y = i >> 4, o = -1;
    for (;;) { x += dx(h); y += dy(h); if (x < 0 || y < 0 || x > 15 || y > 7) break; if (st.type(y * 16 + x)) { o = y * 16 + x; break; } run.push([x, y]); }
    const ok = o >= 0 && st.type(o) !== 1 && st.ports(o) & back(h);
    for (const [a, b] of run) for (let k = 0; k < 7; k += ok ? 1 : 2) dx(h) ? px(4 + a * 7 + k, 4 + b * 7 + 3) : px(4 + a * 7 + 3, 4 + b * 7 + k);
  }
  tone(1);
  const wet = (i) => Math.min(i % 16, 15 - i % 16, i >> 4, 7 - (i >> 4)) < (st.sea || 0);   /* (TIDE: as src/ui.c's sea_tile) */
  const waves = (i) => { const x = 4 + (i % 16) * 7, y = 4 + (i >> 4) * 7; tone(1); c.fillStyle = ground; px(x, y, 7, 7); c.fillStyle = ink; tone(0.75); for (let k = 0; k < 7; k++) { if (((x + k + st.run) & 3) < 2) px(x + k, y + 1); if (((x + k + st.run + 2) & 3) < 2) px(x + k, y + 5); } tone(1); };
  if (st.sea) for (let i = 0; i < 128; i++) if (wet(i)) waves(i);
  const f = (st.phase * 7) >> 8;
  for (const [x, y, h, load] of st.sigs) { const a = 4 + x * 7 + 2 + dx(h) * f, b = 4 + y * 7 + 2 + dy(h) * f; c.fillStyle = ground; px(a - 1, b - 1, 5, 5); c.fillStyle = ink; px(a, b, 3, 3); if (load) { c.fillStyle = ground; px(a + 1, b + 1); c.fillStyle = ink; } }
  const cell = (i, t, p, on) => {
    const x = 4 + (i % 16) * 7, y = 4 + (i >> 4) * 7;
    if (wet(i)) { tone(0.5); for (let r = 1; r < 4; r++) for (let b = 0; b < 5; b++) if (GLYPH[t][r] & (16 >> b)) px(x + 1 + b, y + 1 + r); tone(1); return; }
    c.fillStyle = on ? ink : ground; px(x, y, 7, 7); c.fillStyle = on ? ground : ink;
    for (let r = 0; r < 5; r++) for (let b = 0; b < 5; b++) if (GLYPH[t][r] & (16 >> b)) px(x + 1 + b, y + 1 + r);
    if (!on) { if (p & N) px(x + 3, y); if (p & S) px(x + 3, y + 6); if (p & W) px(x, y + 3); if (p & E) px(x + 6, y + 3); }
    c.fillStyle = ink;
  };
  for (let i = 0; i < 128; i++) {
    if (st.type(i) && !(st.ghost && st.ghost.from === i)) cell(i, st.type(i), st.ports(i), st.hit(i));
    const e = st.end(i); if (e) { const x = 7 + (i % 16) * 7, y = 7 + (i >> 4) * 7, k = 1 + ((8 - e) / 3 | 0); px(x - k, y - k); px(x + k, y - k); px(x - k, y + k); px(x + k, y + k); }
  }
  if (st.ghost) { tone(0.75); cell(st.ghost.at, st.ghost.type, st.ghost.ports, false); tone(1); }
  if (st.cur >= 0) { const x = 3 + (st.cur % 16) * 7, y = 3 + (st.cur >> 4) * 7; c.fillStyle = ink; px(x, y, 9, 1); px(x, y + 8, 9, 1); px(x, y, 1, 9); px(x + 8, y, 1, 9); }
}

/* a picture the firmware has drawn (its fb, a byte a dot), w x h of it, in the page's ink */
export function paint(c, x, w = 120, h = 120, clear = false) {
  x.ink(day() ? 1 : 0); const u = new Uint8Array(x.memory.buffer);
  x.look(ink);
  const pal = [...Array(16)].map((_, i) => { const v = x.pal(i); return 0xff000000 | ((v & 31) * 255 / 31 | 0) << 16 | ((v >> 5 & 63) * 255 / 63 | 0) << 8 | ((v >> 11) * 255 / 31 | 0); });
  if (clear) pal[0] = 0;                              /* (on the page itself, not on a screen) */
  const im = c.createImageData(w, h), d = new Uint32Array(im.data.buffer), at = x.screen();
  for (let r = 0; r < h; r++) for (let q = 0; q < w; q++) d[r * w + q] = pal[u[at + r * 120 + q] & 15];
  c.putImageData(im, 0, 0);
}
