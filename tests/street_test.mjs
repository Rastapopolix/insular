/* The install page's street (docs/js/street.js): it is laid from the first shore to the last, its landmarks are the firmware's, a
 * signal stands at its head, a failure stops it. */
import { readFileSync } from "node:fs";
import { street, ALL, STOPS } from "../docs/js/street.js";
const ok = (n, v) => { console.log(v ? "ok  " : "FAIL", n); if (!v) process.exitCode = 1; };
const count = (f, c = 1) => f.reduce((a, v) => a + (v === c), 0), shore = readFileSync("src/shore.c", "utf8"), js = readFileSync("docs/js/street.js", "utf8");
const hex = (s, from, to) => [...s.slice(s.indexOf(from), s.indexOf(to)).matchAll(/0x[0-9A-F]+/g)].map((m) => +m[0]);
const fw = hex(shore, "PIC_GATE[10]", "#define SH_LIT"), here = hex(js, "const PIC =", "const TILE");
ok("the torii, the lantern, the pine, the fountain and the bridge: cell for cell the firmware's", fw.length === 58 && fw.join() === here.join());
let was = 0, grows = true; for (let i = 1; i <= 20; i++) { const n = count(street({ at: (ALL * i) / 20, none: true })); grows &&= n >= was; was = n; }
ok("it only grows", grows); ok(`${STOPS.length} landmarks in order`, STOPS.every((s, i) => !i || s.at > STOPS[i - 1].at));
const whole = street({ at: ALL, none: true, word: "INSULAR" }); ok("whole: the last pine stands", whole.slice(102 * 120).some((v, i) => v === 2 && i % 120 > 101));
ok("before it is laid, dots only", count(street({ at: 0, none: true })) < 10);
for (let at = 0; at <= ALL; at += 0.5) { const f = street({ at, word: `${Math.floor((at / ALL) * 97)}%` }); if (f.length !== 14400 || f.some((v) => v > 3)) { ok("every place along it draws", false); break; } }
ok("a signal at its head", count(street({ at: 40 })) > count(street({ at: 40, none: true })));
ok("stopped: the rest dotted, the signal gone", count(street({ at: 200, stopped: 900, word: "STOPPED" }), 3) > count(street({ at: 200, word: "50%" }), 3) + 20);
const five = (f, at) => { const t = readFileSync(f, "utf8"), from = t.indexOf(at) + at.length; return [...t.slice(from, t.indexOf(";", from)).matchAll(/\d+/g)].map((m) => +m[0]).slice(-25).join(); };
const map = five("src/ui.c", "GLYPH[T_COUNT][5] =");
ok("the map's marks: the site's and the simulator's are the firmware's", map === five("docs/js/site.js", "GLYPH =") && map === five("web/sim.html", "const G="));
