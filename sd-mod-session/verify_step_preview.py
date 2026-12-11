from pathlib import Path
import hashlib,json,os,subprocess
R=Path(__file__).resolve().parent;O=R/'build/step-preview';O.mkdir(exist_ok=True)
sources=['src/piano_roll.c','src/piano_roll.h','src/step_native.c','src/step_native.h','src/music_settings.c','src/music_settings.h','src/piano_roll_transport.inc','src/piano_roll_native.inc','src/workflow_ui.h','check_step_preview.c','check_steps.c','check_steps_support.cc','check_steps_support.S','src/step_abi.S','src/step_exceptions.cc','src/step_mute.cc','check_lighting_preferences.c',Path(__file__).name]
digest=lambda:{s:hashlib.sha256((R/s).read_bytes()).hexdigest() for s in sources};before=digest();checks=[]
for mode,flags in [('arm',[]),('arm-ubsan',['-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'])]:
 objs=[]
 for s in ['check_steps_support.cc','src/step_exceptions.cc','src/step_mute.cc','src/piano_roll.c']:
  obj=O/(mode+'-'+Path(s).name+'.o');objs.append(str(obj));subprocess.run(['aarch64-linux-gnu-gcc' if s.endswith('.c') else 'aarch64-linux-gnu-g++','-std=c11' if s.endswith('.c') else '-std=c++17','-O1','-g','-Wall','-Wextra','-Werror','-ffunction-sections','-fdata-sections',*flags,'-c',s,'-o',str(obj)],cwd=R,check=True)
 obj=O/(mode+'-main.o');objs.append(str(obj));subprocess.run(['aarch64-linux-gnu-gcc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-Ibuild','-ffunction-sections','-fdata-sections',*flags,'-c','check_step_preview.c','-o',str(obj)],cwd=R,check=True)
 target=O/mode;subprocess.run(['aarch64-linux-gnu-g++',*flags,*objs,'check_steps_support.S','src/step_abi.S','-Wl,--gc-sections','-pthread','-ldl','-lm','-o',str(target)],cwd=R,check=True)
 q=['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808'];p=subprocess.run([*q,str(target),os.environ['MPC_STOCK_APP']],cwd=R,capture_output=True,text=True,timeout=60);(O/(mode+'.log')).write_text(p.stdout+p.stderr);print(p.stdout+p.stderr,flush=True);p.check_returncode();checks.append(mode)
 target=O/(mode+'-preferences');subprocess.run(['aarch64-linux-gnu-gcc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror',*flags,'check_lighting_preferences.c','src/music_settings.c','-lm','-o',str(target)],cwd=R,check=True)
 p=subprocess.run([*q,str(target)],cwd=R,capture_output=True,text=True,timeout=30);(O/(mode+'-preferences.log')).write_text(p.stdout+p.stderr);print(p.stdout+p.stderr,flush=True);p.check_returncode();checks.append(mode+'-preferences')
assert before==digest();(O/'verification.json').write_text(json.dumps(dict(passed=True,checks=checks,sources_sha256=before,hardware_tested=False,real_native_events=True,preview_input_fixture=True),indent=2)+'\n')
