#!/bin/bash
# Linux load study. Run separately from builds. Uses up to 12 CPU-bound
# child processes for a short time and changes only their affinity.
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p build/engine5
python3 - <<'PY'
from pathlib import Path
import zipfile,hashlib
with zipfile.ZipFile('../out/atlas4/source-snapshot.zip') as archive:
 data=archive.read('sd-mod-session/src/arrange_audio_player.cc')
Path('build/engine5/before.cc').write_bytes(data)
PY
set -eo pipefail
D=build/engine5
compile(){ g++ -O2 -std=c++17 -Isrc -ffunction-sections -fdata-sections -Wl,--gc-sections check_arrange_engine_stress.cc src/arrange_tempo_{prepared,map}.c -pthread -o $D/$1 "-DPLAYER=\"$2\""; }
compile atlas4 $D/before.cc
compile atlas5 src/arrange_audio_player.cc
for v in atlas4 atlas5;do $D/$v pcm >$D/$v.pcm;done
cmp $D/atlas{4,5}.pcm
for v in atlas4 atlas5;do $D/$v wrap | tee $D/$v.wrap.log;done
for v in atlas4 atlas5;do python3 measure_arrange_load.py $D/$v > $D/$v.log; tail -3 $D/$v.log;done
cp $D/atlas5 $D/control
python3 measure_arrange_load.py $D/control control | tee $D/control.log
set -eo pipefail
D=build/engine5
compile(){ g++ -O2 -std=c++17 -Isrc -ffunction-sections -fdata-sections -Wl,--gc-sections check_arrange_engine_stress.cc src/arrange_tempo_{prepared,map}.c -pthread -o $D/$1 "-DPLAYER=\"$2\""; }
compile edge4 $D/before.cc
compile edge5 src/arrange_audio_player.cc
for v in edge4 edge5;do $D/$v edges | sha256sum | tee $D/$v.sha256;done
cmp $D/edge{4,5}.sha256
$D/edge5 pcm | cmp - $D/atlas5.pcm
echo edges-ok
set -eo pipefail
D=build/engine5
compile(){ aarch64-linux-gnu-g++ -O2 -std=c++17 -Isrc -ffunction-sections -fdata-sections -Wl,--gc-sections check_arrange_engine_stress.cc src/arrange_tempo_{prepared,map}.c -pthread -o $D/$1 "-DPLAYER=\"$2\""; }
compile arm4 $D/before.cc
compile arm5 src/arrange_audio_player.cc
for v in arm4 arm5;do qemu-aarch64 -L /home/user/fw14/rootfs $D/$v pcm >$D/$v.pcm;done
cmp $D/arm{4,5}.pcm
sha256sum $D/{atlas4,atlas5,arm4,arm5}.pcm | tee $D/pcm.sha256

