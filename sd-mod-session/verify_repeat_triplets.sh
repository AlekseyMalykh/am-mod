set -eu
ulimit -c 0
cd "$(dirname "$0")"
d=build/repeat-triplets
mkdir -p "$d"
for mode in host arm;do
 cc=gcc; run=
 if [ "$mode" = arm ];then cc=aarch64-linux-gnu-gcc; run="qemu-aarch64 -L /home/user/fw14/rootfs";fi
 $cc -Ibuild -O1 -std=c11 -ffunction-sections -fdata-sections -Wl,--gc-sections -DMPC_CHORDS -DMPC_RESAMPLE_TRIAL -DMPC_CHORDS_UI_TEST check_repeat_triplets.c src/{music_ui,chords,chords_ui,music_settings}.c -lm -pthread -o $d/$mode
 $run $d/$mode
 $cc -Ibuild -O1 -std=c11 -ffunction-sections -fdata-sections -Wl,--gc-sections -DMPC_CHORDS -DMPC_RESAMPLE_TRIAL check_repeat_arp_clock.c src/{chords,music_settings}.c -lm -pthread -o $d/clock-$mode
 $run $d/clock-$mode
done
