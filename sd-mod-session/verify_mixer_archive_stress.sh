#!/bin/bash
# Run verify_mixer_archive.py first for the corresponding object files.
cd "$(dirname "$0")" || exit 1
D=build/safety35
mkdir -p "$D"
set -e
for mode in host host-asan;do
flags=""
if test "$mode" = host-asan;then flags="-fsanitize=address,undefined -fno-sanitize-recover=all";fi
g++ -std=c++11 -O1 -Wall -Wextra -Werror $flags check_mixer_archive_stress.cc build/mixer-archive/$mode-{mixer_model,fx_eq,fx_chain,fx_own,compressor_dsp,mixer_archive}.o -lm -pthread -o $D/archive-$mode
ASAN_OPTIONS=detect_leaks=1 $D/archive-$mode >$D/archive-$mode.log 2>&1
tail -1 $D/archive-$mode.log
done
