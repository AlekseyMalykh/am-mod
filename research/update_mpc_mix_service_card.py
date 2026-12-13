"""Apply FIX2 over exact FIX1, backing up changes and verifying protected files."""
from pathlib import Path,PurePosixPath
import json,zipfile,hashlib,os
R=Path(__file__).resolve().parents[1];old=json.loads((R/'out/mix1-servicefix-ready/verification.json').read_text());new=json.loads((R/'out/mix2-ready/verification.json').read_text())
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
assert new['passed'] and new['broker_tasks_max']==16 and new['service_launch_regression_verified']
wrapper=json.loads((R/'out/mix2-checks/service-wrapper-verification.json').read_text())
assert wrapper['passed'] and wrapper['actual_packaged_launcher_sha256']==new['payload_sha256']['mod-launcher.sh']
assert old['module']==new['module'] and set(old['payload_sha256'])==set(new['payload_sha256'])
root=Path('D:/').resolve(strict=True);module=(root/'autorun/mods'/new['module']).resolve(strict=True)
assert module.is_relative_to((root/'autorun/mods').resolve(strict=True)) and module.name=='AM-Mod-r32e1-Legacy14-Mix1'
changed=[n for n,h in new['payload_sha256'].items() if old['payload_sha256'][n]!=h]
assert set(changed)=={'mod-launcher.sh','legacy-entry.sh','autorun.sh','autorun.json','autorun.check','sampleboot.txt','phone-input.so','mpc-mix-bridge.so','mpc-mix-broker','usb-mode.sh','legacy14-preflight.sh'},changed
for name,digest in old['payload_sha256'].items():assert sha(module/name)==digest,name
O=R/'out/physical-mix2-card';O.mkdir(exist_ok=True)
protected={}
for p in root.rglob('*'):
 if not p.is_file() or p.is_relative_to(module):continue
 st=p.stat();entry=dict(size=st.st_size,mtime_ns=st.st_mtime_ns)
 if p.suffix.lower() not in ('.wav','.aif','.aiff','.mp3','.flac','.mp4','.mov','.png','.jpg','.jpeg'):
  entry['sha256']=sha(p)
 protected[p.relative_to(root).as_posix()]=entry
(O/'protected-before.json').write_text(json.dumps(protected,ensure_ascii=False,indent=2),encoding='utf-8')
network=json.loads((R/'out/mix2-checks/usb-network-verification.json').read_text());assert network['passed'] and network['usb_ipv4'] and network['dhcp_offer']
with zipfile.ZipFile(O/'previous-scripts.zip','x',zipfile.ZIP_DEFLATED) as z:
 for name in changed:z.write(module/name,name)
target=R/'out/mix2-ready/am-mod-legacy14-mix1-private.zip';assert sha(target)==new['zip_sha256']
prefix='autorun/mods/'+new['module']+'/'
with zipfile.ZipFile(target) as z:
 assert z.testzip() is None
 for name in sorted(changed,key=lambda n:n=='autorun.check'):
  assert PurePosixPath(name).name==name
  data=z.read(prefix+name);assert hashlib.sha256(data).hexdigest()==new['payload_sha256'][name]
  staging=module/('.fix2-'+name+'.tmp');assert not staging.exists() and staging.resolve().parent==module
  assert (module/name).resolve(strict=True).parent==module
  with staging.open('xb') as f:f.write(data);f.flush();os.fsync(f.fileno())
  assert sha(staging)==new['payload_sha256'][name]
  os.replace(staging,module/name)
for name,digest in new['payload_sha256'].items():assert sha(module/name)==digest,name
for rel,entry in protected.items():
 p=root/rel;st=p.stat();assert st.st_size==entry['size'] and st.st_mtime_ns==entry['mtime_ns'],rel
 if 'sha256' in entry:assert sha(p)==entry['sha256'],rel
proof=dict(passed=True,module=str(module),package_sha256=new['zip_sha256'],updated=changed,payload_files_verified=len(new['payload_sha256']),protected_files_verified=len(protected),protected_hashes_verified=sum('sha256' in e for e in protected.values()),media_checked_by_size_mtime=True,other_mods_untouched=True,boot_selection_unchanged=True,hardware_started=False)
(O/'verification.json').write_text(json.dumps(proof,ensure_ascii=False,indent=2),encoding='utf-8')
print('PASS FIX2 applied; 101 payload SHA-256 verified; protected files:',len(protected))
