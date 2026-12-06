from pathlib import Path
import subprocess,hashlib,json,os
R=Path(__file__).resolve().parent;O=R/'build/arrange-audio-cache';O.mkdir(exist_ok=True)
sources=['src/arrange_audio_cache.cc','src/arrange_audio_cache.h','src/arrange_audio_window.h','src/batch_copy.h','src/rear_native.h','src/pattern_tools.h','check_arrange_audio_cache.cc',Path(__file__).name]
sources+=['src/synth_channel.h'];before={s:hashlib.sha256((R/s).read_bytes()).hexdigest() for s in sources};checks=[]
for name,prefix,flags,runner in [('host','',[],[]),('host-asan','',['-fsanitize=address,undefined','-fno-sanitize-recover=all'],[]),('arm','aarch64-linux-gnu-',[],['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808']),('arm-ubsan','aarch64-linux-gnu-',['-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'],['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808'])]:
 target=O/name
 subprocess.run([prefix+'g++','-std=c++11','-O1','-g','-Wall','-Wextra','-Werror',*flags,'src/arrange_audio_cache.cc','check_arrange_audio_cache.cc','-o',str(target)],check=True)
 p=subprocess.run([*runner,str(target)],capture_output=True,text=True);(O/(name+'.log')).write_text(p.stdout+p.stderr);print(name,p.stdout+p.stderr,flush=True);p.check_returncode();checks.append(name)
assert before=={s:hashlib.sha256((R/s).read_bytes()).hexdigest() for s in sources}
(O/'verification.json').write_text(json.dumps(dict(passed=True,checks=checks,sources_sha256=before,hardware_tested=False,native_services='fixtures'),indent=2)+'\n')
