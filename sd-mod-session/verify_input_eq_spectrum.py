"""Reproduce quiet guitar on Rear R in the existing Input FX EQ analyser."""
from pathlib import Path
import hashlib,json,os,subprocess
R=Path(__file__).resolve().parent;O=R/'build/input-eq-spectrum';O.mkdir(parents=True,exist_ok=True)
core=['src/mixer_model.c','src/fx_chain.c','src/fx_own.c','src/compressor_dsp.c','src/fx_eq.c']
tracked=core+['check_input_eq_spectrum.cc','check_input_fx.cc','src/input_fx.cc','src/mixer_buses.h','src/spectrum_plot.h','src/rear_native.cc','src/rear_audio.cc',Path(__file__).name]
tracked += ['src/fx_advanced.h','src/fx_advanced.inc','src/fx_advanced_visual.inc','src/fx_own.h','src/mixer_buses.h']
sha=lambda f:hashlib.sha256((R/f).read_bytes()).hexdigest();before={f:sha(f) for f in tracked};checks=[]
for mode,cc,cpp,flags,run in [('host','gcc','g++',[],[]),('host-asan','gcc','g++',['-fsanitize=address,undefined','-fno-sanitize-recover=all'],[]),('arm','aarch64-linux-gnu-gcc','aarch64-linux-gnu-g++',['-mbranch-protection=standard'],['qemu-aarch64','-L',os.environ.get('MPC_QEMU_SYSROOT','/home/user/mpc-rootfs-user-20260808')]),('arm-ubsan','aarch64-linux-gnu-gcc','aarch64-linux-gnu-g++',['-mbranch-protection=standard','-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'],['qemu-aarch64','-L',os.environ.get('MPC_QEMU_SYSROOT','/home/user/mpc-rootfs-user-20260808')])]:
 flags=['-O1','-g','-Wall','-Wextra','-Werror','-ffunction-sections','-fdata-sections',*flags];objects=[]
 for f in core:
  obj=O/(Path(f).stem+'-'+mode+'.o');subprocess.run([cc,'-std=c11',*flags,'-c',f,'-o',str(obj)],cwd=R,check=True);objects.append(str(obj))
 binary=O/mode;subprocess.run([cpp,'-std=c++11',*flags,'check_input_eq_spectrum.cc','src/rear_audio.cc',*objects,'-Wl,--gc-sections,--wrap=malloc,--wrap=calloc,--wrap=realloc,--wrap=free','-lm','-pthread','-o',str(binary)],cwd=R,check=True)
 p=subprocess.run([*run,str(binary)],cwd=R,text=True,capture_output=True,timeout=45);(O/(mode+'.log')).write_text(p.stdout+p.stderr);print(mode+': '+p.stdout+p.stderr,flush=True);p.check_returncode();assert p.stdout.count('PASS')==6;checks.append(mode)
assert before=={f:sha(f) for f in tracked};(O/'verification.json').write_text(json.dumps(dict(passed=True,checks=checks,sources_sha256=before,rear_right_only=True,quiet_level_dbfs=-46,block_sizes=[64,73,128,256,512],hardware_tested=False),indent=2)+'\n')
