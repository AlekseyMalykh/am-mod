"""ARM native event/container tests; GUI, preview receiver and command dispatch are fixtures. No SD writes."""
from pathlib import Path
import hashlib,json,os,subprocess
R=Path(__file__).resolve().parent;O=R/'build/step-bars';O.mkdir(exist_ok=True)
sources=['src/step_native.c','src/step_native.h','src/music_ui.c','src/music_ui.h','src/music_settings.c','src/music_settings.h','check_step_bars.c','check_steps.c','check_steps_support.cc','check_steps_support.S','src/step_abi.S','src/step_exceptions.cc','src/step_mute.cc','src/piano_roll.c',Path(__file__).name]
digest=lambda:{s:hashlib.sha256((R/s).read_bytes()).hexdigest() for s in sources}
before=digest();checks=[]
for mode,extra in [('arm',[]),('arm-ubsan',['-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'])]:
    flags=['-O1','-g','-Wall','-Wextra','-Werror','-Ibuild','-ffunction-sections','-fdata-sections',*extra]
    objects=[]
    for source in ['check_steps_support.cc','src/step_exceptions.cc','src/step_mute.cc','src/piano_roll.c','check_step_bars.c']:
        cpp=source.endswith('.cc');obj=O/(mode+'-'+Path(source).name+'.o');objects.append(str(obj))
        subprocess.run(['aarch64-linux-gnu-g++' if cpp else 'aarch64-linux-gnu-gcc','-std=c++17' if cpp else '-std=c11',*flags,'-c',source,'-o',str(obj)],cwd=R,check=True)
    target=O/mode
    subprocess.run(['aarch64-linux-gnu-g++',*extra,*objects,'check_steps_support.S','src/step_abi.S','-Wl,--gc-sections','-pthread','-ldl','-lm','-o',str(target)],cwd=R,check=True)
    p=subprocess.run(['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808',str(target),os.environ['MPC_STOCK_APP']],cwd=R,capture_output=True,text=True,timeout=60)
    (O/(mode+'.log')).write_text(p.stdout+p.stderr);print(p.stdout+p.stderr,flush=True);p.check_returncode();checks.append(mode)
assert before==digest()
proof=json.loads((R/'build/r32e13/compile-verification.json').read_text())
subprocess.run(['aarch64-linux-gnu-gcc',*proof['compiler_flags'],'-c','src/step_native.c','-o',str(O/'production-step-native.o')],cwd=R,check=True)
subprocess.run(['aarch64-linux-gnu-gcc',*proof['compiler_flags'],'-c','src/music_ui.c','-o',str(O/'production-music-ui.o')],cwd=R,check=True)
checks.append('production-flags-compile')
(O/'verification.json').write_text(json.dumps(dict(passed=True,checks=checks,sources_sha256=before,hardware_tested=False,card_written=False,command_dispatch_fixture=True),indent=2)+'\n')
