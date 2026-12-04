from pathlib import Path
import hashlib,json,subprocess
R=Path(__file__).resolve().parent;O=R/'build/arrange-transport';O.mkdir(exist_ok=True,parents=True)
tracked=['src/arrange_transport.h','check_arrange_transport.c',Path(__file__).name]
before={n:hashlib.sha256((R/n).read_bytes()).hexdigest() for n in tracked};checks=[]
for name,cc,flags,runner in [('host','gcc',[],[]),('host-ubsan','gcc',['-fsanitize=undefined','-fno-sanitize-recover=all'],[]),('arm','aarch64-linux-gnu-gcc',[],['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808']),('arm-ubsan','aarch64-linux-gnu-gcc',['-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'],['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808'])]:
 target=O/name;subprocess.run([cc,'-std=c11','-O1','-g','-Wall','-Wextra','-Werror',*flags,'check_arrange_transport.c','-o',str(target)],cwd=R,check=True)
 result=subprocess.run([*runner,str(target)],cwd=R,text=True,capture_output=True,timeout=30);(O/(name+'.log')).write_text(result.stdout+result.stderr);print(result.stdout+result.stderr,flush=True);result.check_returncode();checks.append(name)
assert before=={n:hashlib.sha256((R/n).read_bytes()).hexdigest() for n in tracked}
(O/'verification.json').write_text(json.dumps(dict(passed=True,checks=checks,sources_sha256=before,hardware_tested=False),indent=2)+'\n')
