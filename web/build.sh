#!/bin/sh
# clang and wasm-ld (LLVM 16 or later); makes web/insula.html from web/page.html
set -e; cd "$(dirname "$0")/.."; mkdir -p build
clang --target=wasm32 -O2 -ffreestanding -DINS_MONITOR -nostdlib -Wall -Wextra -Wno-misleading-indentation -Wno-missing-field-initializers -Wl,--no-entry -Wl,-z,stack-size=32768 -o build/insula.wasm src/engine.c src/synth.c src/ui.c src/out.c src/run.c src/web.c
python3 - <<'P'
import base64,os
w=base64.b64encode(open('build/insula.wasm','rb').read()).decode()
if os.path.exists('web/page.html'): open("web/insula.html",'w').write(open('web/page.html').read().replace('@@WASM@@',w))
P
ls -l build/insula.wasm
