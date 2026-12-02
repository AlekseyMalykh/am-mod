"""Four original DSP processors: response, tails, RT lifetime and Mixer metering."""
from pathlib import Path
import hashlib,json,subprocess
R=Path(__file__).resolve().parent;O=R/'build/advanced-fx';O.mkdir(parents=True,exist_ok=True)
core=['src/fx_own.c','src/fx_catalog.c','src/fx_chain.c','src/fx_eq.c','src/compressor_dsp.c','src/mixer_buses.c','src/mixer_model.c','src/mixer_meters.c']
tracked=core+['check_advanced_fx.c','check_advanced_view.c','src/fx_advanced.h','src/fx_advanced.inc','src/fx_advanced_visual.inc','src/fx_own.h','src/fx_layout.inc','src/fx_chain.h','src/mixer_buses.h','src/mixer_view.c','src/input_fx.cc','src/fx_visual.inc','src/spectrum_trace.h','src/spectrum_plot.h','src/compressor_animation.c',Path(__file__).name]
digest=lambda:{s:hashlib.sha256((R/s).read_bytes()).hexdigest() for s in tracked}
before=digest();checks=[]
for name,cc,flags,runner in [('host','gcc',[],[]),('host-asan','gcc',['-fsanitize=address,undefined','-fno-sanitize-recover=all'],[]),('arm','aarch64-linux-gnu-gcc',['-mbranch-protection=standard'],['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808']),('arm-ubsan','aarch64-linux-gnu-gcc',['-mbranch-protection=standard','-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'],['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808'])]:
 target=O/name
 subprocess.run([cc,'-std=c11','-O2','-g','-Wall','-Wextra','-Werror',*flags,'check_advanced_fx.c',*core,'-Wl,--wrap=malloc,--wrap=calloc,--wrap=realloc,--wrap=free','-lm','-pthread','-o',str(target)],cwd=R,check=True)
 p=subprocess.run([*runner,str(target)],cwd=R,text=True,capture_output=True,timeout=120)
 (O/(name+'.log')).write_text(p.stdout+p.stderr);print(name+': '+p.stdout+p.stderr,flush=True);p.check_returncode();checks.append(name)
 view=O/(name+'-view');pictures=O/(name+'-screens');pictures.mkdir(exist_ok=True)
 subprocess.run([cc,'-std=c11','-O1','-g','-Wall','-Wextra','-Werror',*flags,'check_advanced_view.c',*core,'src/mixer_view.c','src/compressor_animation.c','-lm','-pthread','-o',str(view)],cwd=R,check=True)
 p=subprocess.run([*runner,str(view),str(pictures)],cwd=R,text=True,capture_output=True,timeout=60)
 (O/(name+'-view.log')).write_text(p.stdout+p.stderr);print(name+'-view: '+p.stdout+p.stderr,flush=True);p.check_returncode();checks.append(name+'-view')
assert before==digest()
(O/'verification.json').write_text(json.dumps(dict(passed=True,checks=checks,sources_sha256=before,hardware_tested=False,real_dsp=True,rt_allocation_checked=True,monitor_packet_checked=True),indent=2)+'\n')
