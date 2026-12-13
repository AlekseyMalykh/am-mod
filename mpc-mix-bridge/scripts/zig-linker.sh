#!/bin/sh
set -eu
exec python3 - "$@" <<'PY'
import os, sys
# RK3566 uses Cortex-A55; Zig does not accept rustc's Cortex-A53 workaround flag.
args = [a for a in sys.argv[1:] if a not in ('-Wl,--fix-cortex-a53-843419', '-Wl,-O1')]
os.execvp('zig', ['zig', 'cc', '-target', 'aarch64-linux-gnu.2.39', *args])
PY
