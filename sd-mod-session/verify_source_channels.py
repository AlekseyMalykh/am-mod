"""Stage 1 source DSP/controller checks, host + ARM + sanitizers. No device."""
from pathlib import Path
import hashlib,json,os,subprocess
R=Path(__file__).resolve().parent
O=R/'build/source-channels';O.mkdir(parents=True,exist_ok=True)
tracked=['src/source_channel.h','src/source_channel.c','src/mixer_control.c','src/mixer_view.h','src/mixer_view.c','src/phone_native.c','src/rear_native.cc','src/mixer_live.c','src/synth.c','check_source_channel.c','check_source_control.c','check_source_view.c','check_source_native.cc','check_source_synth.c',Path(__file__).name]
sha=lambda f:hashlib.sha256((R/f).read_bytes()).hexdigest()
before={f:sha(f) for f in tracked};checks=[]
controller=['src/mixer_control.c','src/phone_input.c','src/mixer_model.c','src/fx_catalog.c','src/fx_chain.c','src/fx_own.c','src/compressor_dsp.c','src/fx_eq.c']
painter=['src/mixer_view.c','src/mixer_buses.c','src/mixer_model.c','src/mixer_meters.c','src/fx_chain.c','src/fx_own.c','src/compressor_dsp.c','src/fx_eq.c','src/fx_catalog.c','src/compressor_animation.c']
sysroot=os.environ.get('MPC_QEMU_SYSROOT','/home/user/mpc-rootfs-user-20260808')
for mode,compiler,flags,runner in [('host','gcc',[],[]),('host-asan','gcc',['-fsanitize=address,undefined','-fno-sanitize-recover=all'],[]),('arm','aarch64-linux-gnu-gcc',['-mbranch-protection=standard'],['qemu-aarch64','-L',sysroot]),('arm-ubsan','aarch64-linux-gnu-gcc',['-mbranch-protection=standard','-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'],['qemu-aarch64','-L',sysroot])]:
 common=['-O1','-g','-Wall','-Wextra','-Werror','-ffunction-sections','-fdata-sections','-DMPC_MULTI_INPUT_STAGE1=1',*flags]
 for name,test,extra in [('dsp','check_source_channel.c',[]),('control','check_source_control.c',controller),('view','check_source_view.c',painter),('synth','check_source_synth.c',[]) ,('native','check_source_native.cc',[])]:
  binary=O/(name+'-'+mode)
  if name=='native':
   obj=O/('source-channel-'+mode+'.o');subprocess.run([compiler,'-std=c11',*common,'-c','src/source_channel.c','-o',str(obj)],cwd=R,check=True)
   command=[compiler.replace('gcc','g++'),'-std=c++11',*common,'-DMPC_MIXER_LIVE=1',test,str(obj)]
  else:command=[compiler,'-std=c11',*common,test,'src/source_channel.c',*extra]
  subprocess.run([*command,'-Wl,--gc-sections','-lm','-pthread','-o',str(binary)],cwd=R,check=True)
  p=subprocess.run([*runner,str(binary),*([str(O)] if name=='view' else [])],cwd=R,text=True,capture_output=True,timeout=45)
  (O/(binary.name+'.log')).write_text(p.stdout+p.stderr);print(binary.name+': '+p.stdout+p.stderr,flush=True);p.check_returncode();assert 'PASS' in p.stdout;checks.append(binary.name)
assert before=={f:sha(f) for f in tracked}
(O/'verification.json').write_text(json.dumps(dict(passed=True,checks=checks,sources_sha256=before,hardware_tested=False,card_written=False),indent=2)+'\n')
