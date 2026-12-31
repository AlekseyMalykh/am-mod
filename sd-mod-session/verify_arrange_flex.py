"""Deterministic master Flex routing and PCM-owned transport contract."""
from pathlib import Path
import hashlib,json,subprocess
r=Path(__file__).resolve().parent;o=r/'build/arrange-flex';o.mkdir(parents=True,exist_ok=True)
sources=['check_arrange_flex.c','src/arrange_timeline_transport.c','src/arrange_tempo_prepared.c','src/arrange_tempo_map.c']
tracked=sources+['src/arrange_flex_position.h','src/arrange_flex_native.inc','src/arrange_playback_live.cc','src/arrange_playback_live.h','src/mixer_live.c','src/mixer_live_native.c',Path(__file__).name]
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
before={n:sha(r/n) for n in tracked};checks=[]
for name,cc,flags in [('host','gcc',[]),('asan','gcc',['-fsanitize=address,undefined','-fno-sanitize-recover=all']),('arm','aarch64-linux-gnu-gcc',[]),('ubsan','aarch64-linux-gnu-gcc',['-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'])]:
 binary=o/name
 subprocess.run([cc,'-std=c11','-O1','-g','-Wall','-Wextra','-Werror',*flags,*sources,'-lm','-o',str(binary)],cwd=r,check=True)
 command=[str(binary)] if cc=='gcc' else ['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808',str(binary)]
 p=subprocess.run(command,cwd=r,capture_output=True,text=True,timeout=30);(o/(name+'.log')).write_text(p.stdout+p.stderr);print(p.stdout+p.stderr,flush=True);p.check_returncode();checks.append(name)
assert before=={n:sha(r/n) for n in tracked}
(o/'verification.json').write_text(json.dumps(dict(passed=True,checks=checks,sources_sha256=before,hardware_tested=False),indent=2)+'\n')
