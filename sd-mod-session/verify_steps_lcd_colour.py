"""Current production Steps palette + LCD painter checks; no device writes."""
from pathlib import Path
import subprocess,json,hashlib
R=Path(__file__).resolve().parent;O=R/'build/steps-lcd-colour';O.mkdir(exist_ok=True)
sources=['src/step_native.c','src/step_native.h','src/music_settings.c','src/music_settings.h','src/pad_palette.h','src/step_abi.S','src/sample_playing.h','src/mixer_sample_feedback.h','check_pad_colour_steps.c',Path(__file__).name]
digest=lambda:{n:hashlib.sha256((R/n).read_bytes()).hexdigest() for n in sources}
before=digest();checks=[]
for name,extra in [('arm',[]),('arm-ubsan',['-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'])]:
    target=O/name
    subprocess.run(['aarch64-linux-gnu-gcc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-Ibuild','-ffunction-sections','-fdata-sections',*extra,'check_pad_colour_steps.c','src/music_settings.c','src/step_abi.S','-Wl,--gc-sections','-pthread','-ldl','-lm','-o',str(target)],cwd=R,check=True)
    p=subprocess.run(['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808',str(target)],cwd=R,capture_output=True,text=True,timeout=30)
    (O/(name+'.log')).write_text(p.stdout+p.stderr);print(p.stdout+p.stderr,flush=True);p.check_returncode();checks.append(name)
assert before==digest()
(O/'verification.json').write_text(json.dumps(dict(passed=True,checks=checks,sources_sha256=before,hardware_tested=False,card_written=False,lcd_fill_stable=True,physical_cursor_preserved=True),indent=2)+'\n')
