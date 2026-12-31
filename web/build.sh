#!/bin/sh
# The site in build/site: docs/ as it is, the engine as WebAssembly, and the simulator (clang and wasm-ld, LLVM 14 or later)
set -e
cd "$(dirname "$0")/.."
mkdir -p build/site/sim
clang --target=wasm32 -O2 -ffreestanding -DINS_MONITOR -nostdlib -Wall -Wno-misleading-indentation -Wno-missing-field-initializers \
  -Wl,--no-entry -Wl,-z,stack-size=32768 -o build/insular.wasm src/engine.c src/synth.c src/ui.c src/out.c src/run.c src/save.c src/web.c
cp -r docs/. build/site/
cp build/insular.wasm build/site/
python3 - <<'P'
import base64
w = base64.b64encode(open("build/insular.wasm", "rb").read()).decode()
open("build/site/sim/index.html", "w").write(open("web/sim.html").read().replace("@@WASM@@", w).replace("@@SHELL@@", open("web/shell.js").read()).replace("@@RECORD@@", open("web/record.js").read()))
P
ls -l build/insular.wasm
