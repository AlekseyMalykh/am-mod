from pathlib import Path
import hashlib,json,os,subprocess
R=Path(__file__).resolve().parent;O=R/'build/arrange-audio-player';O.mkdir(parents=True,exist_ok=True)
c_sources=['src/mixer_buses.c','src/mixer_model.c','src/mixer_meters.c','src/fx_chain.c','src/fx_own.c','src/compressor_dsp.c','src/fx_eq.c']
sources=['src/arrange_timeline_transport.h','src/arrange_tempo_prepared.h','src/arrange_tempo_map.h','src/arrange_audio_player.cc','src/arrange_tempo_prepared.c','src/arrange_tempo_map.c','src/arrange_audio_player.h','src/arrange_audio_window.h','src/arrange_audio_asset.h','check_arrange_audio_player.cc',*c_sources];sources+=['src/arrange_audio_render_file.inc','src/arrange_audio_render_file.h','src/arrange_audio_prepare.inc']
before={f:hashlib.sha256((R/f).read_bytes()).hexdigest() for f in sources};checks=[]
for name,cc,flags,runner in [('host','g++',[],[]),('host-asan','g++',['-fsanitize=address,undefined','-fno-sanitize-recover=all'],[]),('arm','aarch64-linux-gnu-g++',[],['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808']),('arm-ubsan','aarch64-linux-gnu-g++',['-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'],['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808'])]:
 binary=O/name;directory=O/(name+'-assets');directory.mkdir(exist_ok=True)
 objects=[]
 for source in c_sources:
  obj=O/(name+'-'+Path(source).name+'.o');objects.append(str(obj));subprocess.run([cc.replace('g++','gcc'),'-std=c11','-O1','-g','-Wall','-Wextra','-Werror',*flags,'-c',source,'-o',str(obj)],cwd=R,check=True)
 subprocess.run([cc,'-std=c++11','-O1','-g','-Wall','-Wextra','-Werror',*flags,'src/arrange_audio_player.cc','src/arrange_tempo_prepared.c','src/arrange_tempo_map.c','check_arrange_audio_player.cc',*objects,'-pthread','-lm','-o',str(binary)],cwd=R,check=True)
 p=subprocess.run([*runner,str(binary),str(directory)],cwd=R,text=True,capture_output=True,timeout=60);(O/(name+'.log')).write_text(p.stdout+p.stderr);print(name,p.stdout+p.stderr,flush=True);p.check_returncode();checks.append(name)
assert before=={f:hashlib.sha256((R/f).read_bytes()).hexdigest() for f in sources}
(O/'verification.json').write_text(json.dumps(dict(passed=True,checks=checks,sources_sha256=before,hardware_tested=False),indent=2))
