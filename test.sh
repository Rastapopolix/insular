#!/bin/sh
# the map, the outputs and the clock alone, then the whole firmware on the PC (Linux: gcc, clang, Python with Pillow)
set -e
cd "$(dirname "$0")"; mkdir -p build
gcc -g -w -Isrc -fsanitize=address,undefined tests/test.c src/engine.c src/synth.c src/ui.c src/out.c src/run.c src/save.c src/link.c -o build/t -lm
./build/t
python3 tools/screens.py > /dev/null                    # (the QR code is read back from these)
python3 tests/about_qr_test.py
python3 tests/app_host.py tests/app_test.c build/app_test
./build/app_test
python3 tools/cheatsheet.py --check
