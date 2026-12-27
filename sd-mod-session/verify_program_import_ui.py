from pathlib import Path
import hashlib,json,subprocess
R=Path(__file__).resolve().parent;O=R/'build/program-import-ui';O.mkdir(exist_ok=True)
tracked=['check_program_import_ui.c','src/program_import_ui.inc','src/program_import.h',Path(__file__).name];sha=lambda n:hashlib.sha256((R/n).read_bytes()).hexdigest();before={n:sha(n) for n in tracked};checks=[]
for mode,cc,flags,runner in [('host','gcc',[],[]),('host-asan','gcc',['-fsanitize=address,undefined','-fno-sanitize-recover=all'],[]),('arm','aarch64-linux-gnu-gcc',[],['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808']),('arm-ubsan','aarch64-linux-gnu-gcc',['-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'],['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808'])]:
 binary=O/mode;subprocess.run([cc,'-std=c11','-O1','-g','-Wall','-Wextra','-Werror',*flags,'check_program_import_ui.c','-o',str(binary)],cwd=R,check=True)
 p=subprocess.run([*runner,str(binary)],capture_output=True,text=True,timeout=30);(O/(mode+'.log')).write_text(p.stdout+p.stderr);print(mode,p.stdout,p.stderr,flush=True);p.check_returncode();checks.append(mode)
assert before=={n:sha(n) for n in tracked}
(O/'verification.json').write_text(json.dumps(dict(passed=True,checks=checks,sources_sha256=before,hardware_tested=False),indent=2)+'\n')
