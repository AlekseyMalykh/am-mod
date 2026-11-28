from pathlib import Path
import os,subprocess,hashlib,json
R=Path(__file__).resolve().parent;O=R/'build/command-rtti';O.mkdir(exist_ok=True)
stock=Path(os.environ['MPC_STOCK_APP']);assert hashlib.sha256(stock.read_bytes()).hexdigest()=='b6584cba76e416e432ad202509099d34373dc2c3d6a8fb625f5678bf0193b508'
sources=['src/native_command_table.h','src/rear_native.cc','src/pad_resample_history.cc','src/batch_copy.cc','check_native_command_table.cc','check_command_rtti.c','check_fx_native.c',Path(__file__).name]
before={s:hashlib.sha256((R/s).read_bytes()).hexdigest() for s in sources};checks=[]
for mode,flags in [('arm',[]),('arm-ubsan',['-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'])]:
 obj=O/(mode+'.o');subprocess.run(['aarch64-linux-gnu-g++','-std=c++11','-O1','-g','-Wall','-Wextra','-Werror',*flags,'-c','check_native_command_table.cc','-o',str(obj)],check=True)
 binary=O/mode;subprocess.run(['aarch64-linux-gnu-gcc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-ffunction-sections','-fdata-sections','-Wl,--gc-sections',*flags,'check_command_rtti.c',str(obj),'-lstdc++','-ldl','-lm','-lpthread','-o',str(binary)],check=True)
 p=subprocess.run(['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808',str(binary),str(stock)],capture_output=True,text=True,timeout=45);(O/(mode+'.log')).write_text(p.stdout+p.stderr);print(p.stdout+p.stderr,flush=True);p.check_returncode();checks.append(mode)
assert before=={s:hashlib.sha256((R/s).read_bytes()).hexdigest() for s in sources}
(O/'verification.json').write_text(json.dumps(dict(passed=True,checks=checks,sources_sha256=before,old_crash_reproduced=True,hardware_tested=False),indent=2)+'\n')
