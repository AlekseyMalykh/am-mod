#!/bin/bash
set -eu
cd "$(dirname "$0")"
D=build/safety35
mkdir -p "$D"
set -e
g++ -O2 -std=c++17 -ffunction-sections -fdata-sections -Wl,--gc-sections check_arrange_engine_stress.cc src/arrange_tempo_{prepared,map}.c -o $D/stress -pthread && stdbuf -oL $D/stress
g++ -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -std=c++17 -ffunction-sections -fdata-sections -Wl,--gc-sections check_arrange_engine_stress.cc src/arrange_tempo_{prepared,map}.c -o $D/stress-asan -pthread && ASAN_OPTIONS=detect_leaks=1 $D/stress-asan
