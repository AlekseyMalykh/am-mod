from pathlib import Path
import argparse,hashlib,json,subprocess
R=Path(__file__).resolve().parent;O=R/'build/arrange-metronome';O.mkdir(exist_ok=True,parents=True)
p=argparse.ArgumentParser();p.add_argument('--stock',required=True);a=p.parse_args()
tracked=['src/voice_guard.c','src/voice_guard.h','src/record_count_in.h','src/arrange_metronome_native.h','check_arrange_metronome.c','check_fx_native.c',Path(__file__).name]
before={n:hashlib.sha256((R/n).read_bytes()).hexdigest() for n in tracked};checks=[]
assert hashlib.sha256(Path(a.stock).read_bytes()).hexdigest()=='b6584cba76e416e432ad202509099d34373dc2c3d6a8fb625f5678bf0193b508'
for name,flags in [('arm',[]),('arm-ubsan',['-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'])]:
 target=O/name
 subprocess.run(['aarch64-linux-gnu-gcc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror',*flags,'check_arrange_metronome.c','-pthread','-ldl','-lm','-o',str(target)],cwd=R,check=True)
 result=subprocess.run(['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808',str(target),a.stock],cwd=R,text=True,capture_output=True,timeout=45)
 (O/(name+'.log')).write_text(result.stdout+result.stderr);print(result.stdout+result.stderr,flush=True);result.check_returncode();checks.append(name)
assert before=={n:hashlib.sha256((R/n).read_bytes()).hexdigest() for n in tracked}
(O/'verification.json').write_text(json.dumps(dict(passed=True,checks=checks,sources_sha256=before,hardware_tested=False),indent=2)+'\n')
