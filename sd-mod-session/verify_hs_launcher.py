"""Exercise only the bundled-add-on launcher block in isolated temporary folders."""
from pathlib import Path
import argparse,hashlib,json,os,subprocess,tempfile,zipfile
from bundle_hs import bundle
from patch_launcher_addons import BLOCK
R=Path(__file__).resolve().parent;O=R/'build/hs-launcher';O.mkdir(exist_ok=True)
p=argparse.ArgumentParser();p.add_argument('--base',type=Path,required=True);p.add_argument('--addon-dir',type=Path,required=True);a=p.parse_args()
proof=json.loads((R/'build/hs-bundle/verification.json').read_text())
with zipfile.ZipFile(a.base) as z:original=z.read('autorun/mod-launcher.sh')
files={};launcher=bundle(files,original,a.addon_dir,proof)
before,_,after=original.partition(BLOCK);block=launcher[len(before)+len(BLOCK):len(launcher)-len(after)]
assert block.startswith(b'# AM_FX_HS_BUNDLED')
checks=[]
for scenario in ('bundled','old-external','external-selected','global-disabled','module-disabled','tampered','absent'):
 with tempfile.TemporaryDirectory(prefix='am-mod-hs-launcher-') as tmp:
  root=Path(tmp);sd=root/'sd';module=root/'module';ram=root/'ram'
  for d in (sd,module,ram):d.mkdir()
  for n,data in files.items():(module/n).write_bytes(data)
  external=ram/'addons/hs-fx'
  if scenario in ('old-external','external-selected'):
   external.mkdir(parents=True);(external/'addon.so').write_bytes(b'old addon');(external/'hs-fx-ladspa.so').write_bytes(b'old DSP')
  if scenario=='external-selected':(module/'hs.external').touch()
  if scenario=='module-disabled':(module/'hs.disabled').touch()
  if scenario=='global-disabled':
   d=sd/'AmMod/Addons/hs-fx';d.mkdir(parents=True);(d/'disabled').touch()
  if scenario=='tampered':(module/'hs-addon.so').write_bytes(b'wrong input')
  if scenario=='absent':(module/'hs-addon.so').unlink()
  script=b'set -eu\nhash(){ sha256sum "$1" | cut -d " " -f 1; }\nlog(){ printf "%s\\n" "$*"; }\n'+block
  run=subprocess.run(['sh'],input=script,capture_output=True,env={**os.environ,'SD':str(sd),'DIR':str(module),'R':str(ram)},check=True)
  if scenario in ('bundled','old-external'):
   assert (external/'addon.so').read_bytes()==files['hs-addon.so']
   assert (external/'hs-fx-ladspa.so').read_bytes()==files['hs-fx-ladspa.so']
   assert b'FX_ADDON_BUNDLED' in run.stdout
  elif scenario=='external-selected':assert (external/'addon.so').read_bytes()==b'old addon'
  else:assert not external.exists()
  if scenario=='tampered':assert b'HASH_MISMATCH' in run.stdout
  checks.append(scenario)
sources=['bundle_hs.py','patch_launcher_addons.py',Path(__file__).name]
(O/'verification.json').write_text(json.dumps(dict(passed=True,checks=checks,sources_sha256={s:hashlib.sha256((R/s).read_bytes()).hexdigest() for s in sources},binaries_sha256=proof['binaries_sha256'],hardware_tested=False),indent=2)+'\n')
print('PASS HS launcher: bundled/old/external/disabled/tampered/absent; exact RAM copies without SD replacement')
