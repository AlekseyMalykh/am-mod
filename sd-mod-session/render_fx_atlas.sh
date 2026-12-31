#!/bin/bash
set -eu
dest=build/"${1:-fx-atlas}"
mkdir -p "$dest"
g++ -std=c++11 -O2 -c src/sample_live_tuner.cc -o build/tuner.o
sources=$(python3 -c 'import ast;print(" ".join(ast.literal_eval(open("verify_fx_layout.py").read().split("sources=")[1].splitlines()[0])[1:]))')
gcc -DMPC_SAMPLE_LIVE_TUNER=1 -ffunction-sections -fdata-sections -Wl,--gc-sections -std=c11 -O2 -Wall -Wextra -Werror render_fx_atlas.c $sources build/tuner.o -lstdc++ -lm -pthread -o "$dest/atlas"
"$dest/atlas" "$dest" > "$dest/names"
