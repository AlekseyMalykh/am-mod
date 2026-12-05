from pathlib import Path
import hashlib,json,os,subprocess
R=Path(__file__).resolve().parent;O=R/'build/performance-repeat';O.mkdir(exist_ok=True)
files=['src/performance_repeat.h','src/arrange_midi_take.h','src/step_native.h','check_performance_repeat.c','verify_performance_repeat.py'];before={f:hashlib.sha256((R/f).read_bytes()).hexdigest() for f in files};checks=[]
for name,cc,flags,runner in [('host','gcc',[],[]),('asan','gcc',['-fsanitize=address,undefined','-fno-sanitize-recover=all'],[]),('arm','aarch64-linux-gnu-gcc',[],['qemu-aarch64','-L',os.environ.get('MPC_QEMU_SYSROOT','/home/user/mpc-rootfs-user-20260808')]),('arm-ubsan','aarch64-linux-gnu-gcc',['-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'],['qemu-aarch64','-L',os.environ.get('MPC_QEMU_SYSROOT','/home/user/mpc-rootfs-user-20260808')])]:
 target=O/name;subprocess.run([cc,'-std=c11','-O1','-g','-Wall','-Wextra','-Werror',*flags,'check_performance_repeat.c','-o',str(target)],cwd=R,check=True);p=subprocess.run([*runner,str(target)],cwd=R,capture_output=True,text=True,timeout=30);(O/(name+'.log')).write_text(p.stdout+p.stderr);print(p.stdout+p.stderr,flush=True);p.check_returncode();checks.append(name)
assert before=={f:hashlib.sha256((R/f).read_bytes()).hexdigest() for f in files}
(O/'verification.json').write_text(json.dumps(dict(passed=True,sources_sha256=before,checks=checks,hardware_tested=False),indent=2)+'\n')
