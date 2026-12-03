from pathlib import Path
import subprocess,hashlib,json
r=Path(__file__).resolve().parent;o=r/'build/arrange-audio-clock';o.mkdir(parents=True,exist_ok=True)
files=['src/arrange_audio_clock.h','src/mixer_stems.c','src/mixer_live.c','src/mixer_live.h','src/arrange_audio_player.h','check_arrange_audio_clock.c'];files+=['src/arrange_pcm_clock.h'];before={f:hashlib.sha256((r/f).read_bytes()).hexdigest() for f in files};checks=[]
for mode,cc,flags,runner in [('host','gcc',[],[]),('host-asan','gcc',['-fsanitize=address,undefined','-fno-sanitize-recover=all'],[]),('arm','aarch64-linux-gnu-gcc',[],['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808']),('arm-ubsan','aarch64-linux-gnu-gcc',['-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'],['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808'])]:
 binary=o/mode;subprocess.run([cc,'-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-ffunction-sections','-fdata-sections','-Wl,--gc-sections',*flags,'check_arrange_audio_clock.c','-lm','-o',str(binary)],cwd=r,check=True)
 p=subprocess.run([*runner,str(binary)],text=True,capture_output=True,timeout=30);print(mode,p.stdout+p.stderr,flush=True);p.check_returncode();checks.append(mode)
assert before=={f:hashlib.sha256((r/f).read_bytes()).hexdigest() for f in files};(o/'verification.json').write_text(json.dumps(dict(passed=True,checks=checks,sources_sha256=before,hardware_tested=False),indent=2))
