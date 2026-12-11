"""Seq Shift+K1 pass-through, Shift+K3 colour and native metronome volume UI. No card writes."""
from pathlib import Path
import os,subprocess,json,hashlib
R=Path(__file__).resolve().parent;O=R/'build/seq-bars-metro';O.mkdir(exist_ok=True)
sources=['src/music_ui.c','src/music_ui.h','src/music_settings.c','src/music_settings.h','src/phone_input.c','src/pad_eq.c','src/pad_eq_native.c','src/fx_eq.c','src/step_abi.S','check_pad_eq_ui.c','check_pad_eq_native.c','check_fx_native.c','check_header_toggle.S','build/pad_lighting_project.h','build/tab_screens.h',Path(__file__).name]
digest=lambda:{n:hashlib.sha256((R/n).read_bytes()).hexdigest() for n in sources};before=digest();checks=[]
for name,extra in [('arm',[]),('arm-ubsan',['-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'])]:
    target=O/name
    subprocess.run(['aarch64-linux-gnu-gcc','-O1','-g','-std=c11','-Wall','-Wextra','-Werror','-I.','-Ibuild','-Isrc','-mbranch-protection=standard','-DMPC_PAD_EQ=1','-DSEQ_COLOUR_ONLY=1',*extra,'check_pad_eq_ui.c','check_header_toggle.S','src/step_abi.S','src/music_ui.c','src/phone_input.c','src/pad_eq.c','src/pad_eq_native.c','src/music_settings.c','src/fx_eq.c','-lstdc++','-pthread','-ldl','-lm','-o',str(target)],cwd=R,check=True)
    p=subprocess.run(['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808',str(target),os.environ['MPC_STOCK_APP'],str(O/(name+'-draw.txt'))],cwd=R,capture_output=True,text=True,timeout=60)
    (O/(name+'.log')).write_text(p.stdout+p.stderr);print(p.stdout+p.stderr,flush=True);p.check_returncode();checks.append(name)
assert before==digest()
(O/'verification.json').write_text(json.dumps(dict(passed=True,checks=checks,sources_sha256=before,hardware_tested=False,card_written=False,native_float_property_executed=True,metronome_dsp_setter_fixture=True,bars_passthrough=True,colour_shift_k3=True),indent=2)+'\n')
