from pathlib import Path
import subprocess,json,hashlib
R=Path(__file__).resolve().parent;O=R/'build/rc3-freeze';O.mkdir(exist_ok=True)
core=['src/pattern_model.cc','src/pattern_library.cc','src/pattern_codec.cc','src/pattern_tools.cc','src/block_instruments.cc','src/block_instruments_codec.cc','src/arrangement.cc','src/arrangement_codec.cc','src/arrangement_native_plan.cc','src/arrangement_native_material.cc','src/midi_event.c','src/piano_roll.c','src/synth.c','src/arrange_tempo_map.c','src/arrange_probability.c','src/arrange_ratchet.c','check_rc3_freeze.cc']
checks=[]
for mode,prefix,flags,runner in [('host','',['-fsanitize=undefined','-fno-sanitize-recover=all'],[]),('arm-ubsan','aarch64-linux-gnu-',['-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'],['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808'])]:
 objects=[]
 for source in core:
  obj=O/(mode+'-'+Path(source).name+'.o');objects.append(str(obj));cpp=source.endswith('.cc');subprocess.run([prefix+('g++' if cpp else 'gcc'),'-std=c++17' if cpp else '-std=c11','-O1','-g','-DMPC_PAD_MIDI_RECORDING_TRIAL=1','-Wall','-Wextra','-Werror','-Wno-misleading-indentation',*flags,'-c',source,'-o',str(obj)],cwd=R,check=True)
 target=O/mode;subprocess.run([prefix+'g++',*flags,*objects,'-pthread','-lm','-o',str(target)],cwd=R,check=True);p=subprocess.run([*runner,str(target)],cwd=R,text=True,capture_output=True,timeout=60);(O/(mode+'.log')).write_text(p.stdout+p.stderr);print(p.stdout+p.stderr,flush=True);p.check_returncode();checks.append(mode)
(O/'verification.json').write_text(json.dumps(dict(passed=True,checks=checks,hardware_tested=False,sources_sha256={s:hashlib.sha256((R/s).read_bytes()).hexdigest() for s in core+['check_freeze.cc','src/arrange_freeze.inc','src/pattern_instruments.inc']}),indent=2))
