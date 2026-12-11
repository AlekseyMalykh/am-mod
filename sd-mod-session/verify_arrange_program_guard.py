from pathlib import Path
import hashlib,json,subprocess
R=Path(__file__).resolve().parent;O=R/'build/arrange-program-guard';O.mkdir(exist_ok=True)
tracked=['check_arrange_program_guard.c','src/voice_guard.c','src/voice_guard.h','src/record_count_in.h',Path(__file__).name]
digest=lambda:{s:hashlib.sha256((R/s).read_bytes()).hexdigest() for s in tracked}
before=digest();checks=[]
for mode,prefix,flags,runner in [('host-ubsan','',['-fsanitize=undefined','-fno-sanitize-recover=all'],[]),('arm','aarch64-linux-gnu-',[],['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808']),('arm-ubsan','aarch64-linux-gnu-',['-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'],['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808'])]:
 target=O/mode;subprocess.run([prefix+'gcc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-ffunction-sections','-fdata-sections',*flags,'check_arrange_program_guard.c','-Wl,--gc-sections','-pthread','-lm','-o',str(target)],cwd=R,check=True)
 p=subprocess.run([*runner,str(target)],cwd=R,text=True,capture_output=True,timeout=10);(O/(mode+'.log')).write_text(p.stdout+p.stderr);print(p.stdout+p.stderr,flush=True);p.check_returncode();checks.append(mode)
assert before==digest();(O/'verification.json').write_text(json.dumps(dict(passed=True,checks=checks,sources_sha256=before,hardware_tested=False,model_lease=False),indent=2)+'\n')
