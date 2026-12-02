"""Independent Synth contexts, existing DSP comparison and route ownership."""
from pathlib import Path
import hashlib,json,os,re,shutil,subprocess
R=Path(__file__).resolve().parent;O=R/'build/synth-tracks';O.mkdir(exist_ok=True)
GIT=shutil.which('git.exe') or shutil.which('git')
reference=subprocess.check_output([GIT,'show','r32c:sd-mod-session/src/synth.c'],cwd=R)
(O/'legacy.c').write_bytes(reference)
aliases=['-D'+n+'=old_'+n for n in sorted(set(re.findall(rb'\b(am_synth_\w+)\s*\(',reference))) for n in [n.decode()]]
tracked=['src/synth.c','src/synth.h','src/synth_sequence.c','src/synth_sequence.h','src/synth_tracks.c','src/synth_tracks.h','src/synth_values.h','check_synth_tracks.c','verify_synth_tracks.py']
mixer_core=['src/mixer_buses.c','src/mixer_model.c','src/mixer_meters.c','src/fx_chain.c','src/fx_own.c','src/compressor_dsp.c','src/fx_eq.c']
tracked+=mixer_core+['src/mixer_buses.h','src/mixer_model.h','src/mixer_meters.h','src/fx_chain.h','src/fx_own.h','src/fx_advanced.h','src/fx_advanced.inc','src/fx_amp_models.inc']
before={f:hashlib.sha256((R/f).read_bytes()).hexdigest() for f in tracked};checks=[]
for name,prefix,flags,runner in [('host','',[],[]),('host-asan','',['-fsanitize=address,undefined','-fno-sanitize-recover=all'],[]),('arm','aarch64-linux-gnu-',[],['qemu-aarch64','-L',os.environ.get('MPC_QEMU_SYSROOT','/home/user/mpc-rootfs-user-20260808')]),('arm-ubsan','aarch64-linux-gnu-',['-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'],['qemu-aarch64','-L',os.environ.get('MPC_QEMU_SYSROOT','/home/user/mpc-rootfs-user-20260808')])]:
 objects=[]
 for source in [str(O/'legacy.c'),'src/synth.c','src/synth_tracks.c','src/synth_sequence.c','check_synth_tracks.c',*mixer_core]:
  obj=O/(name+'-'+Path(source).name+'.o');objects.append(str(obj));extra=aliases if source.endswith('/legacy.c') else []
  subprocess.run([prefix+'gcc','-std=c11','-D_POSIX_C_SOURCE=200809L','-DMPC_PAD_MIDI_RECORDING_TRIAL=1','-O1','-Wall','-Wextra','-Werror','-Isrc',*flags,*extra,'-c',source,'-o',str(obj)],cwd=R,check=True)
 target=O/name;subprocess.run([prefix+'gcc',*flags,*objects,'-lm','-pthread','-o',str(target)],cwd=R,check=True)
 p=subprocess.run([*runner,str(target)],cwd=R,capture_output=True,text=True,timeout=60);(O/(name+'.log')).write_text(p.stdout+p.stderr);print(name,p.stdout+p.stderr,flush=True);p.check_returncode();assert 'PASS independent Synths:' in p.stdout;checks.append(name)
assert before=={f:hashlib.sha256((R/f).read_bytes()).hexdigest() for f in tracked}
(O/'verification.json').write_text(json.dumps(dict(passed=True,sources_sha256=before,checks=checks,legacy_reference_tag='r32c',legacy_reference_sha256=hashlib.sha256(reference).hexdigest(),hardware_tested=False),indent=2)+'\n')
