"""Source EQ signal/spectrum checks with the real DSP and FFT."""
from pathlib import Path
import hashlib,json,os,subprocess
R=Path(__file__).resolve().parent;O=R/'build/source-spectrum';O.mkdir(parents=True,exist_ok=True)
sources=['check_source_spectrum.c','src/source_channel.c','src/source_mixer.c','src/mixer_buses.c','src/mixer_model.c','src/mixer_meters.c','src/fx_chain.c','src/fx_own.c','src/compressor_dsp.c','src/fx_eq.c']
tracked=sources+['src/source_channel.h','src/source_mixer.h','src/mixer_buses.h','src/spectrum_plot.h',Path(__file__).name];sha=lambda f:hashlib.sha256((R/f).read_bytes()).hexdigest();before={f:sha(f) for f in tracked};checks=[]
for mode,cc,flags,run in [('host','gcc',[],[]),('host-asan','gcc',['-fsanitize=address,undefined','-fno-sanitize-recover=all'],[]),('arm','aarch64-linux-gnu-gcc',['-mbranch-protection=standard'],['qemu-aarch64','-L',os.environ.get('MPC_QEMU_SYSROOT','/home/user/mpc-rootfs-user-20260808')]),('arm-ubsan','aarch64-linux-gnu-gcc',['-mbranch-protection=standard','-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'],['qemu-aarch64','-L',os.environ.get('MPC_QEMU_SYSROOT','/home/user/mpc-rootfs-user-20260808')])]:
 binary=O/mode;subprocess.run([cc,'-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-DMPC_MULTI_INPUT_STAGE1=1','-DMPC_MULTI_INPUT_STAGE2=1',*flags,*sources,'-lm','-pthread','-o',str(binary)],cwd=R,check=True)
 p=subprocess.run([*run,str(binary)],cwd=R,text=True,capture_output=True,timeout=45);(O/(mode+'.log')).write_text(p.stdout+p.stderr);print(mode+': '+p.stdout+p.stderr,flush=True);p.check_returncode();assert 'PASS' in p.stdout;checks.append(mode)
assert before=={f:sha(f) for f in tracked};(O/'verification.json').write_text(json.dumps(dict(passed=True,checks=checks,sources_sha256=before,hardware_tested=False,real_eq_and_fft=True),indent=2)+'\n')
