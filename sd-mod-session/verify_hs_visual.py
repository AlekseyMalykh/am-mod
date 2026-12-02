"""Production HS painter and knob pages with externally supplied ARM binaries."""
from pathlib import Path
import argparse,hashlib,json,subprocess,os
R=Path(__file__).resolve().parent;O=R/'build/hs-visual';O.mkdir(exist_ok=True)
p=argparse.ArgumentParser();p.add_argument('--addon-dir',type=Path,required=True);a=p.parse_args()
core=['src/mixer_view.c','src/mixer_buses.c','src/mixer_model.c','src/mixer_meters.c','src/fx_chain.c','src/fx_own.c','src/compressor_dsp.c','src/fx_eq.c','src/fx_catalog.c','src/compressor_animation.c','src/fx_addon.c']
tracked=core+['check_hs_visual.c','src/fx_visual.inc','src/fx_layout.inc','src/mixer_view.h',Path(__file__).name]
digest=lambda:{s:hashlib.sha256((R/s).read_bytes()).hexdigest() for s in tracked}
before=digest();checks=[]
for name,flags in [('arm',[]),('arm-ubsan',['-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'])]:
 target=O/name
 subprocess.run(['aarch64-linux-gnu-gcc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror',*flags,'check_hs_visual.c',*core,'-ldl','-lm','-pthread','-o',str(target)],cwd=R,check=True)
 run=subprocess.run(['qemu-aarch64','-L',os.environ.get('MPC_QEMU_SYSROOT','/home/user/mpc-rootfs-user-20260808'),str(target),str(a.addon_dir.parent),str(O)],cwd=R,text=True,capture_output=True,timeout=60)
 (O/(name+'.log')).write_text(run.stdout+run.stderr);print(run.stdout+run.stderr,flush=True);run.check_returncode();assert 'PASS HS production visuals:' in run.stdout;checks.append(name)
assert before==digest()
(O/'verification.json').write_text(json.dumps(dict(passed=True,checks=checks,sources_sha256=before,binaries_sha256={s:hashlib.sha256((a.addon_dir/s).read_bytes()).hexdigest() for s in ('addon.so','hs-fx-ladspa.so')},effect_count=16,page_layers=108,hardware_tested=False,graphics='production painter traces with synthetic signal, substitute font for previews'),indent=2)+'\n')
