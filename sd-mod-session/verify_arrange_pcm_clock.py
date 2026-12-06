"""Sample-clock continuity and real native Mixer routing; no card writes."""
from pathlib import Path
import hashlib,json,os,subprocess
R=Path(__file__).resolve().parent;O=R/'build/arrange-pcm-clock';O.mkdir(parents=True,exist_ok=True)
stock=Path(os.environ['MPC_STOCK_APP']);sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
assert sha(stock)=='b6584cba76e416e432ad202509099d34373dc2c3d6a8fb625f5678bf0193b508'
sources=['check_arrange_audio_live.c','src/source_channel.c','src/source_mixer.c','src/mixer_route_native.c','src/mixer_buses.c','src/mixer_model.c','src/mixer_meters.c','src/fx_chain.c','src/fx_own.c','src/compressor_dsp.c','src/fx_eq.c','src/pad_eq.c','src/pad_eq_native.c','src/music_settings.c','src/mixer_live.c','src/mixer_live_native.c']
tracked=sources+['src/arrange_pcm_clock.h','check_arrange_pcm_clock.c','check_source_native2.c','check_mixer_live_native.c','check_mixer_route_dsp.c','check_mixer_route_native.c','check_fx_native.c','src/mixer_live.h',Path(__file__).name]
tracked+=['src/audio_render_budget.h'];before={f:sha(R/f) for f in tracked};checks=[]
root=os.environ.get('MPC_QEMU_SYSROOT','/home/user/mpc-rootfs-user-20260808')
for name,cc,flags,runner in [('host','gcc',[],[]),('host-sanitize','gcc',['-fsanitize=address,undefined','-fno-sanitize-recover=all'],[]),('arm','aarch64-linux-gnu-gcc',[],['qemu-aarch64','-L',root]),('arm-ubsan','aarch64-linux-gnu-gcc',['-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'],['qemu-aarch64','-L',root])]:
 binary=O/name
 subprocess.run([cc,'-std=c11','-O1','-g','-Wall','-Wextra','-Werror',*flags,'check_arrange_pcm_clock.c','-lm','-o',str(binary)],cwd=R,check=True)
 p=subprocess.run([*runner,str(binary)],text=True,capture_output=True,timeout=30);print(name,p.stdout+p.stderr,flush=True);p.check_returncode();checks.append(name)
for name,flags in [('native',[]),('native-ubsan',['-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'])]:
 binary=O/name
 subprocess.run(['aarch64-linux-gnu-gcc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-DMPC_MULTI_INPUT_STAGE1=1','-DMPC_MULTI_INPUT_STAGE2=1','-DMPC_ARRANGE_PCM_TRIAL=1',*flags,*sources,'-Wl,--wrap=malloc,--wrap=calloc,--wrap=realloc,--wrap=free,--wrap=mixer_live_native_position','-ldl','-lm','-o',str(binary)],cwd=R,check=True)
 p=subprocess.run(['qemu-aarch64','-L',root,str(binary),str(stock)],cwd=R,text=True,capture_output=True,timeout=45);(O/(name+'.log')).write_text(p.stdout+p.stderr);print(name,p.stdout+p.stderr,flush=True);p.check_returncode();assert 'PASS actual native Mixer -> Arrange clock bridge' in p.stdout;checks.append(name)
assert before=={f:sha(R/f) for f in tracked}
(O/'verification.json').write_text(json.dumps(dict(passed=True,checks=checks,sources_sha256=before,hardware_tested=False,native_playhead_fixture=True),indent=2)+'\n')
