"""Install EXPORT1 alongside accepted FIX3; preserve boot selection and data."""
from pathlib import Path,PurePosixPath
import hashlib,json,os,shutil,zipfile
R=Path(__file__).resolve().parents[1];O=R/'out/physical-export1-card';O.mkdir(exist_ok=True)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
proof=json.loads((R/'out/export1-ready/verification.json').read_text(encoding='utf-8'))
assert proof['passed'] and proof['mix_fix3_network_and_bridge_preserved']
package=R/'out/export1-ready/am-mod-legacy14-export1-private.zip';assert sha(package)==proof['zip_sha256']
build=json.loads((R/'out/r32e1-export1/verification.json').read_text(encoding='utf-8'))
assert build['passed'] and build['library_sha256']==proof['library_sha256']
for path,key in [(R/'out/export1-checks/verification.json','checks_sha256'),(R/'sd-mod-session/build/arrangement-ui/verification.json','arrange_checks_sha256')]:assert sha(path)==proof[key]
root=Path('D:/').resolve(strict=True);mods=(root/'autorun/mods').resolve(strict=True)
assert mods.is_relative_to(root) and (root/'autorun/sampleboot').is_dir()
module=proof['module'];assert module=='AM-Mod-r32e1-Legacy14-Export1'
dest=mods/module;staging=root/'.am-mod-install-Export1-20261213'
assert dest.resolve().parent==mods and staging.resolve().parent==root
assert not dest.exists() and not staging.exists(),'Refusing existing candidate/staging'
assert shutil.disk_usage(root).free>sum(info.file_size for info in zipfile.ZipFile(package).infolist())+128*1024*1024
fix3=json.loads((R/'out/mix3-ready/verification.json').read_text(encoding='utf-8'))
accepted=mods/'AM-Mod-r32e1-Legacy14-Mix1'
for n,h in fix3['payload_sha256'].items():assert sha(accepted/n)==h,n
before={}
for p in root.rglob('*'):
 if not p.is_file():continue
 st=p.stat();entry=dict(size=st.st_size,mtime_ns=st.st_mtime_ns)
 if p.suffix.lower()=='.xpj' or (st.st_size<=2*1024*1024 and p.suffix.lower() in ('.sh','.json','.txt','.check','.log','.conf')):entry['sha256']=sha(p)
 before[p.relative_to(root).as_posix()]=entry
(O/'before.json').write_text(json.dumps(before,ensure_ascii=False,indent=2),encoding='utf-8')
with zipfile.ZipFile(O/'boot-config-before.zip','x',zipfile.ZIP_DEFLATED) as z:
 for folder in (root/'autorun',root/'autorun/sampleboot'):
  for p in folder.iterdir():
   if p.is_file():z.write(p,p.relative_to(root).as_posix())
prefix='autorun/mods/'+module+'/'
with zipfile.ZipFile(package) as z:
 assert z.testzip() is None
 assert set(z.namelist())=={prefix+n for n in proof['payload_sha256']}
 for n in proof['payload_sha256']:
  rel=PurePosixPath(n);assert not rel.is_absolute() and '..' not in rel.parts
 staging.mkdir()
 for n,h in proof['payload_sha256'].items():
  p=staging.joinpath(*PurePosixPath(n).parts);assert p.resolve().is_relative_to(staging.resolve())
  p.parent.mkdir(parents=True,exist_ok=True)
  data=z.read(prefix+n);assert hashlib.sha256(data).hexdigest()==h,n
  with p.open('xb') as f:f.write(data);f.flush();os.fsync(f.fileno())
 for n,h in proof['payload_sha256'].items():assert sha(staging/n)==h,n
 staging.rename(dest)
for n,h in proof['payload_sha256'].items():assert sha(dest/n)==h,n
for n,h in fix3['payload_sha256'].items():assert sha(accepted/n)==h,n
for n,entry in before.items():
 p=root/n;st=p.stat();assert st.st_size==entry['size'] and st.st_mtime_ns==entry['mtime_ns'],n
 if 'sha256' in entry:assert sha(p)==entry['sha256'],n
expected=hashlib.sha256((dest/'autorun.json').read_bytes()+(dest/'autorun.sh').read_bytes()+b'f7bed1c9-7e90-4731-9194-c996666b4331').hexdigest()
assert (dest/'autorun.check').read_text()==expected
result=dict(passed=True,module=module,path=str(dest),installed=True,package_sha256=proof['zip_sha256'],library_sha256=proof['library_sha256'],payload_files_verified=len(proof['payload_sha256']),existing_files_verified=len(before),existing_hashes_verified=sum('sha256' in e for e in before.values()),projects_hashed=sum(n.lower().endswith('.xpj') for n in before),accepted_fix3_payload_hashes_verified=len(fix3['payload_sha256']),boot_selection_unchanged=True,other_mods_unchanged=True,media_checked_by_size_mtime=True,hardware_started=False)
(O/'verification.json').write_text(json.dumps(result,ensure_ascii=False,indent=2),encoding='utf-8')
print('PASS installed EXPORT1:',result['payload_files_verified'],'payload hashes;',result['existing_files_verified'],'existing files preserved;',result['projects_hashed'],'XPJ hashes; FIX3 and boot selection preserved')
