"""Test authorized external ARM binaries; never copy their private source into Git."""
from pathlib import Path
import argparse,hashlib,json,subprocess,tempfile,shutil
R=Path(__file__).resolve().parent;O=R/'build/hs-bundle';O.mkdir(exist_ok=True)
p=argparse.ArgumentParser();p.add_argument('--addon-dir',type=Path,required=True);a=p.parse_args()
inputs={n:(a.addon_dir/n).read_bytes() for n in ('addon.so','hs-fx-ladspa.so')}
for n,data in inputs.items():assert data[:6]==b'\x7fELF\x02\x01' and int.from_bytes(data[18:20],'little')==183,n
sources=['src/fx_addon.c','src/fx_catalog.c','src/fx_chain.c','src/fx_own.c','src/fx_eq.c','src/compressor_dsp.c']
tracked=sources+['check_hs_bundle.c','check_fx_addon.c','src/fx_advanced.h','src/fx_advanced.inc','src/fx_own.h','src/fx_layout.inc','src/am_fx_addon.h','src/fx_addon.h','bundle_hs.py',Path(__file__).name]
digest=lambda:{s:hashlib.sha256((R/s).read_bytes()).hexdigest() for s in tracked}
before=digest();checks=[]
with tempfile.TemporaryDirectory(prefix='am-mod-hs-') as tmp:
 directory=Path(tmp);(directory/'hs-fx').mkdir()
 for n,data in inputs.items():(directory/'hs-fx'/n).write_bytes(data)
 for mode,flags in [('arm',[]),('arm-ubsan',['-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'])]:
  binary=O/mode
  subprocess.run(['aarch64-linux-gnu-gcc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-mbranch-protection=standard',*flags,'check_hs_bundle.c',*sources,'-ldl','-lm','-pthread','-o',str(binary)],cwd=R,check=True)
  result=subprocess.run(['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808',str(binary),str(directory)],cwd=R,capture_output=True,text=True,timeout=120)
  (O/(mode+'.log')).write_text(result.stdout+result.stderr);print(result.stdout+result.stderr,flush=True);result.check_returncode();checks.append(mode)
assert before==digest()
(O/'verification.json').write_text(json.dumps(dict(passed=True,effect_count=16,checks=checks,sources_sha256=before,binaries_sha256={n:hashlib.sha256(d).hexdigest() for n,d in inputs.items()},sample_rate=44100,hardware_tested=False,permission_reported_by_project_owner='2026-12-01'),indent=2)+'\n')
