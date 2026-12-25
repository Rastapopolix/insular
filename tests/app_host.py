#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The whole firmware (app/app.c, the platform's files with it) on the PC, for a test: preprocessed, the pi32v2 asm
taken out, the flash chip simulated behind the driver's own range checks, the screen kept in memory.

  python3 tests/app_host.py tests/app_test.c build/app_test     (needs clang, gcc)
  python3 tests/app_host.py --wasm (unused)  (needs clang, Emscripten's emcc: the browser's)

The test is compiled after the firmware in one unit, so it sees every static. It needs the platform's generated tables
(tessera/tools/build.py's generate step: run here)."""
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
T = ROOT / "tessera"
GEN = ROOT / "build/gen"


def sub(s, pat, rep, n=1):
    s, k = re.subn(pat, lambda m: rep, s, flags=re.S)
    if k < 1 or (n and k != n):
        raise SystemExit(f"app_host: {pat!r} found {k} times: the platform changed")
    return s


def main():
    wasm = sys.argv[1] == "--wasm"
    test, out = Path(sys.argv[1 + wasm]), Path(sys.argv[2 + wasm])
    GEN.mkdir(parents=True, exist_ok=True)
    for tool, name in (("gen_ui_palettes.py", "ui_palettes.h"), ("gen_aa_keycaps.py", "ui_keycaps.h"),
                       ("gen_tables.py", "melodee_tables.h")):
        if not (GEN / name).exists():
            subprocess.run([sys.executable, str(T / "tools" / tool), str(GEN / name)], check=True, cwd=T,
                           stdout=subprocess.DEVNULL)
    (GEN / "build_options.h").write_text("")
    inc = [f"-I{p}" for p in (GEN, T / "firmware/hal", T / "firmware/src", ROOT / "app", ROOT / "src",
                              T / "firmware/src/x0x")]
    s = subprocess.run(["clang", "-E", "-P", "-ffreestanding", "-fno-builtin", "-std=gnu11", "-w", "-DMELODEE_DUAL_CORE=1",
                        *inc, str(ROOT / "app/app.c")], check=True, capture_output=True, text=True).stdout
    s = re.sub(r"__asm__\s*(volatile)?\s*\((?:[^()]|\([^()]*\))*\)\s*;", ";", s)
    s = re.sub(r"__attribute__\s*\(\(\s*section\(\"[^\"]*\"\)\s*\)\)", "", s)
    s = re.sub(r"section\(\"[^\"]*\"\)\s*,?", "", s)
    # the chip: after the driver's own checks
    for fn, call in (("fl_erase4k_ram", "return sim_erase(off);"), ("fl_prog_ram", "return sim_prog(off, src, n);"),
                     ("fl_read_ram", "return sim_read(off, dst, n);"), ("fl_jedec_ram", "return 0x856014u;")):
        at = re.search(re.escape(fn) + r"\((?:void|uint32_t off[^)]*)\)\s*\{", s).end()
        s = s[:at] + re.sub(r"if \(fl_enter\(&s\)\) return [^;]*;", lambda m: call, s[at:], count=1)
    s = sub(s, r"static void fm1_wdt_feed\(void\) \{[^}]*\}", "static void fm1_wdt_feed(void) {}")
    s = sub(s, r"static void cv_blit\(uint32_t x, uint32_t y\)\s*\{", "static void cv_blit(uint32_t x, uint32_t y)\n"
            "{ sim_blit(x, y, cv_w, cv_h, cv_px); return;")
    s = sub(s, r"static void space_report\(uint32_t \*flash, uint32_t \*ram\)\s*\{",
            "static void space_report(uint32_t *flash, uint32_t *ram)\n{ *flash = sim_room; *ram = 0; return;")
    pre = ("int sim_erase(unsigned); int sim_prog(unsigned, const unsigned char *, unsigned);\n"
           "int sim_read(unsigned, unsigned char *, unsigned);\nextern unsigned sim_room;\n"
           "void sim_blit(unsigned, unsigned, unsigned, unsigned, const unsigned short *);\n")
    # (the preprocessed text has lost the macros: the app's own plain ones again, for the test)
    defs = {}
    for f in ("src/insular.h", "src/out.h", "src/save.h", "app/app.c"):
        for n, v in re.findall(r"^#define (\w+) ([^\n/]*)", (ROOT / f).read_text(), re.M):
            defs[n] = v.strip()
    rgb = re.search(r"^#define RGB\(.*$", (T / "firmware/src/gfx.c").read_text(), re.M).group(0)
    s += "\n" + rgb
    s += "\n" + "".join(f"#undef {n}\n#define {n} {v}\n" for n, v in defs.items())
    c = out.with_suffix(".c")
    c.parent.mkdir(parents=True, exist_ok=True)
    if wasm:    # no assembler: the linker script's symbols as C (the delay's arena, the rest never run)
        s = re.sub(r",\s*_resource_end\[\]", "", s)
        s = re.sub(r"\b_resource_end\b", "(_resource_start + 307200)", s)
        syms = sorted(set(re.findall(r"\b(_[a-z]\w*)\[\]", s)) - {"_resource_start"})
        ld = out.with_name(out.stem + "_ld.c")
        ld.write_text("unsigned char _resource_start[307216] __attribute__((aligned(16)));\n" +
                      "".join(f"char {n}[64] __attribute__((aligned(16)));\n" for n in syms) +
                      "const char fm1_fatal_stubs[64];\nvoid fm1_core1_start(void) {}\nvoid isr_alnk0(void) {}\nvoid isr_timer5(void) {}\n")
        c.write_text(pre + s + f'\n#include "{test.resolve()}"\n')
        # the device's registers and SRAM are plain addresses below 32 MiB: the program's own memory starts above them
        subprocess.run(["emcc", "-O2", "-w", "-std=gnu11", "-fno-builtin", "-ffp-contract=off", "--no-entry", "-sSTANDALONE_WASM",
                        "-sGLOBAL_BASE=33554432", "-sINITIAL_MEMORY=67108864", "-sSTACK_SIZE=1048576", "-sFILESYSTEM=0",
                        "-o", str(out), str(c), str(ld)], check=True)
        return
    c.write_text(pre + s + f'\n#include "{test.resolve()}"\n')
    # the linker script's symbols: an arena for the delay, the rest unused
    syms = sorted(set(re.findall(r"\b(_[a-z]\w*)\[\]", s)) - {"_resource_start", "_resource_end"})
    syms += ["fm1_fatal_stubs", "fm1_core1_start", "isr_alnk0", "isr_timer5"]    # (crt0's, never run here)
    a = out.with_suffix(".s")
    a.write_text(".bss\n.balign 16\n.globl _resource_start\n_resource_start: .space 307200\n.globl _resource_end\n"
                 "_resource_end: .space 16\n" + "".join(f".globl {n}\n{n}:\n" for n in syms) + ".space 64\n"
                 '.section .note.GNU-stack,"",@progbits\n')
    subprocess.run(["gcc", "-O1", "-g", "-w", "-std=gnu11", "-fno-builtin", "-no-pie", "-fno-pie", "-ffp-contract=off",
                    "-o", str(out), str(c), str(a), "-lm"], check=True)


main()
