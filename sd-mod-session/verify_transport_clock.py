"""Execute real stock ARM clock/playing-sequence getters in the Steps fixture."""
from pathlib import Path
import argparse,hashlib,json,os,subprocess
R=Path(__file__).resolve().parent;O=R/'build/transport-clock';O.mkdir(parents=True,exist_ok=True)
p=argparse.ArgumentParser();p.add_argument('--stock',required=True,type=Path);a=p.parse_args()
assert hashlib.sha256(a.stock.read_bytes()).hexdigest()=='b6584cba76e416e432ad202509099d34373dc2c3d6a8fb625f5678bf0193b508'
sources=['check_transport_clock.c','check_steps.c','src/step_native.c','src/step_native.h','src/music_settings.c','src/piano_roll.c','src/seq_mutes.c','src/seq_mutes.h','check_steps_support.cc','check_steps_support.S','src/step_abi.S','src/step_exceptions.cc','src/step_mute.cc',Path(__file__).name]
sources+=['src/arrange_midi_take.h','src/arrange_midi_ui.inc','src/arrange_transport.h','src/arrange_transport_native.inc','src/arrangement_timing.h']
sources+=['check_arrange_native_boundaries.inc','check_arrange_transport_native.S','src/piano_roll_transport.inc']
digest=lambda:{s:hashlib.sha256((R/s).read_bytes()).hexdigest() for s in sources}
before=digest();checks=[];(O/'verification.json').unlink(missing_ok=True)
for name,extra in [('arm',[]),('arm-ubsan',['-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'])]:
    flags=['-O1','-g','-Wall','-Wextra','-Werror','-Ibuild','-ffunction-sections','-fdata-sections',*extra];objects=[]
    for s in ['check_steps_support.cc','src/step_exceptions.cc','src/step_mute.cc']:
        obj=O/(name+'-'+Path(s).stem+'.o');objects.append(str(obj));subprocess.run(['aarch64-linux-gnu-g++','-std=c++11',*flags,'-c',s,'-o',str(obj)],cwd=R,check=True)
    target=O/name
    subprocess.run(['aarch64-linux-gnu-gcc','-std=c11',*flags,'check_transport_clock.c','src/piano_roll.c','src/seq_mutes.c','check_steps_support.S','check_arrange_transport_native.S','src/step_abi.S',*objects,'-Wl,--gc-sections','-lstdc++','-ldl','-lm','-pthread','-o',str(target)],cwd=R,check=True)
    q=subprocess.run(['qemu-aarch64','-L',os.environ.get('MPC_QEMU_SYSROOT','/home/user/mpc-rootfs-user-20260808'),str(target),str(a.stock)],cwd=R,text=True,capture_output=True,timeout=90)
    (O/(name+'.log')).write_text(q.stdout+q.stderr);print(q.stdout+q.stderr,flush=True);q.check_returncode();assert 'PASS actual ARM' in q.stdout;checks.append(name)
assert before==digest()
(O/'verification.json').write_text(json.dumps(dict(passed=True,checks=checks,sources_sha256=before,hardware_tested=False,playing_source='native 2113e40 access: Engine+448 -> player+c0 -> Sequence+480',next_sequence_getter_excluded='0x2114020',real_clock_getter='0x2113b10',native_selection_is_separate=True),indent=2)+'\n')
