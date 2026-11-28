from pathlib import Path
import hashlib,json,os,subprocess
R=Path(__file__).resolve().parent;O=R/'build/pad-commit-group';O.mkdir(parents=True,exist_ok=True)
tracked=['check_pad_commit_group.c','src/pad_commit_group.h','src/pad_resample_commit.h','src/rear_native.cc',Path(__file__).name];sha=lambda f:hashlib.sha256((R/f).read_bytes()).hexdigest();before={f:sha(f) for f in tracked};checks=[]
for mode,cc,flags,run in [('host','gcc',[],[]),('host-asan','gcc',['-fsanitize=address,undefined','-fno-sanitize-recover=all'],[]),('arm','aarch64-linux-gnu-gcc',['-mbranch-protection=standard'],['qemu-aarch64','-L',os.environ.get('MPC_QEMU_SYSROOT','/home/user/mpc-rootfs-user-20260808')]),('arm-ubsan','aarch64-linux-gnu-gcc',['-mbranch-protection=standard','-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'],['qemu-aarch64','-L',os.environ.get('MPC_QEMU_SYSROOT','/home/user/mpc-rootfs-user-20260808')])]:
 binary=O/mode;subprocess.run([cc,'-std=c11','-O1','-g','-Wall','-Wextra','-Werror',*flags,'check_pad_commit_group.c','-o',str(binary)],cwd=R,check=True)
 p=subprocess.run([*run,str(binary)],cwd=R,text=True,capture_output=True,timeout=45);(O/(mode+'.log')).write_text(p.stdout+p.stderr);print(mode+': '+p.stdout+p.stderr,flush=True);p.check_returncode();checks.append(mode)
assert before=={f:sha(f) for f in tracked};(O/'verification.json').write_text(json.dumps(dict(passed=True,checks=checks,sources_sha256=before,hardware_tested=False,pad_commit_operations_fixture=True),indent=2)+'\n')
