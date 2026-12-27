"""Real Synth PCM equivalence and bounded idle-DSP regressions; no SD writes."""
from pathlib import Path
import hashlib,json,re,subprocess
R=Path(__file__).resolve().parent;O=R/'build/core4-opt1';O.mkdir(exist_ok=True)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
baseline=O/'before-synth.c'
assert baseline.exists(), 'Capture the unmodified production synth.c before this optimization'
reference=baseline.read_bytes()
aliases=['-D'+n+'=old_'+n for n in sorted(set(re.findall(rb'\b(am_synth_\w+)\s*\(',reference))) for n in [n.decode()]]
tracked=['src/synth.c','src/synth.h','src/synth_tracks.c','src/synth_tracks.h','check_synth_idle.c','check_synth_mod_cache.c','check_synth_idle_external.cc','src/external_plugin.cc','src/external_plugin.h',Path(__file__).name]
before={n:sha(R/n) for n in tracked};reference_sha=sha(baseline);checks=[]
for mode,prefix,flags,runner in [('host','',[],[]),('host-asan','',['-fsanitize=address,undefined','-fno-sanitize-recover=all'],[]),('arm','aarch64-linux-gnu-',[],['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808']),('arm-ubsan','aarch64-linux-gnu-',['-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'],['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808'])]:
 common=[prefix+'gcc','-std=c11','-D_POSIX_C_SOURCE=200809L','-DMPC_PAD_MIDI_RECORDING_TRIAL=1','-O2','-g','-Wall','-Wextra','-Werror','-Isrc',*flags]
 old=O/(mode+'-before.o');subprocess.run([*common,*aliases,'-c',str(baseline),'-o',str(old)],cwd=R,check=True)
 for case,inputs in [('idle',['check_synth_idle.c','src/synth.c','src/synth_tracks.c']),('pcm',['check_synth_mod_cache.c','src/synth.c',str(old)])]:
  binary=O/(mode+'-'+case)
  subprocess.run([*common,*inputs,'-lm','-pthread','-o',str(binary)],cwd=R,check=True)
  args=['--bench'] if mode=='host' and case=='pcm' else []
  result=subprocess.run([*runner,str(binary),*args],cwd=R,capture_output=True,text=True,timeout=120)
  (O/(mode+'-'+case+'.log')).write_text(result.stdout+result.stderr);print(mode,case,result.stdout+result.stderr,flush=True);result.check_returncode();checks.append(mode+'-'+case)
plugin=R.parent.parent/'r34-rc3-device-fixes/out/r34-rc3/full-ui/test-card/VST2 Plugins/Braids/braids.so'
for mode,flags in [('arm-plugin',[]),('arm-ubsan-plugin',['-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'])]:
 objects=[]
 for source in ['src/synth.c','src/synth_tracks.c','src/external_plugin.cc','check_synth_idle_external.cc']:
  cpp=source.endswith('.cc');obj=O/(mode+'-'+Path(source).name+'.o');objects.append(str(obj))
  subprocess.run(['aarch64-linux-gnu-g++' if cpp else 'aarch64-linux-gnu-gcc','-std=c++11' if cpp else '-std=c11','-D_POSIX_C_SOURCE=200809L','-DMPC_PAD_MIDI_RECORDING_TRIAL=1','-O2','-g','-Wall','-Wextra','-Werror','-Wno-misleading-indentation',*flags,'-c',source,'-o',str(obj)],cwd=R,check=True)
 binary=O/mode;subprocess.run(['aarch64-linux-gnu-g++',*flags,*objects,'-ldl','-pthread','-lm','-o',str(binary)],cwd=R,check=True)
 result=subprocess.run(['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808',str(binary),str(plugin)],cwd=R,capture_output=True,text=True,timeout=120)
 (O/(mode+'.log')).write_text(result.stdout+result.stderr);print(mode,result.stdout+result.stderr,flush=True);result.check_returncode();checks.append(mode)
assert before=={n:sha(R/n) for n in tracked} and reference_sha==sha(baseline)
(O/'verification.json').write_text(json.dumps(dict(passed=True,checks=checks,sources_sha256=before,baseline_synth_sha256=reference_sha,hardware_tested=False,full_plugin_tested=False,real_plugin_instance_tested=True,plugin_sha256=sha(plugin),plugin_dsp_sha256=sha(plugin.parent/"module/dsp.so")),indent=2)+'\n')
