from pathlib import Path
import hashlib,json,os,subprocess
R=Path(__file__).resolve().parent;O=R/'build/sample-record-stock-switch';O.mkdir(parents=True,exist_ok=True)
stock=Path(os.environ['MPC_STOCK_APP']);sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest();assert sha(stock)=='b6584cba76e416e432ad202509099d34373dc2c3d6a8fb625f5678bf0193b508'
sources=['check_sample_record_stock_switch.c','check_fx_native.c',Path(__file__).name];before={s:sha(R/s) for s in sources};checks=[]
for mode,flags in [('arm',[]),('arm-ubsan',['-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'])]:
 binary=O/mode;subprocess.run(['aarch64-linux-gnu-gcc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-mbranch-protection=standard',*flags,'check_sample_record_stock_switch.c','-ldl','-lm','-o',str(binary)],cwd=R,check=True)
 p=subprocess.run(['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808',str(binary),str(stock)],cwd=R,text=True,capture_output=True,timeout=45);(O/(mode+'.log')).write_text(p.stdout+p.stderr);print(p.stdout+p.stderr,flush=True);p.check_returncode();assert 'PASS stock Sample Record pad transition:' in p.stdout and 'PASS stock Sample Record entry:' in p.stdout;checks.append(mode)
assert before=={s:sha(R/s) for s in sources};(O/'verification.json').write_text(json.dumps(dict(passed=True,checks=checks,sources_sha256=before,stock_sha256=sha(stock),hardware_tested=False),indent=2)+'\n')
