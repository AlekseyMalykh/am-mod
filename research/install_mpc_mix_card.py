"""Install the verified private candidate alongside existing mods; preserve selection."""
from pathlib import Path,PurePosixPath
import json,hashlib,zipfile,os,shutil,time
R=Path(__file__).resolve().parents[1];O=R/'out/physical-mix1-card-install';O.mkdir(exist_ok=True)
proof=json.loads((R/'out/mix1-ready/verification.json').read_text());assert proof['passed'] and proof['private_network_preserved']
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
package=R/'out/mix1-ready/am-mod-legacy14-mix1-private.zip';assert sha(package)==proof['zip_sha256']
root=Path('D:/').resolve(strict=True);mods=(root/'autorun/mods').resolve(strict=True)
assert mods.is_relative_to(root) and (root/'autorun/sampleboot').is_dir()
module=proof['module'];assert module=='AM-Mod-r32e1-Legacy14-Mix1'
dest=mods/module;staging=root/'.am-mod-install-Mix1-20261213'
assert not dest.exists() and not staging.exists(),'Refusing to overwrite an existing folder'
assert dest.resolve().parent==mods and staging.resolve().parent==root
before=json.loads((O/'before.json').read_text(encoding='utf-8'));assert not before['errors']
# Re-check protected files before the first write to the card.
for rel,f in before['files'].items():
 p=root/rel;st=p.stat();assert st.st_size==f['size'] and st.st_mtime_ns==f['mtime_ns'],rel
 if 'sha256' in f:assert sha(p)==f['sha256'],rel
with zipfile.ZipFile(O/'boot-config-before.zip','x',zipfile.ZIP_DEFLATED) as z:
 for p in (root/'autorun').iterdir():
  if p.is_file():z.write(p,p.relative_to(root).as_posix())
prefix='autorun/mods/'+module+'/'
with zipfile.ZipFile(package) as z:
 assert z.testzip() is None
 assert {n[len(prefix):] for n in z.namelist()}==set(proof['payload_sha256'])
 for n in z.namelist():
  assert n.startswith(prefix)
  rel=PurePosixPath(n[len(prefix):]);assert not rel.is_absolute() and '..' not in rel.parts
 staging.mkdir(mode=0o700)
 for rel,digest in proof['payload_sha256'].items():
  data=z.read(prefix+rel);assert hashlib.sha256(data).hexdigest()==digest
  target=staging.joinpath(*PurePosixPath(rel).parts);assert target.resolve().is_relative_to(staging.resolve())
  target.parent.mkdir(parents=True,exist_ok=True)
  with target.open('xb') as f:f.write(data);f.flush();os.fsync(f.fileno())
 for rel,digest in proof['payload_sha256'].items():assert sha(staging/rel)==digest,rel
 staging.rename(dest)
for rel,digest in proof['payload_sha256'].items():assert sha(dest/rel)==digest,rel
for rel,f in before['files'].items():
 p=root/rel;st=p.stat();assert st.st_size==f['size'] and st.st_mtime_ns==f['mtime_ns'],rel
 if 'sha256' in f:assert sha(p)==f['sha256'],rel
check=dest/'autorun.check';expected=hashlib.sha256((dest/'autorun.json').read_bytes()+(dest/'autorun.sh').read_bytes()+b'f7bed1c9-7e90-4731-9194-c996666b4331').hexdigest();assert check.read_text()==expected
result=dict(passed=True,module=module,path=str(dest),installed=True,package_sha256=proof['zip_sha256'],payload_files=len(proof['payload_sha256']),payload_sha256=proof['payload_sha256'],existing_files_preserved=len(before['files']),existing_code_hashes_preserved=sum('sha256' in f for f in before['files'].values()),boot_selection_unchanged=True,other_mods_unchanged=True,project_data_unchanged=True,hardware_started=False,ios_client_tested=False,free_after=shutil.disk_usage(root).free)
(O/'verification.json').write_text(json.dumps(result,ensure_ascii=False,indent=2),encoding='utf-8')
print('PASS installed',module,'payload files',result['payload_files'],'existing files preserved',result['existing_files_preserved'],'existing hashes preserved',result['existing_code_hashes_preserved'],flush=True)
