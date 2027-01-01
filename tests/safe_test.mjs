/* node tests/safe_test.mjs: SAFE INSTALL (docs/install/safe.js), with the page's own updater (fm1ota.js), against a pretend FM-1: it runs any of the six, its
 * loader, a build too old to answer or something else, keeps one sector for all of them, and its cable can be pulled at any message. The clock runs 60 times faster. */
import assert from "node:assert";
const FAST = 60, t0 = Date.now(), now_ = Date.now, set_ = setTimeout;
Date.now = () => t0 + (now_() - t0) * FAST; globalThis.setTimeout = (f, ms, ...a) => set_(f, (ms || 0) / FAST, ...a);
const { FAMILY, client, keeper, shelf, fileName, LOADER } = await import("../docs/install/safe.js"), { Updater, TESSERA_LOADER, STOCK_LOADER, pack7, unpack7 } = await import("../docs/install/fm1ota.js");
const IDS = Object.keys(FAMILY), REEL = "FM-1_733", INS = "FM-1_467";

/* ---- what a firmware keeps: 3840 bytes, its mark first, a sum last ---- */
const C0 = { ask: 1, part: 2, end: 3, head: 16, data: 17, took: 18, done: 19 };
const image = (id, seed) => { const b = new Uint8Array(3840); let s = seed * 7919 + 1; b[0] = FAMILY[id].mark.charCodeAt(0); b[1] = FAMILY[id].mark.charCodeAt(1); for (let i = 2; i < 3839; i++) b[i] = (s = (s * 48271) % 2147483647) & 255; b[3839] = b.slice(0, 3839).reduce((a, v) => a + v & 255, 0); return b; };
const sound = (id, b) => b[0] === FAMILY[id].mark.charCodeAt(0) && b[1] === FAMILY[id].mark.charCodeAt(1) && b[3839] === b.slice(0, 3839).reduce((a, v) => a + v & 255, 0);
const blank = (b) => b.every((v) => v === 255);
const eq = (a, b) => a.length === b.length && a.every((v, i) => v === b[i]);

class FM1 {
  constructor(fw, o = {}) { Object.assign(this, { fw, sector: new Uint8Array(3840).fill(255), low: new Uint8Array(3840), old: false, playing: false, loader: null, pull: null, sent: 0, writes: 0, log: [] }, o); this.plug(); }
  plug() {
    const d = this, io = { name: "FM-1 MIDI", state: "connected", async open() { if (d.busy) throw new Error("busy"); }, async close() {} };
    this.input = { ...io, onmidimessage: null }; this.output = { ...io, send(m) { if (d.output !== this || this.state !== "connected") throw new Error("gone"); d.got = d.got || []; queueMicrotask(() => d.in(Array.from(m))); } };
  }
  off() { this.input.state = this.output.state = "disconnected"; this.away = true; this.req = null; this.rx = []; }
  on() { this.away = false; this.plug(); }
  access() { const d = this; return { get inputs() { return new Map(d.away ? [] : [["i", d.input]]); }, get outputs() { return new Map(d.away ? [] : [["o", d.output]]); } }; }
  reboot() { this.input.state = this.output.state = "disconnected"; this.away = true; const k = this; setTimeout(() => { if (!k.stay) k.on(); }, 1500); }
  say(m, where) { this.log.push(m); if (this.pull && this.pull(m, where, this)) { this.pull = null; this.off(); return; } const i = this.input; queueMicrotask(() => i.onmidimessage?.({ data: Uint8Array.from(m) })); }
  ask(addr, len) { const u = [0, 0x59, 0x30, 8, 0, 0, 1, addr & 255, addr >>> 8 & 255, addr >>> 16 & 255, addr >>> 24 & 255, len & 255, len >> 8 & 255, 0]; let s = 0; for (let i = 6; i < 14; i++) s += u[i]; this.say([0xF0, ...pack7([...u, ~s & 255]), 0xF7], this.loader ? "write" : "verify"); }
  in(m) {
    if (this.away) return;
    const id = this.loader || this.fw;
    if (m[1] === 0 && m[2] === 0x32 && m[3] === 0x45) { const t = [...id].map((c) => c.charCodeAt(0)); return this.say([0xF0, ...pack7([0, 0x59, 0x11, 0, 0, 0, ...t, ...Array(27 - t.length).fill(0), 0]), 0xF7], "hello"); }
    if (m[1] === 0x22 && m[2] === 0x24) { this.req = 0; return this.ask(0, 64); }
    if (m[1] !== 0x7D) {
      if (this.req === null || this.req === undefined) return; const a = unpack7(m.slice(1, -1)), data = a.slice(14, -1);
      if (this.loader) (this.flash = this.flash || [])[this.req] = data;
      if (++this.req < 6) return this.ask(this.req * 64, 64);
      if (this.req === 6) return this.ask(this.loader ? 0xF0000000 : 0xE0000000, 8);
      this.req = null;
      if (!this.loader) this.loader = LOADER; else { this.fw = String.fromCharCode(...this.flash.flat()).replace(/\0.*/s, ""); this.loader = null; this.old = !!this.nextOld; }
      return this.reboot();
    }
    this.sysex(m);
  }
  sysex(m) {
    const f = FAMILY[this.reel382 ? REEL : this.fw]; if (this.loader || this.old || !f || m[2] !== f.mark.charCodeAt(0) || m[3] !== f.mark.charCodeAt(1)) return;
    const C = f.cmd || C0, H = m.slice(0, 4), id = this.reel382 ? REEL : this.fw, reel = id === REEL, n = reel ? 138 : 69, say = (c, d, w) => this.say([...H, c, ...d, 0xF7], w);
    const whole = () => { const b = new Uint8Array(n * 56); if (reel) { if (sound(id, this.low)) b.set(this.low); if (sound(id, this.sector)) b.set(this.sector, 3840); } else b.set(this.sector); return b; };
    if (m[4] === C.ask) {
      this.rx = []; if (!(sound(id, this.sector) || (reel && sound(id, this.low)))) return say(C.head, id === INS ? [0, 0, blank(this.sector) ? 0 : 1] : [0, 0], "head");
      const b = whole(); say(C.head, id === INS ? [n >> 7, n & 127, 0] : [n >> 7, n & 127], "head"); for (let i = 0; i < n && !this.away; i++) say(C.data, [i >> 7, i & 127, ...pack7(b.slice(i * 56, i * 56 + 56))], "read"); return;
    }
    if (m[4] === C.part) { (this.rx = this.rx || [])[m[5] << 7 | m[6]] = unpack7(m.slice(7, -1)).slice(0, 56); return say(C.took, [m[5], m[6]], "restore"); }
    if (m[4] === C.end) {
      const b = this.rx?.flat() || [], over = m.length === 7; let r = 0;
      if (b.length !== n * 56 || b.some((v) => v === undefined) || !(reel ? sound(id, b.slice(3840, 7680)) || b.slice(0, 3840).some(Boolean) : sound(id, b.slice(0, 3840)))) r = 1;
      else if (this.blunt) r = 0; else if (this.playing) r = 5; else if (!over && ((!blank(this.sector) && !sound(id, this.sector) && (!reel || b.slice(3840, 7680).some(Boolean))) || (reel && b.slice(0, 3840).some(Boolean) && this.low.some(Boolean) && !sound(id, this.low)))) r = 4;
      if (!r) { this.writes++; if (reel) { if (b.slice(0, 3840).some(Boolean)) this.low = Uint8Array.from(b.slice(0, 3840)); if (sound(id, b.slice(3840, 7680))) this.sector = Uint8Array.from(b.slice(3840, 7680)); } else this.sector = Uint8Array.from(b.slice(0, 3840)); }
      say(C.done, [r], "done");
    }
  }
  save(seed) { this.sector = image(this.fw, seed); return this.sector; }      /* SAVE pressed on it */
}

/* ---- a page: the browser's storage, its words, the answers given; and its INSTALL, as every one of the six has it ---- */
const store = (o = {}) => { const m = new Map(); return () => { if (o.off) throw new Error("SecurityError"); return { getItem: (k) => m.get(k) ?? null, setItem(k, v) { if (o.room && v.length > o.room) throw new Error("QuotaExceededError"); m.set(k, v); }, removeItem: (k) => m.delete(k) }; }; };
function page(id, storage, answers = []) {
  const p = { told: [], asked: [], files: [] }, kept = shelf(storage);
  p.kept = kept; p.ui = { tell: (t) => { if (t) p.told.push(t); }, part() {}, show() {}, file: (e) => p.files.push(e), async ask(t, w) { const a = answers.shift(); p.asked.push(t); assert(a !== undefined, `${FAMILY[id].name}: asked and not expected: ${t}`); const i = w.indexOf(a); assert(i >= 0, `${a} is not among ${w}`); return i; } };
  p.k = keeper({ id, log() {}, kept, ui: p.ui }); p.last = () => p.told[p.told.length - 1] || "";
  p.install = async (d) => {
    Object.defineProperty(globalThis, "navigator", { value: { requestMIDIAccess: async () => d.access() }, configurable: true });
    let done = false; const img = new Uint8Array(1024); img.set([...id].map((c) => c.charCodeAt(0))); p.error = null; p.sent = false;
    const step = (k) => { if (k === "start" || k === "write") p.sent = true; if (k === "done") done = true; };
    try {
      const up = new Updater(d.access(), () => {}); up.findMs = 2000; const ota = await up.find((x) => /^ota-/i.test(x.model));
      if (!(await p.k.before(up, ota))) { ota?.link.close(); return "no"; }
      if (ota) { ota.link.close(); if (ota.id.text !== TESSERA_LOADER) return "refused"; if (!(await up.resume(img, step, id, TESSERA_LOADER))) p.error = "stopped"; } else await up.install(img, id, step, TESSERA_LOADER);
    } catch (e) { p.error = e.code || e.message; if (e.code === "noreturn") done = true; }
    if (done) await p.k.after(); else p.k.stopped();
    return done ? "done" : "failed";
  };
  return p;
}
let count = 0; const ok = (n) => { count++; console.log("ok  ", n); };
const nm = (i) => FAMILY[i].name;

/* ---- every pair, there and back ---- */
await Promise.all([0]);
for (const a of IDS) for (const b of IDS) {
  const s = store(), d = new FM1(a), sa = d.save(1); if (a === REEL) d.low = image(REEL, 9);
  const p = page(b, s); assert.equal(await p.install(d), "done", `${nm(a)} to ${nm(b)}: ${p.error}`); assert.equal(d.fw, b); assert(eq(d.sector, sa), "an install writes nothing there");
  assert.equal(p.kept.of(a).length, 1); assert(a === b ? p.last().includes("still on the FM-1") : p.told.some((t) => t.includes(`Your ${nm(a)} save is kept`)), p.last());
  if (a === b) continue;
  const sb = d.save(2), q = page(a, s, ["PUT IT BACK"]); if (b === REEL) d.low = image(REEL, 8);
  assert.equal(await q.install(d), "done", `${nm(b)} back to ${nm(a)}: ${q.error}`); assert.equal(q.asked.length, 1); assert(q.asked[0].startsWith(`Put back your ${nm(a)} save`) && q.asked[0].includes(nm(b))); assert(eq(d.sector, sa), `${nm(a)}'s is back`); assert(q.last().includes("is back"));
  const e = q.kept.of(b)[0], img = e && client(FAMILY[b]).messages(q.kept.bytes(e)).slice(0, -1).flatMap((m) => unpack7(m.slice(7, -1)).slice(0, 56)); assert(eq(img.slice(b === REEL ? 3840 : 0, b === REEL ? 7680 : 3840), sb), `${nm(b)}'s is kept, byte for byte`);
}
ok("all 36 pairs, there and back: each save kept, asked for, and back byte for byte");

/* ---- asked, never silent; and no is no ---- */
for (const a of IDS) { const b = IDS[(IDS.indexOf(a) + 1) % 6], s = store(), d = new FM1(a); d.save(1); await page(b, s).install(d); const sb = d.save(2), q = page(a, s, ["NOT NOW"]), w = d.writes; await q.install(d); assert(eq(d.sector, sb) && d.writes === w && q.last().includes("PUT BACK")); }
ok("NOT NOW: nothing written, and it says where the save is");

/* ---- builds too old to answer ---- */
for (const a of IDS) {
  const b = IDS[(IDS.indexOf(a) + 2) % 6], d = new FM1(a, { old: true }), sa = d.save(1); let p = page(b, store(), ["STOP"]); assert.equal(await p.install(d), "no"); assert(d.fw === a && !p.sent && /couldn't be read/.test(p.asked[0]) && p.asked[0].includes(nm(a)));
  p = page(b, store(), ["TRY AGAIN", "INSTALL ANYWAY"]); assert.equal(await p.install(d), "done"); assert(d.fw === b && !p.kept.all().length && eq(d.sector, sa));
}
ok("no answer: it says so for each of the six. STOP installs nothing, INSTALL ANYWAY does");
{ const s = store(), d = new FM1("FM-1_227"); d.save(1); await page(INS, s).install(d); d.save(2); d.nextOld = true; const q = page("FM-1_227", s); await q.install(d); assert(/this build can't take it back/.test(q.last())); ok("an old file installed: it says it can't take a save back"); }

/* ---- nothing saved; another's left over; the unknown, and those outside ---- */
{ const d = new FM1("FM-1_787"), p = page(INS, store()); await p.install(d); assert(d.fw === INS && p.told.some((t) => /nothing of its own saved/.test(t)) && !p.asked.length); ok("nothing saved yet: said, and on"); }
{ const d = new FM1(INS); d.sector = image("FM-1_227", 3); const p = page("FM-1_224", store(), ["STOP"]); assert.equal(await p.install(d), "no"); assert(/another firmware's, or damaged/.test(p.asked[0])); ok("Insular says that another's save is there: you choose"); }
for (const [id, re] of [["FM-1_337", /Ferric is on/], ["FM-1_627", /Unari is on/], ["FM-1_833", /If it is Tessera MIDI/], ["FM-1_920", /If it is Tessera MIDI/], ["FM-1_015", /doesn't know/], ["Other_1", /doesn't know/]]) { const d = new FM1(id), p = page("FM-1_746", store(), ["STOP"]); d.sector.fill(7); assert.equal(await p.install(d), "no"); assert(re.test(p.asked[0]), p.asked[0]); assert(!d.log.some((m) => m[1] === 0x7D)); }
ok("Ferric, Unari, Tessera and the unknown: a warning, no guess");
{ const d = new FM1("FM-1_382"), p = page(INS, store()); await p.install(d); assert(d.fw === INS && p.told.some((t) => /Soft Wax/.test(t))); const r = new FM1("FM-1_382", { reel382: true }); r.sector = image(REEL, 4); const q = page(INS, store()); await q.install(r); assert.equal(q.kept.of(REEL).length, 1); ok("FM-1_382: Soft Wax keeps nothing there; an early Reel is known by its answer, and read"); }

/* ---- the cable ---- */
for (const a of IDS) for (const n of [0, 1, 40]) {
  let k = 0; const d = new FM1(a, { pull: (m, w) => (w === "read" || w === "head") && k++ === n }); const sa = d.save(1), b = IDS[(IDS.indexOf(a) + 3) % 6], p = page(b, store(), ["STOP"]); assert.equal(await p.install(d), "no"); assert(/disconnected/.test(p.asked[0]) && !p.kept.all().length && eq(d.sector, sa) && d.fw === a);
  d.on(); const q = page(b, store()); assert.equal(await q.install(d), "done"); assert.equal(q.kept.of(a).length, 1);
}
ok("pulled while the save is read: nothing half kept, and whole the next time");
for (const a of IDS) for (const where of ["verify", "write"]) {
  let k = 0; const b = IDS[(IDS.indexOf(a) + 1) % 6], s = store(), d = new FM1(a); const sa = d.save(1); d.pull = (m, w) => w === where && k++ === 3; const p = page(b, s); assert.equal(await p.install(d), "failed"); assert(p.last().includes(`Your ${nm(a)} save is safe`) && p.kept.of(a).length === 1 && eq(d.sector, sa));
  d.on(); const q = page(b, s); assert.equal(await q.install(d), "done", where); assert(d.fw === b); if (where === "write") assert(q.told.some((t) => t.includes(`Its ${nm(a)} save was kept`)) && !q.asked.length);
  d.save(2); const r = page(a, s, ["PUT IT BACK"]); await r.install(d); assert(eq(d.sector, sa));
}
ok("pulled half way through the install: the save was kept first; plugged in, it goes on, and comes back");
for (const a of IDS) { let k = 0; const b = IDS[(IDS.indexOf(a) + 4) % 6], s = store(), d = new FM1(a), sa = d.save(1); await page(b, s).install(d); const sb = d.save(2); d.pull = (m, w) => w === "restore" && k++ === 20; const q = page(a, s, ["PUT IT BACK", "PUT IT BACK", "REPLACE IT"]); await q.install(d); assert(eq(d.sector, sb) && /still kept here/.test(q.last())); d.on(); await q.k.again(new Updater(d.access(), () => {}), q.kept.of(a)[0]); assert(eq(d.sector, sa), nm(a) + q.last()); }
ok("pulled half way through putting it back: nothing written, and PUT BACK does it");
{ const d = new FM1("FM-1_227", { loader: LOADER }), p = page(INS, store(), ["STOP"]); assert.equal(await p.install(d), "no"); assert(/update mode/.test(p.asked[0])); const q = page(INS, store(), ["INSTALL ANYWAY"]); assert.equal(await q.install(d), "done"); const r = page(INS, store()); assert.equal(await r.install(new FM1("x", { loader: STOCK_LOADER })), "refused"); ok("found in update mode, with nothing kept: you choose; the official one is the page's to refuse"); }
{ const d = new FM1("FM-1_227", { away: true }), p = page(INS, store()); assert.equal(await p.install(d), "failed"); assert.equal(p.error, "notfound"); d.away = false; d.busy = true; assert.equal(await p.install(d), "failed"); assert.equal(p.error, "busy"); ok("no FM-1, or its port is taken: the page's own words"); }
{ const s = store(), d = new FM1("FM-1_227"); d.save(1); await page(INS, s).install(d); d.save(2); d.stay = false; const q = page("FM-1_227", s); const r = d.reboot.bind(d); let n = 0; d.reboot = () => { r(); if (++n === 2) { d.stay = true; } }; const was = await q.install(d); assert(was === "done" && q.error === "noreturn" && /is kept here/.test(q.last()) && !q.asked.length); ok("it doesn't come back after the install: the save is kept, and it says so"); }

/* ---- which one ---- */
{ const s = store(), d = new FM1(INS), one = d.save(1); await page("FM-1_227", s).install(d); const two = new FM1("FM-1_227"); two.sector = image(INS, 5); let q = page(INS, s, ["LEAVE THE ONE ON IT"]); await q.install(two); assert(eq(two.sector, image(INS, 5)) && q.kept.of(INS).length === 2); q = page(INS, s, ["PUT IT BACK"]); await q.k.again(new Updater(two.access(), () => {}), q.kept.of(INS).find((e) => eq(unpack7(client(FAMILY[INS]).messages(q.kept.bytes(e))[5].slice(7, -1)).slice(0, 56), one.slice(280, 336)))); assert(eq(two.sector, one)); ok("the FM-1 has one of its own: both are kept, and you say which"); }
{ const s = store(), d = new FM1("FM-1_746"); d.save(1); await page("FM-1_224", s).install(d); d.sector = image("FM-1_227", 6); const q = page("FM-1_746", s, ["PUT IT BACK", "LEAVE IT"]), w = d.writes; await q.install(d); assert(d.writes === w && eq(d.sector, image("FM-1_227", 6))); assert(/Another firmware's save/.test(q.asked[1])); ok("something there that wasn't kept: asked again before it goes"); }
{ const s = store(), d = new FM1("FM-1_227"), sa = d.save(1); await page("FM-1_787", s).install(d); d.save(2); const q = page("FM-1_227", s, ["PUT IT BACK", "PUT IT BACK", "REPLACE IT"]); d.playing = true; await q.install(d); assert(/is playing/.test(q.last()) && !eq(d.sector, sa)); d.playing = false; await q.k.again(new Updater(d.access(), () => {}), q.kept.of("FM-1_227")[0]); assert(eq(d.sector, sa)); ok("while it plays: it says to stop it"); }

/* ---- Reel's other place, 0xF8000, which Tessera MIDI uses too ---- */
{ const s = store(), d = new FM1(REEL); const sa = d.save(1), low = d.low = image(REEL, 9); await page(INS, s).install(d); d.save(2); const midi = d.low = new Uint8Array(3840).fill(7);
  let q = page(REEL, s, ["PUT IT BACK", "LEAVE IT"]), w = d.writes; await q.install(d); assert(d.writes === w && eq(d.low, midi)); assert(/Tessera MIDI/.test(q.asked[1]) && /can't be undone/.test(q.asked[1]));
  q = page(REEL, s, ["PUT IT BACK", "REPLACE IT"]); await q.k.again(new Updater(d.access(), () => {}), q.kept.of(REEL)[0]); assert(eq(d.low, low) && eq(d.sector, sa)); ok("Reel, and Tessera MIDI in presets 1 to 4's place: Insular's save was kept, but that is asked about all the same"); }
{ const s = store(), d = new FM1(REEL); d.save(1); d.low = image(REEL, 9); await page(INS, s).install(d); d.save(2); d.low = new Uint8Array(3840); const q = page(REEL, s, ["PUT IT BACK", "REPLACE IT"]); await q.install(d); assert(eq(d.low, image(REEL, 9)) && q.asked.length === 2); ok("  that place empty: it can't tell, so it asks"); }
{ const s = store(), d = new FM1(REEL); d.save(1); d.low = image(REEL, 9); await page(INS, s).install(d); d.save(2); d.playing = true; const q = page(REEL, s, ["PUT IT BACK"]); await q.install(d); assert(/Reel is playing/.test(q.last())); ok("  Reel plays: it says to stop it"); }
{ const s = store(), d = new FM1(REEL); const sa = d.save(1); d.low = image(REEL, 9); await page(INS, s).install(d); d.save(2); await page(REEL, s, ["NOT NOW"]).install(d); await page("FM-1_746", s).install(d); d.save(3); assert.equal(shelf(s).of(REEL).length, 2); const q = page(REEL, s, ["PUT IT BACK"]); await q.install(d); assert(eq(d.sector, sa), q.last()); ok("  kept whole, then again with the shared part gone: the whole one is offered"); }
{ const s = store(), d = new FM1(REEL, { blunt: true }); d.save(1); d.low = image(REEL, 9); await page("FM-1_224", s).install(d); d.sector = image("FM-1_227", 6); const q = page(REEL, s, ["NOT NOW"]), w = d.writes; await q.install(d); assert(d.writes === w && /asked|replaces|goes where/.test(q.asked[0])); ok("  an older Reel, which never asks: nothing goes to it without a yes"); }
{ const d = new FM1("FM-1_833"), p = page(REEL, store(), ["STOP"]); await p.install(d); assert(/project 4/.test(p.asked[0])); ok("  Tessera under Reel's install: project 4 named"); }

/* ---- the browser's storage ---- */
{ const d = new FM1("FM-1_224"); d.save(1); const p = page(INS, store({ off: true }), ["STOP"]); assert.equal(await p.install(d), "no"); const q = page(INS, store({ off: true }), ["SAVE THE FILE, THEN INSTALL"]); assert.equal(await q.install(d), "done"); assert(q.files.length === 1 && client(FAMILY["FM-1_224"]).messages(q.files[0].bytes) && /^achuma-save-\d{4}-\d\d-\d\d-\d{4}\.syx$/.test(fileName(q.files[0]))); ok("storage off: it says so, and the file instead"); }
{ const s = store(), k = shelf(s), f = (id, n) => { const H = [0xF0, 0x7D, ...[...FAMILY[id].mark].map((c) => c.charCodeAt(0))], c = FAMILY[id].cmd || C0, b = image(id, n); return Uint8Array.from([...Array(69).keys()].flatMap((i) => [...H, c.part, 0, i, ...pack7([...b.slice(i * 56, i * 56 + 56), ...Array(56).fill(0)].slice(0, 56)), 0xF7]).concat([...H, c.end, 0xF7])); };
  for (let i = 0; i < 9; i++) for (const id of IDS) assert(k.keep(id, f(id, i), new Date(1e12 + i * 1e6))); assert.equal(k.all().length, 18); const n = k.all().length; k.keep(INS, f(INS, 8), new Date(2e12)); assert.equal(k.all().length, n); assert.equal(k.of(INS)[0].when, new Date(2e12).toISOString());
  s().setItem("fm1-saves-1", "{not json"); assert.deepEqual(k.all(), []); s().setItem("fm1-saves-1", JSON.stringify([{ id: INS, when: "2027-01-01T00:00:00Z", save: "AAAA" }, { id: "x" }, null, 5])); assert.equal(k.all().length, 1); assert.equal(k.bytes(k.all()[0]), null);
  const t = shelf(store({ room: 16000 })); assert(t.keep(INS, f(INS, 1))); assert(t.keep("FM-1_227", f("FM-1_227", 1))); assert.equal(t.keep("FM-1_224", f("FM-1_224", 1)), null); assert.equal(t.all().length, 2); assert(t.keep(INS, f(INS, 2), new Date(Date.now() + 1e6))); assert.equal(t.of(INS).length, 1); assert.equal(t.of("FM-1_227").length, 1);
  assert.equal(client(FAMILY["FM-1_227"]).messages(f(INS, 1)), null); assert.equal(client(FAMILY[INS]).messages(f(INS, 1).slice(72)), null); ok("three of each kept, a full one makes room only among its own, damaged entries are passed over"); }
console.log(`safe install: ${count} kinds of thing, all as they should be`); process.exit(0);
