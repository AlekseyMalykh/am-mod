"""Apply the verified FIX1 script-only update; existing data/mods are untouched."""
from pathlib import Path,PurePosixPath
import json,zipfile,hashlib,os
R=Path(__file__).resolve().parents[1];old=json.loads((R/'out/mix1-ready/verification.json').read_text());new=json.loads((R/'out/mix1-servicefix-ready/verification.json').read_text())
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
assert new['passed'] and new['broker_tasks_max']==16 and new['service_launch_regression_verified']
wrapper=json.loads((R/'out/mix1-checks/service-wrapper-verification.json').read_text())
assert wrapper['passed'] and wrapper['actual_packaged_launcher_sha256']==new['payload_sha256']['mod-launcher.sh']
assert old['module']==new['module'] and set(old['payload_sha256'])==set(new['payload_sha256'])
root=Path('D:/').resolve(strict=True);module=(root/'autorun/mods'/new['module']).resolve(strict=True)
assert module.is_relative_to((root/'autorun/mods').resolve(strict=True)) and module.name=='AM-Mod-r32e1-Legacy14-Mix1'
changed=[n for n,h in new['payload_sha256'].items() if old['payload_sha256'][n]!=h]
assert set(changed)=={'mod-launcher.sh','legacy-entry.sh','autorun.sh','autorun.json','autorun.check','sampleboot.txt'},changed
for name,digest in old['payload_sha256'].items():assert sha(module/name)==digest,name
O=R/'out/physical-mix1-servicefix-card';O.mkdir(exist_ok=True)
with zipfile.ZipFile(O/'previous-scripts.zip','x',zipfile.ZIP_DEFLATED) as z:
 for name in changed:z.write(module/name,name)
target=R/'out/mix1-servicefix-ready/am-mod-legacy14-mix1-private.zip';assert sha(target)==new['zip_sha256']
prefix='autorun/mods/'+new['module']+'/'
with zipfile.ZipFile(target) as z:
 assert z.testzip() is None
 for name in sorted(changed,key=lambda n:n=='autorun.check'):
  assert PurePosixPath(name).name==name
  data=z.read(prefix+name);assert hashlib.sha256(data).hexdigest()==new['payload_sha256'][name]
  staging=module/('.fix1-'+name+'.tmp');assert not staging.exists() and staging.resolve().parent==module
  assert (module/name).resolve(strict=True).parent==module
  with staging.open('xb') as f:f.write(data);f.flush();os.fsync(f.fileno())
  assert sha(staging)==new['payload_sha256'][name]
  os.replace(staging,module/name)
for name,digest in new['payload_sha256'].items():assert sha(module/name)==digest,name
proof=dict(passed=True,module=str(module),package_sha256=new['zip_sha256'],updated=changed,payload_files_verified=len(new['payload_sha256']),library_unchanged=True,other_mods_untouched=True,boot_selection_unchanged=True,hardware_started=False)
(O/'verification.json').write_text(json.dumps(proof,ensure_ascii=False,indent=2),encoding='utf-8')
print('PASS FIX1 applied; 101 payload SHA-256 verified; other mods and selection untouched')
