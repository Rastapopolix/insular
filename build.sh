#!/bin/sh
# The FM-1 package, with Tessera's platform at the commit Soft Wax 1.1 uses: tessera/build/insular*.fwsc.
#   JIELI_TOOLCHAIN (default ~/.jieli/toolchain) and AC79_SDK (default ~/fw-AC79_AIoT_SDK), as for Tessera and Soft Wax
set -e
cd "$(dirname "$0")"
TESSERA=53e1035ab2e68e2853a67690be1d9325b9318ccb
export JIELI_TOOLCHAIN="${JIELI_TOOLCHAIN:-$HOME/.jieli/toolchain}"
export AC79_SDK="${AC79_SDK:-$HOME/fw-AC79_AIoT_SDK}"
[ -e tessera ] || { git clone https://github.com/Rastapopolix/tessera.git tessera; git -C tessera checkout -q "$TESSERA"; }
[ -x "$JIELI_TOOLCHAIN/pi32v2/bin/clang" ] || { echo "build.sh: no toolchain in $JIELI_TOOLCHAIN (tessera/tools/get_toolchain.sh)"; exit 1; }
[ -f "$AC79_SDK/cpu/wl82/tools/uboot.boot" ] || { echo "build.sh: no JieLi AC79 SDK in $AC79_SDK"; exit 1; }
exec python3 tessera/tools/build.py --app . "$@"
