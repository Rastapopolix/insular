/* SPDX-License-Identifier: GPL-3.0-only
 * SAFE INSTALL. All six firmwares keep what SAVE keeps in one place on the FM-1, so the first SAVE in a new one writes over the last one's. This looks after that:
 *   before an install   which firmware is on the FM-1; its save is read, and kept in this browser with its name and date, and offered as a file
 *   after it            if this browser has a save of the firmware just installed, it offers to put it back. It asks first, always
 * What can't be read is said plainly, and you choose whether to go on. The same file in Achuma, Carpincho, Insular, Reel, Rinse and Strofa; their sites share
 * one address, so each page finds what the others kept.
 *   const safe = safeInstall({ id: "FM-1_227", root: $("kept"), at: $("status"), Updater, log, idle: () => !writing });
 *   await safe.before(up, ota)   false: don't install. up: an Updater; ota: what it found in update mode, or null
 *   await safe.after()           it is installed;  safe.stopped()  it isn't, or not all of it
 * The commands, F0 7D mark mark cmd .. F7: app/backup.c in Carpincho and Rinse, app/app.c in Achuma and Strofa, app/presets.c in Reel, src/link.c in Insular. */
const COMMON = { ask: 0x01, part: 0x02, end: 0x03, head: 0x10, data: 0x11, took: 0x12, done: 0x13 };
export const FAMILY = {
  "FM-1_224": { name: "Achuma", mark: "AC", what: "garden" },
  "FM-1_227": { name: "Carpincho", mark: "CP", what: "pond and scenes" },
  "FM-1_467": { name: "Insular", mark: "IN", what: "maps and chain", cmd: { ask: 0x04, part: 0x05, end: 0x06, head: 0x14, data: 0x15, took: 0x16, done: 0x17 } },   /* (01 to 03 are its editor's) */
  "FM-1_733": { name: "Reel", mark: "RL", what: "presets", shared: 3840, lost: "its presets 5 to 7 and settings" },      /* shared: from this byte on, its save is in the one place. The bytes before it, presets 1 to 4, are in another (0xF8000), which only Tessera MIDI uses too. Builds before 2027 write over anything without asking, so the page says it first */
  "FM-1_746": { name: "Rinse", mark: "RN", what: "scenes and song" },
  "FM-1_787": { name: "Strofa", mark: "ST", what: "songs" },
};
const SHARED_ID = "FM-1_382";                                    /* Soft Wax, and Reel until 2026-12-26: only its answer tells which */
/* others of the family: none of these can be read from here. uses: it keeps something in the same place */
const OTHERS = [[/^FM-1_337$/, "Ferric", true], [/^FM-1_627$/, "Unari", true], [/^FM-1_(8\d+|9\d+)$/, "Tessera", "midi"]];
export const LOADER = "ota-FM-1_900";
const KEY = "fm1-saves-1", WAY = "fm1-saves-way", KEEP = 3, CHUNK = 72;
const wait = (ms) => new Promise((r) => setTimeout(r, ms));
const err = (code, msg) => Object.assign(new Error(msg), { code });

/* ---- the FM-1's side: one firmware's save, out and back ---- */
export function client(fw) {
  const H = [0xF0, 0x7D, fw.mark.charCodeAt(0), fw.mark.charCodeAt(1)], C = fw.cmd || COMMON, num = (m) => m[5] << 7 | m[6];
  const ours = (m, cmd) => !!m && m.length >= 6 && H.every((b, i) => m[i] === b) && m[4] === cmd;
  const answer = async (link, cmd, ms) => { const end = Date.now() + ms; while (Date.now() < end) { const m = await link.read(end - Date.now()); if (ours(m, cmd)) return m; if (!m && link.lost) return null; } return null; };
  const split = (b) => { const l = []; for (let i = 0; i < b.length;) { const j = b.indexOf(0xF7, i); if (b[i] !== 0xF0 || j < 0) return []; l.push(Array.from(b.slice(i, j + 1))); i = j + 1; } return l; };
  return {
    /* a file's messages, or null: not this firmware's, or not whole */
    messages(bytes) { const l = split(bytes), p = l.slice(0, -1); return p.length && ours(l[l.length - 1], C.end) && p.every((m, i) => ours(m, C.part) && m.length === CHUNK && num(m) === i) ? l : null; },
    /* { bytes } the save, as the file that puts it back; { none: true, other } nothing of its own there; throws silent, cut or lost */
    async read(link, part = () => {}) {
      let head = null;
      link.drain();
      for (let t = 0; t < 2 && !head; t++) {
        if (!link.send([...H, C.ask, 0xF7])) throw err("lost", "The FM-1 was disconnected.");
        head = await answer(link, C.head, 1500);
      }
      if (!head) throw link.lost ? err("lost", "The FM-1 was disconnected.") : err("silent", "It didn't answer. Older builds can't hand their save over.");
      const n = num(head), got = [];
      if (!n) return { none: true, other: head.length > 8 && head[7] === 1 };
      while (got.length < n) {
        const m = await answer(link, C.data, 2000);
        if (!m || num(m) !== got.length || m.length !== CHUNK) throw link.lost ? err("lost", "The FM-1 was disconnected.") : err("cut", `It stopped at part ${got.length + 1} of ${n}.`);
        got.push(m); part(got.length / n);
      }
      return { bytes: new Uint8Array(got.flatMap((m) => [...H, C.part, ...m.slice(5)]).concat([...H, C.end, 0xF7])) };
    },
    /* what it says at the end, 0 to 5 (4: another firmware's data is there and over is false). Until the end nothing is written */
    async write(link, bytes, over, part = () => {}) {
      const l = this.messages(bytes), n = l ? l.length - 1 : 0;
      if (!l) throw err("file", "This save is damaged, so it wasn't sent.");
      link.drain();
      for (let i = 0; i < n; i++) {
        let ok = null;
        for (let t = 0; t < 3 && !ok && !link.lost; t++) { link.send(l[i]); const a = await answer(link, C.took, 1000); if (a && num(a) === i) ok = a; }
        if (!ok) throw err(link.lost ? "lost" : "cut", `The FM-1 stopped at part ${i + 1} of ${n}. Nothing on it was changed.`);
        part((i + 1) / n);
      }
      link.send(over ? [...H, C.end, 0x01, 0xF7] : l[n]);
      const r = await answer(link, C.done, 6000);
      if (!r) throw err("unsure", "The FM-1 didn't confirm. Switch it off and on to see what it has.");
      return r[5];
    },
  };
}

/* ---- the browser's side: what is kept, the newest three of each firmware ---- */
const b64 = (b) => { let s = ""; for (const v of b) s += String.fromCharCode(v); return btoa(s); };
const un64 = (s) => Uint8Array.from(atob(s), (c) => c.charCodeAt(0));
export function shelf(storage) {
  const get = (k) => { try { return storage().getItem(k); } catch (_) { return null; } };
  const all = () => {
    let l; try { l = JSON.parse(get(KEY) || "[]"); } catch (_) { return []; }
    return (Array.isArray(l) ? l : []).filter((e) => e && FAMILY[e.id] && typeof e.save === "string" && !Number.isNaN(Date.parse(e.when))).sort((a, b) => Date.parse(b.when) - Date.parse(a.when));
  };
  const put = (l) => { try { const s = JSON.stringify(l); storage().setItem(KEY, s); return storage().getItem(KEY) === s; } catch (_) { return false; } };
  return {
    all, of: (id) => all().filter((e) => e.id === id),
    bytes: (e) => { try { const b = un64(e.save); return client(FAMILY[e.id]).messages(b) ? b : null; } catch (_) { return null; } },
    /* kept, and read back: its entry, or null. The same save again is the one entry, with the new date. To make room only older ones of the same firmware go, never another's last */
    keep(id, bytes, when = new Date()) {
      const save = b64(bytes), e = { id, name: FAMILY[id].name, when: when.toISOString(), save };
      const rest = all().filter((x) => x.id !== id || x.save !== save), mine = rest.filter((x) => x.id === id).slice(0, KEEP - 1);
      for (let n = mine.length; n >= 0; n--) { const keep = new Set(mine.slice(0, n)); if (put([e, ...rest.filter((x) => x.id !== id || keep.has(x))])) return e; }
      return null;
    },
    forget: (e) => put(all().filter((x) => !(x.id === e.id && x.when === e.when && x.save === e.save))),
    way: { set: (v) => { try { storage().setItem(WAY, JSON.stringify(v)); } catch (_) { /* (only a help) */ } }, get: () => { try { const v = JSON.parse(get(WAY)); return v && typeof v.name === "string" ? v : null; } catch (_) { return null; } }, none: () => { try { storage().removeItem(WAY); } catch (_) { /* as above */ } } },
  };
}
/* which halves of a save hold something: [its own place, the one they all share]. Only Reel has the first */
const image = (id, b) => { const o = [], l = (b && client(FAMILY[id]).messages(b)) || []; for (const m of l.slice(0, -1)) { let a = 0, n = 0, k = 0; for (const v of m.slice(7, -1)) { a |= v << n; n += 7; if (n >= 8 && k < 56) { o.push(a & 255); a >>>= 8; n -= 8; k++; } } } return o; };
const halves = (id, b) => { const s = FAMILY[id].shared, i = image(id, b); return s ? [i.slice(0, s).some(Boolean), i.slice(s, 2 * s).some(Boolean)] : [false, i.length > 0]; };
const holed = (id, b) => { const [own, all] = halves(id, b); return own && !all; };
/* may save b go on with no other question? now: what the FM-1 has of this firmware's (bytes, or none); safe: what is in the shared place was kept. Each place b
 * writes to must hold this firmware's own save, or one that is kept. Reel answers 4 for either place and doesn't say which, so a doubt about one is a question */
const clear = (id, b, now, safe) => { const [own, all] = halves(id, b), [o, a] = halves(id, now); return (!own || o) && (!all || a || safe); };
const sameOwn = (id, a, b) => { const s = FAMILY[id].shared; return same(image(id, a).slice(0, s), image(id, b).slice(0, s)); };
const same = (a, b) => a.length === b.length && a.every((v, i) => v === b[i]);
export const dated = (e) => new Date(e.when).toLocaleString(undefined, { dateStyle: "medium", timeStyle: "short" });
export const fileName = (e) => { const d = new Date(e.when), p = (n) => String(n).padStart(2, "0"); return `${FAMILY[e.id].name.toLowerCase()}-save-${d.getFullYear()}-${p(d.getMonth() + 1)}-${p(d.getDate())}-${p(d.getHours())}${p(d.getMinutes())}.syx`; };

/* ---- what is done, and when. ui: tell(text), ask(text, [words]) -> which, part(0 .. 1 or null), file(entry or {id, when, bytes}), show() ---- */
export function keeper({ id, log = () => {}, kept, ui }) {
  const me = FAMILY[id]; let up = null, from = null;
  const WHY = ["", "The FM-1 found the save damaged. Nothing was changed.", "The FM-1's memory refused the write. Try again; if it keeps failing, switch the FM-1 off and on.", "The FM-1 has no memory to write to.", "Nothing was changed.", `${me.name} is playing. Press PLAY on the FM-1 to stop it, then press PUT BACK.`];
  const who = async (d) => {
    if (FAMILY[d.id.text]) return { id: d.id.text, ...FAMILY[d.id.text] };
    if (d.id.text !== SHARED_ID) return null;
    try { const r = await client(FAMILY["FM-1_733"]).read(d.link, ui.part); return { id: "FM-1_733", ...FAMILY["FM-1_733"], early: r }; }
    catch (e) { if (e.code !== "silent") throw e; return { id: SHARED_ID, name: "Soft Wax", free: true }; }
  };
  const stored = (id, bytes) => { const e = kept.keep(id, bytes); ui.show(); return e; };
  /* the firmware on it now, its save kept. false: stop */
  async function before(u, ota = null) {
    up = u; from = null; ui.tell("");
    if (ota) {
      if (ota.id.text !== LOADER) return true;                   /* (the page refuses that one) */
      const w = kept.way.get();
      if (w && w.kept) { from = w; ui.tell(`The FM-1 waits in update mode. Its ${w.name} save was kept here before that.`); return true; }
      return await ui.ask("The FM-1 waits in update mode, so what was saved on it can't be read. Installing doesn't touch it, but the first SAVE in the new firmware writes over it.", ["INSTALL ANYWAY", "STOP"]) === 0;
    }
    for (;;) {
      const d = await up.findDevice((x) => !/^ota-/i.test(x.model)); let f = null, r = null, why = "";
      from = { id: d.id.text, name: d.id.text, kept: false };
      try {
        ui.tell("Reading what is saved on the FM-1...");
        f = await who(d);
        if (f) { from.id = f.id; from.name = f.name; if (!f.free) r = f.early || await client(f).read(d.link, ui.part); }
      } catch (e) { why = e.message; log(`safe install: ${f ? f.name : d.id.text}: ${e.code || ""} ${e.message}`); }
      ui.part(null); d.link.close();
      if (f && f.free) { ui.tell(`${f.name} is on the FM-1. It keeps nothing in the place ${me.name} saves to.`); break; }
      if (r && r.none && !r.other) { ui.tell(`${f.name} is on the FM-1, with nothing of its own saved.`); break; }
      if (r && r.bytes) {
        const e = stored(f.id, r.bytes);
        if (e) { from.kept = true; ui.tell(`Your ${f.name} save is kept in this browser, ${dated(e)}. Browser data can be cleared, so save the file too, below.`); break; }
        const a = { id: f.id, when: new Date().toISOString(), bytes: r.bytes }, k = await ui.ask(`This browser won't keep your ${f.name} save. Save it as a file, or it is lost at the first SAVE in ${me.name}.`, ["SAVE THE FILE, THEN INSTALL", "INSTALL ANYWAY", "STOP"]);
        if (k === 2) return stop();
        if (k === 0) { ui.file(a); from.kept = true; ui.tell(`Your ${f.name} save went to your downloads: ${fileName(a)}.`); await wait(600); } else ui.tell("");
        break;
      }
      const lose = f && f.id === id ? "Installing doesn't touch what is saved." : `Installing doesn't touch it, but the first SAVE in ${me.name} writes over it.`;
      if (why) {
        const k = await ui.ask(`${from.name} is on the FM-1, and its save couldn't be read. ${why} ${lose}`, ["TRY AGAIN", "INSTALL ANYWAY", "STOP"]);
        if (k === 0) continue;
        if (k === 2) return stop();
      } else {
        const o = OTHERS.find(([re]) => re.test(d.id.text));
        if (o) from.name = o[1];
        const t = r && r.other ? `${f.name} is on the FM-1, but the save in its memory is another firmware's, or damaged. Only its own firmware can read it. ${lose}`
          : !o ? `The FM-1 runs ${d.id.text}, which this page doesn't know, so it can't read what is saved there. If it keeps something in the same place, the first SAVE in ${me.name} writes over it.`
          : o[2] === "midi" ? `Tessera is on the FM-1. If it is Tessera MIDI, one of the two copies of its project 4 is where ${me.name} saves, and this page can't read it. Back up in Tessera first.`
          : `${o[1]} is on the FM-1. It saves in the same place as ${me.name}, and this page can't read it. Back it up on ${o[1]}'s own page first. ${lose}`;
        if (await ui.ask(t, ["INSTALL ANYWAY", "STOP"]) !== 0) return stop();
      }
      ui.tell(""); break;
    }
    kept.way.set({ id: from.id, name: from.name, kept: from.kept });
    return true;
  }
  const stop = () => { ui.tell("Stopped. Nothing was installed."); return false; };
  /* entry e onto the FM-1 that runs this page's firmware. sure: what is there now may go */
  async function back(link, e, sure) {
    const bytes = kept.bytes(e); let r;
    if (!bytes) { ui.tell("This save is damaged, so it wasn't sent."); return false; }
    ui.tell("Putting it back. Don't unplug the FM-1.");
    r = await client(me).write(link, bytes, sure, ui.part); ui.part(null);
    if (r === 4) {
      if (await ui.ask(me.shared ? `Another firmware's save is where your ${me.name} save goes, and this page can't tell whose. Presets 1 to 4 go where only Tessera MIDI saves too, a copy of its project 4. Presets 5 to 7 go where all these firmwares save. Replacing it can't be undone. Replace it?` : `Another firmware's save is in that place on the FM-1. Replace it with your ${me.name} save?`, ["REPLACE IT", "LEAVE IT"]) !== 0) { ui.tell(WHY[4]); return false; }
      r = await client(me).write(link, bytes, true, ui.part); ui.part(null);
    }
    ui.tell(r ? WHY[r] || `The FM-1 answered ${r}. Nothing was changed.` : `Your ${me.name} save is back, as it was on ${dated(e)}.`);
    return !r;
  }
  /* it is installed: is there one to put back? */
  async function after() {
    const l = kept.of(id), w = from; let mine = l[0], d = null;
    if (mine && holed(id, kept.bytes(mine))) mine = l.find((e) => { const b = kept.bytes(e); return b && !holed(id, b) && sameOwn(id, b, kept.bytes(mine)); }) || mine;   /* (the newest lacks what others wrote over, and an older one has it, the rest the same) */
    kept.way.none(); from = null;
    if (!mine) return;
    const later = `Your ${me.name} save of ${dated(mine)} is kept here. PUT BACK, below, puts it on the FM-1.`;
    try {
      d = await up.waitFor((x) => x.text === id, 12000, true);
      if (!d) { ui.tell(later); return; }
      let now = null;
      try { now = await client(me).read(d.link, ui.part); } catch (e) { ui.part(null); log(`safe install: after: ${e.message}`); ui.tell(e.code === "silent" ? `Your ${me.name} save of ${dated(mine)} is kept here, but this build can't take it back. Install the newest one first.` : later); return; }
      ui.part(null);
      const b = kept.bytes(mine);
      if (!b) return;
      if (now.bytes && same(now.bytes, b)) { ui.tell(`Your ${me.name} save is still on the FM-1. It is kept here too, ${dated(mine)}.`); return; }
      const gone = now.bytes && holed(id, now.bytes) && !holed(id, b);
      if (now.bytes && !gone) {
        const held = stored(id, now.bytes);
        if (await ui.ask(`This FM-1 has a ${me.name} save already${held ? ", now kept here too" : ""}. This browser also has the one of ${dated(mine)}. Which do you want on the FM-1?`, ["LEAVE THE ONE ON IT", "PUT THE KEPT ONE ON IT"]) !== 1) { ui.tell("Left as it is."); return; }
        await back(d.link, mine, clear(id, b, now.bytes, false)); return;
      }
      const over = w && w.id !== id && w.kept;
      if (await ui.ask(`Put back your ${me.name} save of ${dated(mine)}?${over ? ` It goes where the ${w.name} save is, which was kept before the install.` : me.shared ? " It replaces whatever another firmware saved there." : ""}${gone ? ` The FM-1 has the rest of it still, but not ${me.lost}.` : ""}`, ["PUT IT BACK", "NOT NOW"]) !== 0) { ui.tell(later); return; }
      await back(d.link, mine, clear(id, b, now.bytes, !!over));
    } catch (e) { ui.part(null); log(`safe install: after: ${e.message}`); ui.tell(`${e.message} It is still kept here. PUT BACK, below, tries again.`); }
    finally { if (d) d.link.close(); }
  }
  function stopped() {
    const w = kept.way.get() || from;
    if (w && w.kept) ui.tell(`Your ${w.name} save is safe: it was kept before the install began.`);
  }
  /* from the list: the FM-1 is found anew. sure once you have said yes here */
  async function again(u, e) {
    let d = null; up = u;
    try {
      d = await u.find((x) => x.text === id);
      if (!d) { ui.tell(u.scan?.busy?.length ? "Another app holds the FM-1's MIDI port. Close it and try again." : `No FM-1 running ${me.name} found. Connect it by USB, switch it on and try again.`); return; }
      let now = null; try { now = await client(me).read(d.link, ui.part); } catch (x) { if (x.code !== "silent") throw x; }
      ui.part(null);
      if (!now) { ui.tell("This build can't take a save back. Install the newest one first."); return; }
      if (now.bytes) { if (same(now.bytes, kept.bytes(e) || [])) { ui.tell("That save is on the FM-1 already."); return; } stored(id, now.bytes); }
      const t = now.bytes ? `Replace the ${me.name} save on the FM-1 with the one of ${dated(e)}? The one on it is kept here first.` : `Put your ${me.name} save of ${dated(e)} on the FM-1?${me.shared ? " It replaces whatever another firmware saved there." : ""}`;
      if (await ui.ask(t, ["PUT IT BACK", "NOT NOW"]) !== 0) { ui.tell(""); return; }
      await back(d.link, e, clear(id, kept.bytes(e), now.bytes, false));
    } catch (x) { ui.part(null); log(`safe install: ${x.message}`); ui.tell(x.message); }
    finally { if (d) d.link.close(); }
  }
  /* BACK UP NOW, where the page has no button of its own for it */
  async function now(u) {
    let d = null;
    try {
      d = await u.find((x) => x.text === id);
      if (!d) { ui.tell(`No FM-1 running ${me.name} found. Connect it by USB, switch it on and try again.`); return; }
      const r = await client(me).read(d.link, ui.part); ui.part(null);
      if (!r.bytes) { ui.tell(`Nothing of ${me.name}'s is saved on this FM-1 yet.`); return; }
      const e = stored(id, r.bytes), a = e || { id, when: new Date().toISOString(), bytes: r.bytes };
      ui.file(a); ui.tell(`Backed up: ${fileName(a)}, in your downloads${e ? ", and kept here" : ""}.`);
    } catch (x) { ui.part(null); log(`safe install: ${x.message}`); ui.tell(x.message); }
    finally { if (d) d.link.close(); }
  }
  return { before, after, stopped, again, now };
}

/* ---- the page's side. It draws itself: what it says and asks under `at`, what is kept in `root` ---- */
export function safeInstall({ id, root, at, Updater, log = () => {}, idle = () => true, own = false }) {
  const me = FAMILY[id], el = (t, text = "", cls = "") => { const e = document.createElement(t); if (text) e.textContent = text; if (cls) e.className = cls; return e; };
  const btn = (t, f, cls = "btn") => { const b = el("button", t, cls); b.type = "button"; b.addEventListener("click", f); return b; };
  const kept = shelf(() => localStorage), box = el("div"), words = el("p"), bar = el("div", "", "bar"), fill = el("i"), row = el("div");
  const vis = (e, on) => { e.hidden = !on; e.style.display = on ? (e === row ? "flex" : "") : "none"; };      /* (a page's own display would undo hidden) */
  box.className = "status"; box.setAttribute("role", "status"); box.setAttribute("aria-live", "polite"); words.style.margin = "0"; bar.append(fill); row.style.cssText = "flex-wrap:wrap;gap:12px;margin-top:16px";
  vis(bar, false); vis(row, false); vis(box, false); box.append(words, bar, row); at.after(box);
  let busy = false, asked = null;
  const bytesOf = (e) => e.bytes || kept.bytes(e);
  const ui = {
    tell(t) { words.textContent = t; vis(row, false); vis(box, !!t); },
    part(p) { vis(bar, p !== null); if (p !== null) fill.style.width = `calc(${p * 100}% - 4px)`; },
    ask(t, w) { ui.tell(t); ui.part(null); row.replaceChildren(...w.map((x, i) => btn(x, () => { const a = asked; asked = null; vis(row, false); if (a) a(i); }))); vis(row, true); row.firstChild.focus({ preventScroll: true }); box.scrollIntoView?.({ block: "nearest" }); return new Promise((r) => { asked = r; }); },
    file(e) { const b = bytesOf(e); if (!b) { ui.tell("This save is damaged."); return; } const a = el("a"); a.href = URL.createObjectURL(new Blob([b], { type: "application/octet-stream" })); a.download = fileName(e); a.click(); setTimeout(() => URL.revokeObjectURL(a.href), 4000); },
    show,
  };
  const K = keeper({ id, log, kept, ui });
  const run = async (job) => {
    if (busy || !idle()) return;
    busy = true;
    try {
      if (!navigator.requestMIDIAccess) throw new Error("This browser has no Web MIDI. Use Chrome or Edge.");
      let midi; try { midi = await navigator.requestMIDIAccess({ sysex: true }); } catch (_) { throw new Error("The browser refused MIDI access. Allow it (the icon in the address bar) and try again."); }
      ui.tell("Looking for the FM-1..."); await job(new Updater(midi, log));
    } catch (e) { ui.tell(e.message); }
    busy = false;
  };
  function show() {
    const l = kept.all(), ul = el("ul"); ul.style.cssText = "list-style:none;padding:0;margin:16px 0";
    for (const e of l) {
      const li = el("li"), t = el("span", `${FAMILY[e.id].name}, ${dated(e)}`); li.style.cssText = "display:flex;flex-wrap:wrap;gap:12px;align-items:center;margin:0 0 12px"; t.style.flex = "1 1 220px"; li.append(t);
      if (e.id === id) li.append(btn("PUT BACK", () => run((u) => K.again(u, e))));
      li.append(btn("FILE", () => ui.file(e)), btn("FORGET", async () => { if (busy || !idle() || asked) return; busy = true; if (await ui.ask(`Forget the ${FAMILY[e.id].name} save of ${dated(e)}? It can't be brought back, unless you have its file.`, ["FORGET IT", "KEEP IT"]) === 0) kept.forget(e); ui.tell(""); busy = false; show(); }));
      ul.append(li);
    }
    const p = el("p", "Achuma, Carpincho, Insular, Reel, Rinse and Strofa all save in one place on the FM-1, so a SAVE in one writes over another's. Their install pages share this list."), q = el("p", "Kept in this browser on this computer only, the newest three of each. Clearing the browser's data takes them with it: save the files you care about.", "note");
    root.replaceChildren(p, l.length ? ul : el("p", "Nothing kept yet."), q);
    if (own) {
      const f = el("input"); f.type = "file"; f.accept = ".syx"; f.setAttribute("aria-label", `A file of ${me.name}'s save (.syx)`);
      f.addEventListener("change", async () => { const x = f.files[0]; if (!x) return; const b = new Uint8Array(await x.arrayBuffer()); if (!client(me).messages(b)) { ui.tell(`${x.name}: not a whole ${me.name} save.`); return; } const e = kept.keep(id, b, new Date(x.lastModified || Date.now())); show(); ui.tell(e ? `${x.name}: in the list below. PUT BACK puts it on the FM-1.` : "This browser won't keep it."); });
      const d = el("div"); d.style.cssText = "display:flex;flex-wrap:wrap;gap:16px;align-items:center;margin:16px 0"; d.append(btn("BACK UP NOW", () => run((u) => K.now(u))), f); root.append(d);
    }
  }
  addEventListener("storage", (e) => { if (e.key === KEY) show(); });   /* (another tab's) */
  show();
  return { before: K.before, after: K.after, stopped: K.stopped };
}
