"""Compare the actual previous/current host helpers; no plugin files are edited."""
from pathlib import Path
import hashlib,json,re,subprocess
R=Path(__file__).resolve().parent;O=R/'build/host-opt2';O.mkdir(exist_ok=True)
names=['src/arrange_audio_player.cc','src/external_plugin_runtime.cc','src/external_plugin.cc','src/synth.c','src/synth_tracks.c','check_host_opt2_audio.cc','check_host_opt2_values.cc',Path(__file__).name]
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
snapshot={n:sha(R/n) for n in names};checks=[];bench={}
for mode,prefix,flags,runner in [('host','',[],[]),('host-asan','',['-fsanitize=address,undefined','-fno-sanitize-recover=all'],[]),('arm','aarch64-linux-gnu-',[],['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808']),('arm-ubsan','aarch64-linux-gnu-',['-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'],['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808'])]:
 common=[prefix+'g++','-std=c++17','-O2','-g','-Wall','-Wextra','-Werror','-Wno-misleading-indentation','-ffunction-sections','-fdata-sections','-I.','-Isrc',*flags]
 values_objects=[]
 for name in ['external_plugin.cc','external_plugin_skin.cc','external_plugin_catalog.cc','external_plugin_wire.cc']:
  obj=O/(mode+'-'+name+'.o');subprocess.run([*common,'-c','src/'+name,'-o',str(obj)],cwd=R,check=True);values_objects.append(str(obj))
 pcm=[]
 for case in ['audio','values']:
  for version in ['before','after']:
   macro,source=('HOST_AUDIO_SOURCE','arrange_audio_player.cc') if case=='audio' else ('HOST_RUNTIME_SOURCE','external_plugin_runtime.cc')
   source=('build/host-opt2/before/' if version=='before' else 'src/')+source
   binary=O/(mode+'-'+case+'-'+version)
   extra=['src/arrange_tempo_prepared.c','src/arrange_tempo_map.c'] if case=='audio' else values_objects
   command=[*common,'-D'+macro+'="'+source+'"','check_host_opt2_'+case+'.cc',*extra,'-Wl,--gc-sections','-pthread','-ldl','-lm','-o',str(binary)]
   result=subprocess.run(command,cwd=R,capture_output=True,text=True);(O/(binary.name+'-compile.log')).write_text(result.stdout+result.stderr);result.check_returncode()
   result=subprocess.run([*runner,str(binary),*(['--bench'] if mode=='host' else [])],cwd=R,capture_output=True,text=True,timeout=120)
   (O/(binary.name+'.log')).write_text(result.stdout+result.stderr);print(binary.name,result.stdout+result.stderr,flush=True);result.check_returncode();assert 'PASS ' in result.stdout
   checks.append(binary.name)
   if case=='audio':pcm.append(re.search(r'^PCM ([a-f0-9]+)$',result.stdout,re.M)[1])
   if mode=='host':bench[case+'-'+version]=int(re.search(r'^BENCH ([0-9]+)',result.stdout,re.M)[1])
 assert len(pcm)==2 and pcm[0]==pcm[1],(mode,pcm)
assert snapshot=={n:sha(R/n) for n in names}
(O/'verification.json').write_text(json.dumps(dict(passed=True,sources_sha256=snapshot,checks=checks,host_benchmark_ns=bench,hardware_tested=False,scope='Actual host parameter preparation and Arrange normalization; varied callback sizes and row stride; before/after PCM digest equality. No claim about total MPC load.'),indent=2)+'\n')
