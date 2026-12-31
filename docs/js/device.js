/* SPDX-License-Identifier: GPL-3.0-only
 * The FM-1 over Web MIDI: its map read and sent (src/link.c's messages, F0 7D 'I' 'N' cmd .. F7). */
import { Updater, pack7, unpack7 } from "../install/fm1ota.js";
export const PRODUCT = "FM-1_467";
const HDR = [0xF0, 0x7D, 0x49, 0x4E], CH = 56;
const ours = (m, cmd) => m && m.length >= 6 && HDR.every((b, i) => m[i] === b) && m[4] === cmd;
export const canMidi = () => !!navigator.requestMIDIAccess;

export async function connect(log = () => {}) {
  if (!canMidi()) throw new Error("This browser has no Web MIDI. Use Chrome or Edge on a computer.");
  let midi;
  try { midi = await navigator.requestMIDIAccess({ sysex: true }); }
  catch (_) { throw new Error("The browser refused MIDI. Allow it from the icon in the address bar and try again."); }
  const up = new Updater(midi, log), d = await up.find((id) => id.text === PRODUCT);
  if (d) return d.link;
  throw new Error(up.scan?.busy?.length ? "Another app holds the FM-1's MIDI port. Close it and try again." : "No FM-1 running Insular found. Plug it in, with HOST off, and try again.");
}
async function answer(link, cmd, ms = 1000) {
  const end = Date.now() + ms;
  while (Date.now() < end) { const m = await link.read(end - Date.now()); if (ours(m, cmd)) return m; }
  return null;
}
export async function getMap(link, size) {
  link.drain(); link.send([...HDR, 1, 0xF7]);
  const h = await answer(link, 0x10); if (!h) throw new Error("The FM-1 didn't answer.");
  const out = [];
  for (let i = 0; i < h[5]; i++) { const m = await answer(link, 0x11); if (!m || m[5] !== i) throw new Error("The map stopped part way. Try again."); out.push(...Array.from(unpack7(m.slice(6, -1))).slice(0, CH)); }
  if (out.length < size) throw new Error("The FM-1 runs a different version. Install the newest build.");
  return Uint8Array.from(out.slice(0, size));
}
export async function sendMap(link, bytes) {
  const n = Math.ceil(bytes.length / CH), img = new Uint8Array(n * CH); img.set(bytes); link.drain();
  for (let i = 0; i < n; i++) {
    const m = [...HDR, 2, i, ...pack7(img.slice(i * CH, (i + 1) * CH)), 0xF7]; let ok = null;
    for (let t = 0; t < 3 && !ok; t++) { link.send(m); const a = await answer(link, 0x12, 600); if (a && a[5] === i) ok = a; }
    if (!ok) throw new Error("The FM-1 stopped answering. Nothing on it was changed.");
  }
  link.send([...HDR, 3, 0xF7]);
  const r = await answer(link, 0x13, 1500);
  if (!r) throw new Error("The FM-1 didn't confirm.");
  if (r[5] === 2) throw new Error("The FM-1's chain is on another map now, so nothing was changed. Read the map again.");
  if (r[5]) throw new Error("The FM-1 refused the map. Install the newest build.");
}
