/* SPDX-License-Identifier: GPL-3.0-only
 * The FM-1 of the web simulators: Tessera's drawing of it (web/sim/index.html: its layout, its lights, its eight shells),
 * itself after Felucca's page by Leo Kuroshita. One file, the same in Rinse, Insular and Carpincho: change
 * tools/shell/shell.js in tessera-notes, then copy it to each.
 *   const fm = fm1(div, { screen, button(bit, on), key(k, on), turn(role, n), master(0 .. 1), start(), names, down });
 *   fm.canvas; fm.lights(b => 0 | 1 | 2, k => 0 | 1 | 2); fm.press("btn" | "key", id, on); fm.turn(role, n); fm.fail(words)
 * Bits: FX SEL ENV LFO EDIT GLO HOME SAVE ARP SEQ PLAY REC OCT- OCT+. Roles: SELECT ALGORITHM PRESETS KNOB 1 .. 4. Keys: 0 is F3. */
export const ROW = ["FX", "SEL", "ENV", "LFO", "EDIT", "GLO", "HOME", "SAVE", "ARP", "SEQ", "PLAY", "REC", "OCT-", "OCT+"];
export const ROLE = ["SELECT", "ALGORITHM", "PRESETS", "KNOB 1", "KNOB 2", "KNOB 3", "KNOB 4"];
export const WHITE = [0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26], BLACK = [1, 3, 5, 8, 10, 13, 15, 17, 20, 22, 25];
const AFTER = [0, 1, 2, 4, 5, 7, 8, 9, 11, 12, 14];             /* the white key each black one follows */
const KNOBS = ["MASTER", "SELECT", "PRESETS", "ALGORITHM", "KNOB 1", "KNOB 2", "KNOB 3", "KNOB 4"];
/* after the FM-1's own layout, and for a phone held upright: the screen larger, the keys across the whole width */
export const LAYOUTS = {
  wide: {
    w: 1000, h: 624, screen: [292, 44, 256],
    knobs: [[105, 100, 24], [215, 100, 24], [105, 205, 24], [215, 205, 24], [610, 100, 22], [714, 100, 22], [818, 100, 22], [922, 100, 22]],
    trays: [[50, 250, 220, 50], [568, 160, 400, 140]],
    oct: [[60, 258, 90, 34], [170, 258, 90, 34]],
    grid: [582, 174, 54, 48, 63, 62], keybed: [36, 332, 928, 256],
  },
  tall: {
    w: 600, h: 1070, screen: [130, 104, 340],
    knobs: [[66, 64, 24], [186, 64, 24], [414, 64, 24], [534, 64, 24], [90, 512, 26], [230, 512, 26], [370, 512, 26], [510, 512, 26]],
    trays: [[14, 572, 572, 146], [150, 728, 300, 62]],
    oct: [[164, 737, 128, 44], [308, 737, 128, 44]],
    grid: [24, 582, 86, 60, 94, 70], keybed: [14, 800, 572, 256],
  },
};
/* the FM-1's shell colours, by eye from product photos (Tessera's): body, trays, buttons and keys, their edge and words, the
 * slits' dark, the words on the body, REC's red where it is lost; the lights between dark and lit are mixed from them */
export const SHELLS = [
  { id: "black", name: "Black", body: "#1b1b1d", tray: "#29292c", btn: "#3b3b40", edge: "#505056", btnInk: "#e4e4e6", slit: "#121214", label: "#d6d6d8", litInk: "#1b1b1d" },
  { id: "mint", name: "Black / mint", body: "#1d1d1f", tray: "#5fc9ad", btn: "#7cd9c0", edge: "#4bb398", btnInk: "#0f2e27", slit: "#1e3a33", label: "#d6d6d8", lit: "#f2fffa", fixed: ["#95e3ce", "#3f6a5f"] },
  { id: "lavender", name: "Lavender", body: "#b8acdf", tray: "#a394d4", btn: "#cbc1ee", edge: "#9283c8", btnInk: "#2a2240", slit: "#463c6c", label: "#2a2240" },
  { id: "orange", name: "Orange", body: "#ee8a30", tray: "#dc7720", btn: "#f6a656", edge: "#c86a16", btnInk: "#3a1e05", slit: "#6a3a10", label: "#2e1804" },
  { id: "cream-grey", name: "Cream / grey", body: "#ebe5d5", tray: "#9b9b9e", btn: "#b6b6b9", edge: "#88888c", btnInk: "#1e1e20", slit: "#3a3a3d", label: "#3a3630" },
  { id: "cream-blue", name: "Cream / blue", body: "#ebe5d5", tray: "#4f7fc4", btn: "#6f99d7", edge: "#3e6cb0", btnInk: "#0d1d36", slit: "#1c3460", label: "#3a3630" },
  { id: "cream-brick", name: "Cream / brick", body: "#ebe5d5", tray: "#b4523c", btn: "#c96b53", edge: "#9a4230", btnInk: "#2b0d06", slit: "#4c1a10", label: "#3a3630" },
  { id: "hot-pink", name: "Hot pink", body: "#d6346c", tray: "#c42a60", btn: "#cf2f67", edge: "#a91f50", btnInk: "#fde8ef", slit: "#5e0f2c", label: "#fde8ef", litInk: "#3a0c20", rec: "#ffe08a" },
];
const STORE = "tessera-sim-shell";                              /* Tessera's own: the FM-1 you have is the same on every simulator */
const lin = (h) => [1, 3, 5].map((i) => (parseInt(h.slice(i, i + 2), 16) / 255) ** 2.2);
const mix = (a, b, s) => { const q = lin(b); return "#" + lin(a).map((v, i) => Math.round(255 * (v + (q[i] - v) * s) ** (1 / 2.2)).toString(16).padStart(2, "0")).join(""); };   /* in linear light */
const CSS = `
.fm1 { position: relative; width: 100%; user-select: none; -webkit-user-select: none; -webkit-touch-callout: none; touch-action: manipulation; }
.fm1 svg { position: absolute; inset: 0; width: 100%; height: 100%; pointer-events: none; }
.fm1 canvas { position: absolute; image-rendering: crisp-edges; image-rendering: pixelated; background: #000; }
.fm1 .hit { position: absolute; touch-action: none; cursor: pointer; -webkit-tap-highlight-color: transparent; border-radius: 10px; }
.fm1 .hit.knob { cursor: ns-resize; border-radius: 50%; }
.fm1 .hit:focus-visible { outline: 2px solid var(--f-lit); outline-offset: 2px; }
.fm1 .face, .fm1 .slit { transition: fill .05s; }
.fm1 .dim .btn { fill: var(--f-btn-dim); } .fm1 .lit .btn { fill: var(--f-lit); filter: drop-shadow(0 0 4px rgba(230, 255, 247, .7)); } .fm1 .lit text { fill: var(--f-lit-ink); }
.fm1 .slit { fill: var(--f-slit); } .fm1 .dim .slit { fill: var(--f-slit-dim); } .fm1 .lit .slit { fill: #fff; filter: drop-shadow(0 0 3px rgba(255, 255, 255, .8)); }
.fm1 .held .face { stroke: var(--f-lit); stroke-width: 3; } .fm1 .latched .face { stroke: #79b8ff; stroke-width: 3; }
.fm1 .start { position: absolute; inset: 0; display: grid; place-content: center; justify-items: center; gap: 12px; background: rgba(0, 0, 0, .45); border-radius: 4% / 6%; }
.fm1 .start[hidden] { display: none; }
.fm1 .start button { font: 24px/1 var(--px, "Tessera Mono", ui-monospace, monospace); min-height: 0; padding: 12px 28px 10px; background: var(--ink); color: #000; border: 2px solid var(--ink); border-radius: 0; cursor: pointer; }
:root.day .fm1 .start button { color: #fff; } .fm1 .start button:hover { filter: invert(1); }
.fm1 .start p { margin: 0; padding: 0 16px; max-width: 32em; text-align: center; color: #fff; }
.fm1-say { min-height: 1.5em; margin: 12px auto 0; text-align: center; font: 16px/1.5 var(--px, "Tessera Mono", ui-monospace, monospace); color: var(--ink); max-width: none; }
.fm1-shells { display: flex; flex-wrap: wrap; justify-content: center; align-items: center; gap: 6px 10px; margin: 6px 0 0; font: 14px/1 var(--px, "Tessera Mono", ui-monospace, monospace); text-transform: uppercase; color: var(--ink); }
.fm1-shells button { display: grid; justify-items: center; gap: 4px; padding: 4px; min-width: 64px; min-height: 0; background: none; border: 2px solid transparent; border-radius: 0; color: inherit; font: 11px/1.15 var(--px, "Tessera Mono", ui-monospace, monospace); text-transform: uppercase; cursor: pointer; }
.fm1-shells button:hover, .fm1-shells button[aria-pressed="true"] { border-color: var(--ink); background: none; color: inherit; }
.fm1-shells button:focus-visible { outline: 2px solid var(--ink); outline-offset: 2px; }
.fm1-shells i { width: 30px; height: 30px; border-radius: 50%; box-sizing: border-box; border: 8px solid; box-shadow: 0 0 0 1px #777; }
@media (max-width: 700px) { .fm1-shells button { min-width: 0; } .fm1-shells button span { position: absolute; width: 1px; height: 1px; overflow: hidden; clip-path: inset(50%); } }
`;

export function fm1(root, o) {
  const NS = "http://www.w3.org/2000/svg", make = (tag, cls) => { const e = document.createElement(tag); if (cls) e.className = cls; return e; };
  if (!document.getElementById("fm1-css")) { const s = make("style"); s.id = "fm1-css"; s.textContent = CSS; document.head.append(s);
    document.head.append(Object.assign(make("link"), { rel: "stylesheet", href: "https://fonts.googleapis.com/css2?family=DotGothic16&display=swap", onload: () => document.fonts?.load("16px DotGothic16").then(() => fit(), () => {}) })); }   /* DotGothic16, SIL OFL 1.1: the knobs' labels */
  root.classList.add("fm1"); root.setAttribute("role", "group"); root.setAttribute("aria-label", "The FM-1");
  const svg = document.createElementNS(NS, "svg"), canvas = make("canvas"), start = make("div", "start"), go = make("button"), words = make("p"), say = make("p", "fm1-say"), box = make("div", "fm1-shells");
  svg.setAttribute("aria-hidden", "true"); canvas.width = canvas.height = 240; canvas.setAttribute("role", "img"); canvas.setAttribute("aria-label", o.screen);
  go.type = "button"; go.textContent = "SWITCH ON"; words.hidden = true; start.append(go, words); root.replaceChildren(svg, canvas, start); root.after(say, box);
  const el = (tag, at, up = svg) => { const e = document.createElementNS(NS, tag); for (const k in at) e.setAttribute(k, at[k]); up.append(e); return e; };
  const SANS = "-apple-system, 'Helvetica Neue', Arial, sans-serif";
  const label = (up, x, y, s, size, ink = "var(--f-label)", font = SANS) => { el("text", { x, y, "text-anchor": "middle", "font-family": font, "font-size": size, "font-weight": 600, fill: ink, "letter-spacing": ".04em" }, up).textContent = s; };

  /* ---- what is held: by a pointer, a key of the computer's, or latched (Shift-click, or a right click) ---- */
  let on = false, master = 0.72, saying = 0, L = null;
  const parts = { btn: [], key: [] }, knobs = [], by = new Map(), was = { btn: 0, key: 0 }, latch = { btn: 0, key: 0 }, angle = ROLE.map(() => 0);
  const nameOf = (kind, id) => { const n = o.names?.[kind]?.[id]; if (kind === "key") return n || `KEY ${id + 1}`; const at = (kind === "btn" ? ROW : ROLE)[id]; return n ? `${at}: ${n}` : at; };
  const tell = (s, for_ = 2500) => { say.textContent = s; clearTimeout(saying); saying = setTimeout(() => { say.textContent = o.hint || ""; }, for_); };
  function sync(kind) {
    let m = latch[kind]; for (const [k, i] of by.values()) if (k === kind) m |= 1 << i;
    const ch = m ^ was[kind]; was[kind] = m;
    parts[kind].forEach((p, i) => { p.g.classList.toggle("held", !!(m >> i & 1)); p.g.classList.toggle("latched", !!(latch[kind] >> i & 1)); if (kind === "btn") p.hit.setAttribute("aria-pressed", String(!!(m >> i & 1))); });
    for (let i = 0; i < 27; i++) if (ch >>> i & 1) (kind === "btn" ? o.button : o.key)(i, m >>> i & 1);
  }
  const hold = (who, kind, id) => { if (!on) return; by.set(who, [kind, id]); tell(nameOf(kind, id)); sync(kind); };
  const free = (who) => { const b = by.get(who); if (b) { by.delete(who); sync(b[0]); } };
  addEventListener("blur", () => { by.clear(); sync("btn"); sync("key"); });
  for (const t of ["pointerup", "pointercancel", "lostpointercapture"]) root.addEventListener(t, (e) => free(e.pointerId));

  /* ---- the knobs: up or right is clockwise, by the larger of the two (o.down: a role that goes down the screen as it turns) ---- */
  const spin = (k) => { if (k?.ind) k.ind.setAttribute("transform", `rotate(${k.role < 0 ? -135 + 270 * master : angle[k.role]} ${k.x} ${k.y})`); };
  function turn(role, n) {
    if (!n || !on) return;
    const k = knobs.find((q) => q.role === role);
    if (role < 0) { master = Math.max(0, Math.min(1, master + n / 64)); o.master(master); level(k); tell(`MASTER ${Math.round(master * 100)} %`); }
    else { angle[role] = (angle[role] + n * 18) % 360; o.turn(role, n); tell(nameOf("knob", role)); }
    spin(k); k.g.classList.add("held"); clearTimeout(k.ring); k.ring = setTimeout(() => { if (!k.drag) k.g.classList.remove("held"); }, 250);
  }
  const level = (k) => { k.hit.setAttribute("aria-valuemin", 0); k.hit.setAttribute("aria-valuemax", 100); k.hit.setAttribute("aria-valuenow", Math.round(master * 100)); };
  function bindKnob(k) {
    let at = null, acc = 0, wheel = 0, was = 0, v = 0; const flip = o.down?.includes(k.role) ? -1 : 1;
    k.hit.addEventListener("pointerdown", (e) => { e.preventDefault(); k.hit.setPointerCapture(e.pointerId); at = [e.clientX, e.clientY]; acc = v = 0; was = e.timeStamp; k.drag = true; k.g.classList.add("held"); });
    k.hit.addEventListener("pointermove", (e) => {
      if (!at) return;
      const dx = e.clientX - at[0], dy = (at[1] - e.clientY) * flip, d = Math.abs(dx) > Math.abs(dy) ? dx : dy; at = [e.clientX, e.clientY];
      /* the mouse: a detent every 3 px, and up to 2.5 times as many in a quick drag, so a long range is a hand's width (Theo, 2026-12-31); Shift: every 8, fine. A finger: every 8 */
      const fine = e.shiftKey || e.pointerType === "touch"; v += (Math.abs(d) / Math.max(4, e.timeStamp - was) - v) * .3; was = e.timeStamp;
      acc += k.role < 0 ? d / (fine ? 3 : 2) : fine ? d / 8 : d / 3 * (1 + 1.5 * Math.max(0, Math.min(1, (v - .25) / .75)));   /* v: px a ms */
      const n = Math.trunc(acc); if (n) { acc -= n; turn(k.role, n); }
    });
    for (const t of ["pointerup", "pointercancel", "lostpointercapture"]) k.hit.addEventListener(t, () => { at = null; k.drag = false; k.g.classList.remove("held"); });
    k.hit.addEventListener("wheel", (e) => {
      e.preventDefault(); const dy = (e.deltaMode === 1 ? e.deltaY * 33 : e.deltaY) * flip;
      if (Math.abs(dy) >= 50) { wheel = 0; turn(k.role, dy < 0 ? 1 : -1); return; }   /* a notch: one detent; a trackpad: by distance */
      wheel -= dy; const n = Math.trunc(wheel / 25); if (n) { wheel -= n * 25; turn(k.role, n); }
    }, { passive: false });
    k.hit.addEventListener("keydown", (e) => { const d = { ArrowUp: flip, ArrowRight: 1, ArrowDown: -flip, ArrowLeft: -1 }[e.key]; if (d) { e.preventDefault(); e.stopPropagation(); turn(k.role, d); } });
  }
  function bindPress(p, kind, id) {
    p.hit.addEventListener("pointerdown", (e) => {
      e.preventDefault(); if (!on) return;
      if (e.shiftKey || e.button === 2 || latch[kind] >> id & 1) { latch[kind] ^= 1 << id; tell(nameOf(kind, id) + (latch[kind] >> id & 1 ? ", HELD" : "")); sync(kind); return; }
      p.hit.setPointerCapture(e.pointerId); hold(e.pointerId, kind, id);
    });
    p.hit.addEventListener("keydown", (e) => { if (e.key === "Enter" || e.key === " ") { e.preventDefault(); e.stopPropagation(); if (!e.repeat) hold("focus", kind, id); } });
    p.hit.addEventListener("keyup", () => free("focus")); p.hit.addEventListener("blur", () => free("focus"));
  }

  /* ---- the drawing ---- */
  function build(name) {
    L = LAYOUTS[name]; svg.innerHTML = ""; svg.setAttribute("viewBox", `0 0 ${L.w} ${L.h}`); root.style.aspectRatio = `${L.w} / ${L.h}`;
    for (const h of root.querySelectorAll(".hit")) h.remove();
    knobs.length = parts.btn.length = parts.key.length = 0;
    el("rect", { x: 4, y: 4, width: L.w - 8, height: L.h - 8, rx: 40, fill: "var(--f-body)", stroke: "rgba(0, 0, 0, .28)", "stroke-width": 2 });   /* (an edge: cream on a page by day) */
    for (const [x, y, w, h] of L.trays) el("rect", { x, y, width: w, height: h, rx: 14, fill: "var(--f-tray)" });
    const [sx, sy, ss] = L.screen, inset = ss / 32, pc = (v, of) => `${v / of * 100}%`;
    el("rect", { x: sx, y: sy, width: ss, height: ss, rx: 18, fill: "#0b0b0c" });
    Object.assign(canvas.style, { left: pc(sx + inset, L.w), top: pc(sy + inset, L.h), width: pc(ss - 2 * inset, L.w), height: pc(ss - 2 * inset, L.h) });
    KNOBS.forEach((n, i) => {
      const [x, y, r] = L.knobs[i], g = el("g", {}), role = ROLE.indexOf(n);
      el("circle", { cx: x, cy: y, r: r + 5, fill: "#141415" }, g); el("circle", { cx: x, cy: y, r, fill: "#2a2a2d", stroke: "#3a3a3e", "stroke-width": 2, class: "face" }, g);
      const ind = role < 0 ? el("line", { x1: x, y1: y - r + 5, x2: x, y2: y - r + 14, stroke: "#d6d6d8", "stroke-width": 3, "stroke-linecap": "round" }, g) : null;   /* (the others turn without end: no mark, as on the FM-1) */
      label(g, x, y - r - 12, n, 16, undefined, "'DotGothic16', " + SANS); el("circle", { cx: x, cy: y, r: r + 12, fill: "transparent" }, g);
      knobs.push({ g, ind, x, y, role, name: role < 0 ? "MASTER" : nameOf("knob", role) });
    });
    const button = (id, x, y, w, h) => {
      const g = el("g", {}), ink = ROW[id] === "REC" ? "var(--f-rec)" : "var(--f-btn-ink)", mx = x + w / 2, my = y + h / 2;
      el("rect", { x, y, width: w, height: h, rx: 8, fill: "var(--f-btn)", stroke: "var(--f-edge)", "stroke-width": 1.5, class: "face btn" }, g);
      if (ROW[id] === "PLAY") { label(g, mx, my - 2, "PLAY", 10.8, ink); label(g, mx, my + 11, "STOP", 9.9, ink); } else label(g, mx, my + 4.5, ROW[id], 12.6, ink);
      parts.btn[id] = { g, name: nameOf("btn", id) };
    };
    const [gx, gy, gw, gh, dx, dy] = L.grid;
    for (let i = 0; i < 12; i++) button(i, gx + (i % 6) * dx, gy + (i > 5 ? dy : 0), gw, gh);
    button(12, ...L.oct[0]); button(13, ...L.oct[1]);
    const [x0, y0, w, h] = L.keybed, pitch = (w - 24) / 16, kw = pitch * 0.78, kh = h * 0.425, sw = Math.max(3, kw * 0.14);
    el("rect", { x: x0, y: y0, width: w, height: h, rx: 18, fill: "var(--f-tray)" });
    const key = (cx, cy, k) => {                                /* two rows of the same keys, each with a slit down its middle that lights */
      const g = el("g", {}), y = cy - kh / 2;
      el("rect", { x: cx - kw / 2, y, width: kw, height: kh, rx: kw / 2, fill: "var(--f-btn)", stroke: "var(--f-edge)", "stroke-width": 1.5, class: "face" }, g);
      el("rect", { x: cx - sw / 2, y: y + kw * 0.4, width: sw, height: kh - kw * 0.8, rx: sw / 2, class: "slit" }, g);
      el("rect", { x: cx - pitch / 2, y: cy - h * 0.24, width: pitch, height: h * 0.48, fill: "transparent" }, g);
      parts.key[k] = { g, name: nameOf("key", k) };
    };
    WHITE.forEach((k, i) => key(x0 + 12 + (i + 0.5) * pitch, y0 + h * 0.75, k)); AFTER.forEach((a, j) => key(x0 + 12 + (a + 1) * pitch, y0 + h * 0.25, BLACK[j]));
    /* HTML targets over the drawing: touch-action and pointer capture work on them everywhere */
    const hit = (p, cls, role) => {
      const b = p.g.getBBox(), d = p.hit = make("div", "hit " + cls);
      Object.assign(d.style, { left: pc(b.x, L.w), top: pc(b.y, L.h), width: pc(b.width, L.w), height: pc(b.height, L.h) });
      d.setAttribute("role", role); d.setAttribute("aria-label", p.name); d.title = p.name; d.tabIndex = 0;
      d.addEventListener("touchstart", (e) => e.preventDefault(), { passive: false }); d.addEventListener("contextmenu", (e) => e.preventDefault());
      d.addEventListener("pointerenter", (e) => { if (e.pointerType === "mouse") tell(p.name); });
      root.insertBefore(d, start);
    };
    for (const k of knobs) { hit(k, "knob", k.role < 0 ? "slider" : "spinbutton"); bindKnob(k); spin(k); if (k.role < 0) level(k); }
    parts.btn.forEach((p, i) => { hit(p, "", "button"); bindPress(p, "btn", i); }); parts.key.forEach((p, i) => { hit(p, "", "button"); bindPress(p, "key", i); });
    seen = "";
  }

  /* ---- the shells ---- */
  function wear(sh, keep) {
    const lit = sh.lit || "#f6f6f6", v = { body: sh.body, tray: sh.tray, btn: sh.btn, edge: sh.edge, "btn-ink": sh.btnInk, "lit-ink": sh.litInk || sh.btnInk, slit: sh.slit, label: sh.label, lit, rec: sh.rec || "#c62a22",
      "btn-dim": sh.fixed?.[0] || mix(sh.btn, lit, 0.2), "slit-dim": sh.fixed?.[1] || mix(sh.slit, "#ffffff", 0.08) };
    for (const k in v) root.style.setProperty("--f-" + k, v[k]);
    for (const b of box.querySelectorAll("button")) b.setAttribute("aria-pressed", String(b.dataset.id === sh.id));
    if (keep) try { localStorage.setItem(STORE, sh.id); } catch (_) {}
  }
  box.setAttribute("role", "group"); box.setAttribute("aria-label", "The FM-1's shell"); box.append(Object.assign(make("span"), { textContent: "SHELL" }));
  for (const sh of SHELLS) { const b = make("button"), i = make("i"); b.type = "button"; b.dataset.id = sh.id; b.title = sh.name; i.style.borderColor = sh.body; i.style.background = sh.btn; b.append(i, Object.assign(make("span"), { textContent: sh.name })); b.addEventListener("click", () => wear(sh, true)); box.append(b); }
  let seen = "", saved = null; try { saved = localStorage.getItem(STORE); } catch (_) {}
  const upright = matchMedia("(orientation: portrait) and (max-width: 700px)"), fit = () => build(upright.matches ? "tall" : "wide");
  fit(); upright.addEventListener("change", fit); wear(SHELLS.find((s) => s.id === saved) || SHELLS[0]); say.textContent = o.hint || "";
  go.addEventListener("click", () => { on = true; start.hidden = true; o.start(); o.master(master); canvas.focus?.({ preventScroll: true }); });
  return {
    canvas, turn, isOn: () => on,
    press: (kind, id, down, who = "k" + kind + id) => (down ? hold(who, kind, id) : free(who)),
    fail: (s) => { start.hidden = false; go.hidden = true; words.hidden = false; words.textContent = s; },
    lights: (b, k) => {
      let now = ""; for (let i = 0; i < 14; i++) now += b(i); for (let i = 0; i < 27; i++) now += k(i);
      if (now === seen) return; seen = now;
      [...parts.btn, ...parts.key].forEach((p, i) => { p.g.classList.toggle("dim", now[i] === "1"); p.g.classList.toggle("lit", now[i] === "2"); });
    },
  };
}
