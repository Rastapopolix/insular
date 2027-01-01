/* SPDX-License-Identifier: GPL-3.0-only
 * The web editor: the map lives in the engine (engine.js); every change goes through edit(), which keeps it for UNDO. */
import { drawMap, glyph, NAME } from "../js/site.js";
import { engine, F, G, HEAD, CELL, SIZE } from "../js/engine.js";
import { connect, getMap, sendMap } from "../js/device.js";
const $ = (id) => document.getElementById(id), say = (t) => { $("say").textContent = t; };
const clamp = (v, a, b) => Math.min(b, Math.max(a, v | 0));
const ROOTS = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"];
const SCALES = [["Major", [0, 2, 4, 5, 7, 9, 11]], ["Minor", [0, 2, 3, 5, 7, 8, 10]], ["Dorian", [0, 2, 3, 5, 7, 9, 10]], ["Lydian", [0, 2, 4, 6, 7, 9, 11]],
  ["Pentatonic", [0, 2, 4, 7, 9]], ["Minor pentatonic", [0, 3, 5, 7, 10]], ["Hirajoshi", [0, 2, 3, 7, 8]], ["Whole tone", [0, 2, 4, 6, 8, 10]],
  ["Chromatic", [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11]], ["Mixolydian", [0, 2, 4, 5, 7, 9, 10]], ["Phrygian", [0, 1, 3, 5, 7, 8, 10]], ["Harmonic minor", [0, 2, 3, 5, 7, 8, 11]], ["Locrian", [0, 1, 3, 5, 6, 8, 10]], ["Melodic minor", [0, 2, 3, 5, 7, 9, 11]],
  ["Blues", [0, 3, 5, 6, 7, 10]], ["Half-whole diminished", [0, 1, 3, 4, 6, 7, 9, 10]], ["Whole-half diminished", [0, 2, 3, 5, 6, 8, 9, 11]], ["Miyako-bushi", [0, 1, 5, 7, 8]], ["Yo", [0, 2, 5, 7, 9]], ["Iwato", [0, 1, 5, 6, 10]], ["Kumoi", [0, 2, 3, 7, 9]], ["Ryukyu", [0, 4, 5, 7, 11]], ["Min'yo", [0, 3, 5, 7, 10]], ["User (set on the FM-1)", [0, 2, 4, 5, 7, 9, 11]]];   /* as engine.c SCALE */
const OUTS = ["FM-1", "MIDI", "crow", "JF", "W/"], CROW = ["1/2 trigger", "3/4 trigger", "1/2 envelope", "3/4 envelope", "Trigger 1", "Trigger 2", "Trigger 3", "Trigger 4"], WALK = ["Forward", "Back", "Pendulum", "Random", "All at once", "Drunk"], SND = ["FM", "Pad", "Bass", "Pluck", "Flute", "Bell", "Drum"], HELD = [1, 2, 4],
  MODE = ["", "Every rate", "Euclid", "Turing", "Random ports", "Spin"], AMOUNT = [null, null, ["Hits", 1, 64, 0], ["Change %", 0, 100, 1], ["Odds %", 5, 100, 0], ["Way (1 on, 2 back)", 1, 2, 0]]   /* a fountain's: net is its mode, vel the amount, a TURING's one more than it says */;

/* a map as text: the header's ten bytes (twelve when it has a reverb, thirteen when it swings, fifteen when it has a tide), then a place and its cell for each cell; base64url. Links, files and the library use it */
const pack = (b) => { const o = b[G.tide] || b[G.deep] ? [...b.slice(0, 13), b[G.tide], b[G.deep]] : [...b.slice(0, b[G.swing] ? 13 : b[G.verb] || b[G.tail] ? 12 : 10)]; for (let i = 0; i < 128; i++) { const at = HEAD + i * CELL; if (b[at]) { const c = b.slice(at, at + CELL); c[15] = c[16] = 0; o.push(i, ...c); } }   /* (not where a court had got to) */ return btoa(String.fromCharCode(...o)).replace(/\+/g, "-").replace(/\//g, "_").replace(/=+$/, ""); };
const unpack = (s) => {
  const d = Uint8Array.from(atob(s.trim().replace(/-/g, "+").replace(/_/g, "/")), (c) => c.charCodeAt(0)), b = new Uint8Array(SIZE), h = [15, 13, 12].find((n) => !((d.length - n) % (CELL + 1))) || 10;
  if (d.length < h || (d.length - h) % (CELL + 1) || d[0] !== 2) throw new Error("not an Insular map");
  b.set(d.slice(0, Math.min(h, 13))); if (h === 15) { b[G.tide] = d[13]; b[G.deep] = d[14]; } for (let p = h; p < d.length; p += CELL + 1) if (d[p] < 128) b.set(d.slice(p + 1, p + 1 + CELL), HEAD + d[p] * CELL);
  return b;
};

let e;
try { e = await engine("../insular.wasm"); } catch (x) { say(`The engine did not load: ${x.message}`); throw x; }
let cur = 2 * 16 + 6, brush = 3, step = 0, clip = null, drag = null;
const past = [], next = []; let lastKey = "", lastT = 0;
const KEY = "insular-editor", LIB = "insular-library";
const store = (k, v) => { try { localStorage.setItem(k, v); return true; } catch (x) { return false; } };
const recall = (k) => { try { return localStorage.getItem(k); } catch (x) { return null; } };

/* key: a run of the same change (a slider's drag) is one UNDO */
function edit(fn, key = "") {
  const now = Date.now();
  if (!key || key !== lastKey || now - lastT > 900) { past.push(e.bytes()); if (past.length > 200) past.shift(); }
  lastKey = key; lastT = now; next.length = 0;
  fn(); changed();
}
function changed() { store(KEY, pack(e.bytes())); show(); live(); }
function swap(from, to, word) { const b = from.pop(); if (!b) { say(`Nothing to ${word}.`); return; } to.push(e.bytes()); e.load(b); lastKey = ""; changed(); }
const undo = () => swap(past, next, "undo"), redo = () => swap(next, past, "redo");
function take(b, word) { past.push(e.bytes()); next.length = 0; lastKey = ""; if (!e.load(b)) { past.pop(); say("That is not an Insular map."); return false; } changed(); if (word) say(word); return true; }

/* ---- the panel beside the map ---- */
const noteName = (d) => { const [, s] = SCALES[e.g(G.scale) % SCALES.length], m = Math.min(108, 36 + e.g(G.root) + 12 * Math.floor(d / s.length) + s[d % s.length]); return ROOTS[m % 12] + (Math.floor(m / 12) - 1); };
const opts = (a, v) => a.map((t, i) => `<option value="${i}"${i === v ? " selected" : ""}>${t}</option>`).join("");
const num = (id, label, v, lo, hi, st = 1) => `<label class="fld">${label}<input type="number" id="f-${id}" data-f="${id}" value="${v}" min="${lo}" max="${hi}" step="${st}"></label>`;
const sel = (id, label, a, v) => `<label class="fld">${label}<select id="f-${id}" data-f="${id}">${opts(a, v)}</select></label>`;
const LIM = { rate: [1, 64], late: [0, 63], vel: [5, 125], size: [1, 8], walk: [0, 5], range: [0, 35], vary: [0, 100], net: [1, 8], out: [0, 4], och: [0, 16], len: [1, 64], note: [0, 35] };
let drawn = "";
function show() {
  const t = e.c(cur, F.type), g = (k) => e.c(cur, F[k]);
  $("what").textContent = `${t ? NAME[t] : "Open ground"} ${cur % 16 + 1}:${(cur >> 4) + 1}`;
  $("none").classList.toggle("hide", !!t); $("has").classList.toggle("hide", !t);
  $("play").textContent = e.playing() ? "STOP" : "PLAY";
  for (const [id, k] of [["bpm", G.bpm], ["root", G.root], ["scale", G.scale], ["echo", G.echo], ["verb", G.verb]]) if (document.activeElement !== $(id)) $(id).value = e.g(k);
  if (document.activeElement !== $("swing")) $("swing").value = 50 + e.g(G.swing);
  if (document.activeElement !== $("tail")) $("tail").value = e.g(G.tail) ? e.g(G.tail) - 1 : 50;
  if (document.activeElement !== $("tide")) $("tide").value = e.g(G.tide);
  if (document.activeElement !== $("deep")) $("deep").value = e.g(G.deep) || 2;
  document.querySelectorAll("#pal button").forEach((b, i) => b.setAttribute("aria-pressed", i + 1 === (t || brush)));
  if (!t) { drawn = ""; return; }
  document.querySelectorAll("#ports button").forEach((b) => b.setAttribute("aria-pressed", !!(g("ports") & b.dataset.p)));
  $("pic").innerHTML = glyph(t, g("ports")); $("hear").classList.toggle("hide", t !== 3 && t !== 4);
  const f = document.activeElement?.dataset?.f, sig = [cur, t, g("out"), g("och"), g("size"), t === 1 ? g("net") : 0].join();
  if (sig !== drawn || !f) {                               /* (a field being typed in is left alone) */
    drawn = sig; let h = "";
    if (t === 1) h = `<div class="row">${num("rate", "Rate", g("rate"), 1, 64)}${num("late", "Late", g("late"), 0, 63)}</div><div class="row">${sel("mode", "Mode", MODE, g("net"))}${AMOUNT[g("net")] ? num("amount", AMOUNT[g("net")][0], g("vel") - AMOUNT[g("net")][3], AMOUNT[g("net")][1], Math.min(AMOUNT[g("net")][2], g("net") === 2 ? g("rate") : 100)) : ""}</div>`;
    if (t === 6) h = `<div class="row">${num("rate", "Fill", g("rate"), 2, 16)}${num("pour", "Pour", g("late") + 1, 1, 8)}</div>`;
    if (t === 2) h = `<div class="row">${sel("walk", "Mode", ["All open ports", "One, by turns", "One, by chance"], g("walk"))}</div><p>Hit on a shut side, every port swaps.</p>`;
    if (t === 5) h = `<div class="row">${num("net", "Net", g("net"), 1, 8)}</div>`;
    if (t === 3 || t === 4) {
      const o = g("out"), voices = !o ? SND : o === 1 ? Array.from({ length: 17 }, (_, i) => (i ? `Channel ${i}` : "")) : o === 2 ? CROW : ["Any voice", ...Array.from({ length: o === 3 ? 6 : 4 }, (_, i) => `Voice ${i + 1}`)];
      h = `<div class="notes" id="notes" style="${t === 3 ? "grid-template-columns:1fr" : ""}">${Array.from({ length: t === 3 ? 1 : 8 }, (_, i) => `<div data-n="${i}" class="${t === 4 && i >= g("size") ? "off" : ""} ${i === step || t === 3 ? "on" : ""}" role="slider" tabindex="0" aria-label="Note ${i + 1}" aria-valuemin="0" aria-valuemax="35"><i></i><span></span></div>`).join("")}</div>`;
      if (t === 3) h += `<div class="row">${num("range", "Range", g("late"), 0, 35)}${num("vary", "Vary %", g("walk"), 0, 100, 5)}</div><div class="row">${sel("cargo", "Cargo", ["Off: its own note", "On: what a court loaded"], +(g("net") > 8))}</div>`;
      if (t === 4) h += `<div class="row">${num("size", "Size", g("size"), 1, 8)}${sel("walk", "Walk", WALK, g("walk"))}</div>`;
      h += `<div class="row">${sel("out", "Plays on", OUTS, o)}${sel("och", !o ? "Sound" : o === 1 ? "Channel" : o === 2 ? "Outputs" : "Voice", voices, g("och"))}</div><div class="row">${num("vel", "Velocity", g("vel"), 5, 125, 5)}${o || HELD.includes(g("och")) ? num("len", "Length", g("len"), 1, 64) : ""}</div>`;
    }
    $("fields").innerHTML = h;
    if (t === 1) $("f-mode").options[0].remove();
    if (g("out") === 1 && (t === 3 || t === 4)) $("f-och").options[0].remove();
  }
  document.querySelectorAll("#notes div").forEach((d) => { const v = e.c(cur, F.note + +d.dataset.n); d.firstChild.style.height = `${(v + 1) / 36 * 100}%`; d.lastChild.textContent = noteName(v); d.setAttribute("aria-valuenow", v); d.setAttribute("aria-valuetext", noteName(v)); });
}
$("fields").addEventListener("input", (ev) => {
  const k = ev.target.dataset.f; if (!k || ev.target.value === "") return;
  if (k === "mode") return edit(() => e.x.mode(cur, +ev.target.value - 1), `mode${cur}`);
  if (k === "amount") { const [, lo, hi, up] = AMOUNT[e.c(cur, F.net)]; return edit(() => e.setC(cur, F.vel, clamp(ev.target.value, lo, hi === 64 ? e.c(cur, F.rate) : hi) + up), `amount${cur}`); }
  if (k === "cargo") return edit(() => { const n = e.c(cur, F.net), dev = n > 8 ? n - 8 : n; e.setC(cur, F.net, dev + 8 * +ev.target.value); }, `cargo${cur}`);
  if (k === "pour") return edit(() => e.setC(cur, F.late, clamp(ev.target.value, 1, Math.min(8, e.c(cur, F.rate))) - 1), `pour${cur}`);
  if (k === "rate" && e.c(cur, F.type) === 6) return edit(() => { const n = clamp(ev.target.value, 2, 16); e.setC(cur, F.rate, n); e.setC(cur, F.late, Math.min(e.c(cur, F.late), n - 1)); }, `rate${cur}`);
  const v = clamp(ev.target.value, ...(k === "walk" && e.c(cur, F.type) === 2 ? [0, 2] : LIM[k]));
  edit(() => { e.setC(cur, k === "range" ? F.late : k === "vary" ? F.walk : F[k], v); if (k === "out") e.setC(cur, F.och, v === 1 ? 1 : 0); if (k === "och" && v === 1 && !e.c(cur, F.out)) e.setC(cur, F.len, Math.max(8, e.c(cur, F.len))); if (k === "rate" || k === "late") e.setC(cur, F.late, Math.min(e.c(cur, F.late), e.c(cur, F.rate) - 1)); if (k === "rate" && e.c(cur, F.net) === 2) e.setC(cur, F.vel, Math.min(e.c(cur, F.vel), v)); }, `${k}${cur}`);
});
$("fields").addEventListener("change", () => { document.activeElement?.blur?.(); drawn = ""; show(); });
const setNote = (n, v) => { v = clamp(v, 0, 35); if (v === e.c(cur, F.note + n)) return; step = n; edit(() => e.setC(cur, F.note + n, v), `n${cur}.${n}`); if (!e.playing()) e.hear(cur, e.c(cur, F.type) === 4 ? n : 0); };
$("fields").addEventListener("pointerdown", (ev) => {
  const d = ev.target.closest("[data-n]"); if (!d) return; ev.preventDefault();
  const n = +d.dataset.n, r = d.getBoundingClientRect(), go = (x) => setNote(n, Math.floor((1 - (x.clientY - r.top) / r.height) * 36));
  const up = () => { removeEventListener("pointermove", go); removeEventListener("pointerup", up); removeEventListener("pointercancel", up); };
  addEventListener("pointermove", go); addEventListener("pointerup", up); addEventListener("pointercancel", up);
  if (e.c(cur, F.type) === 4 && n >= e.c(cur, F.size)) edit(() => e.setC(cur, F.size, n + 1)); step = n; go(ev);
});
$("fields").addEventListener("keydown", (ev) => { const d = ev.target.closest("[data-n]"), k = { ArrowUp: 1, ArrowDown: -1 }[ev.key]; if (d && k) { ev.preventDefault(); ev.stopPropagation(); const n = +d.dataset.n; setNote(n, e.c(cur, F.note + n) + k); document.querySelector(`#notes [data-n="${n}"]`)?.focus(); } });

/* ---- the map ---- */
const cv = $("map"), cx = cv.getContext("2d");
const at = (ev) => { const r = cv.getBoundingClientRect(), k = 120 / (r.width - 4); return clamp(((ev.clientX - r.left - 2) * k - 4) / 7, 0, 15) + 16 * clamp(((ev.clientY - r.top - 2) * k - 4) / 7, 0, 7); };
const goTo = (i) => { cur = i; step = 0; show(); };
const place = (i, t) => { e.wake(); edit(() => e.x.place(i, t)); goTo(i); say(`${NAME[t]} placed. Drag it to move it; its ports are beside the map.`); };
const remove = (i) => { if (!e.c(i, F.type)) return; edit(() => { e.setC(i, F.type, 0); e.setC(i, F.ports, 0); }); };
cv.addEventListener("pointerdown", (ev) => {
  if (ev.button) return; const i = at(ev); cv.setPointerCapture(ev.pointerId); cv.focus({ preventScroll: true });
  if (e.c(i, F.type)) { goTo(i); drag = { from: i, at: i, type: e.c(i, F.type), ports: e.c(i, F.ports) }; } else place(i, brush);
});
cv.addEventListener("pointermove", (ev) => { if (drag) drag.at = at(ev); });
const drop = (ok) => {
  if (!drag) return; const { from, at: to } = drag; drag = null; if (!ok || to === from) return;
  if (e.c(to, F.type)) { say("There is a cell there already."); return; }
  edit(() => { const b = e.cell(from); e.setCell(to, b); e.setC(from, F.type, 0); e.setC(from, F.ports, 0); cur = to; });
};
cv.addEventListener("pointerup", () => drop(true)); cv.addEventListener("pointercancel", () => drop(false));
$("ports").addEventListener("click", (ev) => { const p = +ev.target.dataset?.p; if (p) edit(() => e.setC(cur, F.ports, e.c(cur, F.ports) ^ p)); });
const pick = (t) => { brush = t; if (e.c(cur, F.type) && e.c(cur, F.type) !== t) edit(() => e.x.kind(cur, t), `t${cur}`); else show(); };
$("pal").innerHTML = [1, 2, 3, 4, 5, 6].map((t) => `<button type="button" id="p${t}" data-t="${t}" aria-label="${NAME[t]}">${glyph(t, 0)}<span>${NAME[t]}</span></button>`).join("");
$("pal").addEventListener("click", (ev) => { const b = ev.target.closest("[data-t]"); if (!b) return; const t = +b.dataset.t; if (e.c(cur, F.type)) { brush = t; const free = document.activeElement; cur = nearOpen(cur); say(`${NAME[t]} picked. Click an open square to place it.`); show(); free?.blur?.(); } else pick(t); });
function nearOpen(i) { for (let d = 1; d < 128; d++) for (const k of [i + d, i - d]) if (k >= 0 && k < 128 && !e.c(k, F.type)) return k; return i; }

/* ---- the top row ---- */
$("root").innerHTML = opts(ROOTS, 0); $("scale").innerHTML = opts(SCALES.map((s) => s[0]), 0);
for (const [id, k, lo, hi] of [["bpm", G.bpm, 40, 220], ["root", G.root, 0, 11], ["scale", G.scale, 0, SCALES.length - 1], ["echo", G.echo, 0, 90], ["verb", G.verb, 0, 100]])
  $(id).addEventListener("change", () => { edit(() => e.setG(k, clamp($(id).value, lo, hi)), id); $(id).value = e.g(k); });
$("tail").addEventListener("change", () => { edit(() => e.setG(G.tail, clamp($("tail").value, 0, 100) + 1), "tail"); $("tail").value = e.g(G.tail) - 1; });
$("swing").addEventListener("change", () => { edit(() => e.setG(G.swing, clamp($("swing").value, 50, 75) - 50), "swing"); $("swing").value = 50 + e.g(G.swing); });
$("tide").addEventListener("change", () => edit(() => e.setG(G.tide, clamp($("tide").value, 0, 2)), "tide"));
$("deep").addEventListener("change", () => { edit(() => e.setG(G.deep, clamp($("deep").value, 1, 3)), "deep"); $("deep").value = e.g(G.deep); });
const play = () => { e.play(); setTimeout(show, 80); };
$("play").onclick = play; $("step").onclick = () => { e.wake(); e.x.btn(9, 1); }; $("undo").onclick = undo; $("redo").onclick = redo;
$("hear").onclick = () => e.hear(cur, e.c(cur, F.type) === 4 ? step : 0); $("del").onclick = () => remove(cur);

/* ---- keys ---- */
addEventListener("keydown", (ev) => {
  const tag = ev.target.tagName, k = ev.key.length === 1 ? ev.key.toLowerCase() : ev.key, mod = ev.ctrlKey || ev.metaKey;
  if (tag === "INPUT" || tag === "SELECT") return;
  if (mod) {
    if (k === "z") ev.shiftKey ? redo() : undo(); else if (k === "y") redo(); else if (k === "s") $("file").click();
    else if (getSelection().toString()) return;
    else if (k === "c") { if (!e.c(cur, F.type)) return; clip = e.cell(cur); say(`${NAME[clip[0]]} copied.`); }
    else if (k === "v") { if (!clip) return; if (e.c(cur, F.type)) { say("Move to an open square to paste."); } else edit(() => e.setCell(cur, clip)); }
    else return; ev.preventDefault(); return;
  }
  const dir = { ArrowUp: [-16, 1], ArrowRight: [1, 2], ArrowDown: [16, 4], ArrowLeft: [-1, 8] }[k];
  if (dir && (ev.target === cv || tag === "BODY")) { ev.preventDefault(); if (ev.shiftKey) { if (e.c(cur, F.type)) edit(() => e.setC(cur, F.ports, e.c(cur, F.ports) ^ dir[1])); return; } const x = cur % 16 + (dir[0] % 16), y = (cur >> 4) + Math.trunc(dir[0] / 16); if (x >= 0 && x < 16 && y >= 0 && y < 8) goTo(y * 16 + x); return; }
  if (k === " " && tag !== "BUTTON" && tag !== "SUMMARY") { ev.preventDefault(); play(); }
  else if (k === "Enter" && (ev.target === cv || tag === "BODY")) { ev.preventDefault(); if (!e.c(cur, F.type)) place(cur, brush); }
  else if (k === "Delete" || k === "Backspace") { ev.preventDefault(); remove(cur); }
  else if (k >= "1" && k <= "6") pick(+k);
});

/* ---- your maps ---- */
const lib = () => { try { const o = JSON.parse(recall(LIB) || "[]"); return Array.isArray(o) ? o : []; } catch (x) { return []; } };
const keepLib = (a) => { if (!store(LIB, JSON.stringify(a))) say("This browser won't keep it. Save a file instead."); shelf(); };
const STARTERS = ["Street", "Crossing", "Under", "Empty"];
function shelf() {
  const ul = $("lib"); ul.textContent = "";
  const row = (name, open, bin) => { const li = document.createElement("li"), b = document.createElement("button"); b.type = "button"; b.textContent = name; b.onclick = open; li.append(b); if (bin) { const d = document.createElement("button"); d.type = "button"; d.textContent = "X"; d.setAttribute("aria-label", `Forget ${name}`); d.onclick = bin; li.append(d); } ul.append(li); };
  STARTERS.forEach((n, i) => row(n, () => { past.push(e.bytes()); next.length = 0; e.x.starter(i); cur = i === 3 ? 49 : cur; changed(); say(`${n} opened. Undo brings yours back.`); }));
  lib().forEach((m, i) => row(m.name, () => { try { take(unpack(m.map), `${m.name} opened. Undo brings yours back.`); $("name").value = m.name; } catch (x) { say(x.message); } }, () => { const a = lib(); a.splice(i, 1); keepLib(a); say(`${m.name} forgotten.`); }));
}
const title = () => $("name").value.trim() || "My city";
$("keep").onclick = () => { const a = lib(), n = title(), m = { name: n, map: pack(e.bytes()) }, i = a.findIndex((x) => x.name === n); if (i >= 0) a[i] = m; else a.push(m); keepLib(a); say(`${n} kept.`); };
$("file").onclick = () => { const a = document.createElement("a"); a.href = URL.createObjectURL(new Blob([pack(e.bytes()) + "\n"], { type: "text/plain" })); a.download = `${title().replace(/[^\p{L}\p{N} _-]/gu, "")}.insular`; a.click(); setTimeout(() => URL.revokeObjectURL(a.href), 4000); };
$("open").onclick = () => $("pick").click();
$("pick").onchange = async () => { const f = $("pick").files[0]; $("pick").value = ""; if (!f) return; try { if (take(unpack(await f.text()), `${f.name} opened.`)) $("name").value = f.name.replace(/\.insular$/, ""); } catch (x) { say(`${f.name}: not an Insular map.`); } };
$("link").onclick = async () => { const u = `${location.origin}${location.pathname}#m=${pack(e.bytes())}`; try { await navigator.clipboard.writeText(u); say("Link copied. The whole city is in it."); } catch (x) { location.hash = `m=${pack(e.bytes())}`; say("The link is in the address bar."); } };

/* ---- the FM-1 ---- */
let port = null, busy = false, on = false, due = 0;
const tell = (t) => { $("dev").textContent = t; };
async function withDev(fn) {
  if (busy) return; busy = true;
  try { if (!port) { tell("Looking for the FM-1..."); port = await connect(); } await fn(port); }
  catch (x) { tell(x.message); try { port?.close(); } catch (_) {} port = null; setLive(false); }
  busy = false;
}
const setLive = (v) => { on = v; $("live").setAttribute("aria-pressed", v); };
$("get").onclick = () => withDev(async (p) => { const b = await getMap(p, SIZE); if (take(b)) tell("Got the map from the FM-1. Undo brings yours back."); });
$("send").onclick = () => withDev(async (p) => { await sendMap(p, e.bytes()); tell("Sent. On the FM-1, FX takes it back."); });
$("live").onclick = () => { if (on) { setLive(false); tell("Live is off."); return; } withDev(async (p) => { await sendMap(p, e.bytes()); setLive(true); tell("Live: the FM-1 follows each change here."); }); };
function live() { if (on) due = Date.now() + 120; }
setInterval(() => { if (on && due && Date.now() >= due && !busy) { due = 0; withDev((p) => sendMap(p, e.bytes())); } }, 60);

/* ---- begin: the link's map, else the last one here ---- */
const fromHash = () => { const m = location.hash.match(/^#m=([\w-]+)/); if (!m) return false; try { return e.load(unpack(m[1])); } catch (x) { say("That link's map is damaged."); return false; } };
if (!fromHash()) { const s = recall(KEY); if (s) try { e.load(unpack(s)); } catch (x) {} }
addEventListener("hashchange", () => { past.push(e.bytes()); if (fromHash()) changed(); });
shelf(); show();
const said = []; let was = false;
(function frame() {
  const s = e.frame(cur, drag && drag.at !== drag.from ? drag : null);
  drawMap(cx, s); const t = e.sent(); if (t.length) { said.push(...t); said.splice(0, said.length - 9); $("log").textContent = said.join("\n"); }
  if (was !== e.playing()) { was = e.playing(); $("play").textContent = was ? "STOP" : "PLAY"; }
  requestAnimationFrame(frame);
})();
window.insular = { e, pack, unpack };
