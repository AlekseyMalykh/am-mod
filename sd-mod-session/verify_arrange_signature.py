from pathlib import Path
import os,subprocess,hashlib,json
R=Path(__file__).resolve().parent;O=R/'build/arrange-signature';O.mkdir(parents=True,exist_ok=True)
stock=Path(os.environ['MPC_STOCK_APP']);assert hashlib.sha256(stock.read_bytes()).hexdigest()=='b6584cba76e416e432ad202509099d34373dc2c3d6a8fb625f5678bf0193b508'
checks=[]
for mode,flags in [('arm',[]),('arm-ubsan',['-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'])]:
 binary=O/mode
 subprocess.run(['aarch64-linux-gnu-gcc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-ffunction-sections','-fdata-sections','-Wl,--gc-sections','-Ibuild',*flags,'check_arrange_signature.c','-ldl','-lm','-lpthread','-o',str(binary)],cwd=R,check=True)
 p=subprocess.run(['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808',str(binary),str(stock)],cwd=R,text=True,capture_output=True,timeout=30);print(p.stdout+p.stderr,flush=True);p.check_returncode();checks.append(mode)
tracked=['src/step_native.c','check_arrange_signature.c','check_fx_native.c','src/arrangement_timing.h',Path(__file__).name]
(O/'verification.json').write_text(json.dumps(dict(passed=True,checks=checks,sources_sha256={s:hashlib.sha256((R/s).read_bytes()).hexdigest() for s in tracked},hardware_tested=False),indent=2)+'\n')
