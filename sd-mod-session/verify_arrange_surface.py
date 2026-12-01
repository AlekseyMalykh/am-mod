from pathlib import Path
import hashlib,json,os,subprocess
R=Path(__file__).resolve().parent;O=R/'build/arrange-surface';O.mkdir(parents=True,exist_ok=True)
sources=['check_arrange_surface.c','src/phone_native.c','src/song_ui.h','src/sample_record_ui.h',Path(__file__).name]
hashes={s:hashlib.sha256((R/s).read_bytes()).hexdigest() for s in sources};checks=[]
for name,flags in [('arm',[]),('arm-ubsan',['-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'])]:
 target=O/name
 subprocess.run(['aarch64-linux-gnu-gcc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-Ibuild','-ffunction-sections','-fdata-sections',*flags,'check_arrange_surface.c','-Wl,--gc-sections','-ldl','-lm','-pthread','-o',str(target)],cwd=R,check=True)
 p=subprocess.run(['qemu-aarch64','-L',os.environ.get('MPC_QEMU_SYSROOT','/home/user/mpc-rootfs-user-20260808'),str(target)],cwd=R,text=True,capture_output=True,timeout=30)
 (O/(name+'.log')).write_text(p.stdout+p.stderr);print(p.stdout+p.stderr,flush=True);p.check_returncode();assert 'PASS Arrange surface:' in p.stdout and 'PASS retained Arrange entry:' in p.stdout;checks.append(name)
assert hashes=={s:hashlib.sha256((R/s).read_bytes()).hexdigest() for s in sources}
(O/'verification.json').write_text(json.dumps(dict(passed=True,checks=checks,sources_sha256=hashes,hardware_tested=False),indent=2)+'\n')
