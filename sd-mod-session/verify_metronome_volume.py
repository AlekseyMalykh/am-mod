"""Card preference and production native UI setter/restore; ARM boundary fixtures."""
from pathlib import Path
import hashlib,json,subprocess
R=Path(__file__).resolve().parent;O=R/'build/metronome-volume';O.mkdir(exist_ok=True)
tracked=['src/music_ui.c','src/music_settings.c','src/music_settings.h','check_headers.c','check_metronome_volume.c',Path(__file__).name]
digest=lambda:{n:hashlib.sha256((R/n).read_bytes()).hexdigest() for n in tracked}
before=digest();checks=[]
for name,flags in [('arm',[]),('arm-ubsan',['-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'])]:
 target=O/name
 subprocess.run(['aarch64-linux-gnu-gcc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-Ibuild','-ffunction-sections','-fdata-sections',*flags,'check_metronome_volume.c','src/music_settings.c','-Wl,--gc-sections','-ldl','-lm','-pthread','-o',str(target)],cwd=R,check=True)
 p=subprocess.run(['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808',str(target)],cwd=R,capture_output=True,text=True,timeout=45)
 (O/(name+'.log')).write_text(p.stdout+p.stderr);print(p.stdout+p.stderr,flush=True);p.check_returncode();checks.append(name)
assert before==digest()
(O/'verification.json').write_text(json.dumps(dict(passed=True,checks=checks,sources_sha256=before,hardware_tested=False),indent=2)+'\n')
