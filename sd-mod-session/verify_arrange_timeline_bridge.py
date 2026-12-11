from pathlib import Path
import hashlib,json,subprocess
R=Path(__file__).resolve().parent;O=R/'build/arrange-timeline-bridge';O.mkdir(exist_ok=True)
sources=['check_arrange_timeline_bridge.c','src/arrange_timeline_bridge.c','src/arrange_timeline_transport.c','src/arrange_tempo_prepared.c','src/arrange_tempo_map.c','src/arrange_event_clock.c','src/arrange_event_gate.c']
tracked=sources+[s.replace('.c','.h') for s in sources[1:]]+[Path(__file__).name]
digest=lambda:{s:hashlib.sha256((R/s).read_bytes()).hexdigest() for s in tracked}
before=digest();checks=[]
for mode,compiler,flags,runner in [
 ('host','gcc',['-fsanitize=undefined','-fno-sanitize-recover=all'],[]),
 ('arm','aarch64-linux-gnu-gcc',[],['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808']),
 ('arm-ubsan','aarch64-linux-gnu-gcc',['-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'],['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808'])]:
 target=O/mode
 subprocess.run([compiler,'-std=c11','-O1','-g','-Wall','-Wextra','-Werror',*flags,*sources,'-lm','-o',str(target)],cwd=R,check=True)
 p=subprocess.run([*runner,str(target)],cwd=R,text=True,capture_output=True,timeout=60)
 (O/(mode+'.log')).write_text(p.stdout+p.stderr);print(p.stdout+p.stderr,flush=True);p.check_returncode();checks.append(mode)
assert before==digest()
(O/'verification.json').write_text(json.dumps(dict(passed=True,checks=checks,sources_sha256=before,hardware_tested=False,native_dispatch=False),indent=2)+'\n')
