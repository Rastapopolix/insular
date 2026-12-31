/* The editor's GET and SEND (docs/js/device.js) against the firmware's own link.c, as WebAssembly: node tests/link_test.mjs */
import { execSync } from "node:child_process"; import { readFileSync, writeFileSync } from "node:fs";
import { getMap, sendMap } from "../docs/js/device.js"; import { SIZE } from "../docs/js/engine.js";
writeFileSync("build/link_t.c", `#include "out.h"
#include "save.h"
#define X(n) __attribute__((export_name(#n), used))
void link_byte(uint8_t); void link_run(void); void ui_map(int); static uint8_t o[9000]; static uint32_t n;
void *memset(void*d,int c,__SIZE_TYPE__ k){uint8_t*p=d;while(k--)*p++=c;return d;} void *memcpy(void*d,const void*s,__SIZE_TYPE__ k){uint8_t*p=d;const uint8_t*q=s;while(k--)*p++=*q++;return d;}
void host_midi(uint32_t p){(void)p;} int host_sysex(const uint8_t*m,uint32_t k){while(k--)o[n++]=*m++;return 1;} int host_sysex_room(void){return 1;}
X(byte_) void byte_(int b){link_byte(b);} X(run) uint32_t run(void){uint32_t k;n=0;link_run();k=n;return k;} X(buf) uint8_t*buf(void){return o;}
X(start) void start(int k){ui_map(k);run_block(32);} X(map) map_t*map(void){return &M;}
int sv_host_read(uint8_t*b){(void)b;return 0;} int sv_host_write(const uint8_t*b){(void)b;return 0;} const char ui_build[]="TEST"; extern uint8_t ui_moved; X(moved) void moved(void){ui_moved=1;}`);
execSync("clang --target=wasm32 -O1 -ffreestanding -nostdlib -w -Isrc -Wl,--no-entry -o build/link_t.wasm build/link_t.c src/engine.c src/synth.c src/ui.c src/out.c src/run.c src/save.c src/link.c");
const x = (await WebAssembly.instantiate(readFileSync("build/link_t.wasm"), {})).instance.exports, u8 = () => new Uint8Array(x.memory.buffer), q = [];
const link = { drain() { q.length = 0; }, send(m) { for (const b of m) x.byte_(b); const n = x.run(), d = Array.from(u8().slice(x.buf(), x.buf() + n)); let m2 = []; for (const b of d) { m2.push(b); if (b === 0xF7) { q.push(m2); m2 = []; } } return true; }, async read() { return q.shift() ?? null; } };
const map = () => u8().slice(x.map(), x.map() + SIZE), same = (a, b) => a.length === b.length && a.every((v, i) => v === b[i]);
const ok = (n, v) => { console.log(v ? "ok  " : "FAIL", n); if (!v) process.exitCode = 1; };
x.start(1); const was = map(), got = await getMap(link, SIZE); ok("GET reads the map whole", same(got, was));
x.start(3); ok("  (another map on the FM-1)", !same(map(), was)); await sendMap(link, got); ok("SEND puts it back, byte for byte", same(map(), was));
{ const b = map(); b[SIZE - 2] = 2; b[SIZE - 1] = 3; await sendMap(link, b); ok("a tide goes with it", same(map(), b));
  const old = b.slice(0, SIZE - 2); await sendMap(link, old); ok("  a map from an editor before there was one: none", map()[SIZE - 2] === 0 && map()[SIZE - 1] === 0); await sendMap(link, was); }
got[0] = 9; let no = ""; try { await sendMap(link, got); } catch (e) { no = e.message; } ok("a map of another version is refused", /refused/.test(no) && same(map(), was));
got[0] = was[0]; await getMap(link, SIZE); x.moved(); no = ""; try { await sendMap(link, got); } catch (e) { no = e.message; } ok("a chain has moved on: refused, and it says so", /another map/.test(no) && same(map(), was));
await getMap(link, SIZE); await sendMap(link, got); ok("  read again: taken", same(map(), was));
