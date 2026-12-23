"""Create firmware-free RC assets; never install or publish."""
from pathlib import Path
import argparse,hashlib,json,subprocess,zipfile,sys,shutil
p=argparse.ArgumentParser();p.add_argument('--root',type=Path,default=Path(__file__).resolve().parents[1]);a=p.parse_args();R=a.root.resolve();O=R/'out/r34-rc1';P=O/'packages';P.mkdir(exist_ok=True)
sys.path.insert(0,str(R/'installer'));import mpc_mod_installer as installer
sha=lambda b:hashlib.sha256(b).hexdigest()
proof=json.loads((O/'verification.json').read_text());assert proof['passed']
rep=json.loads((O/'reproduce-build.json').read_text());assert rep['byte_identical_rebuild'] and rep['library_sha256']==proof['library_sha256']
for group,count in [('suites',10),('extra-suites',6),('ready-suites',5)]:
 v=json.loads((O/'checks'/(group+'.json')).read_text());assert len(v)==count and not any(v.values()),group
S=O/'source/sd-mod-session'
for n,d in proof['sources_sha256'].items():assert sha((S/n).read_bytes())==d,n
library=(O/'phone-input.so').read_bytes();assert sha(library)==proof['library_sha256']
base=R/'out/r33c-arrange-audio5';baseproof=json.loads((base/'packages/verification.json').read_text());assert baseproof['passed']
legal={};bridge={};public={}
for fw in ['1.3','1.4']:
 zpath=R/('out/r33a-public/am-mod-r33a_'+fw+'.zip')
 with zipfile.ZipFile(zpath) as z:
  public[fw]={Path(n).name:z.read(n) for n in z.namelist() if n.startswith('autorun/')}
  if fw=='1.4':
   legal={n:z.read(n) for n in z.namelist() if not n.endswith('/') and n.startswith(('licenses/','SOURCE/usb-audio-names/'))}
   bridge={n:z.read(n) for n in z.namelist() if not n.endswith('/') and n.startswith('SOURCE/repository/mpc-mix-bridge/')}
with zipfile.ZipFile(R/'out/ui3a-usb14-names/am-mod-r33b-ui3a-usb14_1.4-copy-private.zip') as z:
 module14_proof=json.loads(z.read('SOURCE/usb-audio-names14/compile-verification.json'))
 for n in z.namelist():
  if not n.endswith('/') and n.startswith('SOURCE/usb-audio-names14/'):legal[n]=z.read(n)
assert legal and bridge and any(n.startswith('licenses/') for n in legal)
source={}
allowed={'.c','.cc','.cpp','.h','.hpp','.inc','.S','.sh','.py','.ld','.json','.md','.MIT','.txt','.png'}
for p in S.rglob('*'):
 if not p.is_file():continue
 rel=p.relative_to(S)
 if 'build' in rel.parts and rel.as_posix() not in {n for deps in proof['dependencies_sha256'].values() for n in deps if n.startswith('build/')}:continue
 if '__pycache__' in rel.parts:continue
 if p.suffix in allowed or p.name in ['Makefile','LICENSE','COPYING']:
  source['SOURCE/exact-library/sd-mod-session/'+rel.as_posix()]=p.read_bytes()
for n in ['build.json','reproduce-build.json','baseline.json','verification.json']:
 source['SOURCE/exact-library/'+n]=(O/n).read_bytes()
for p in (O/'tools').glob('*.py'):source['SOURCE/release-tools/'+p.name]=p.read_bytes()
for n in ['build_r34_rc1.py','package_r34_rc1.py','verify_r34_rc1.py','smoke_r34_packages.py']:
 source['SOURCE/release-tools/'+n]=(R/'research'/n).read_bytes()
for n in ['mpc_mod_installer.py','test_installer.py','prepare_autorun.py','test_prepare_autorun.py']:
 source['SOURCE/installer/'+n]=(R/'installer'/n).read_bytes()
checks={}
for p in (O/'checks').rglob('*'):
 if p.is_file() and p.suffix in ['.log','.json']:checks['CHECKS/'+p.relative_to(O/'checks').as_posix()]=p.read_bytes()
for kind in ['arrange-audio-player','arrange-wav-live']:
 for p in (S/'build'/kind).glob('*'):
  if p.is_file() and p.suffix in ['.log','.json']:checks['CHECKS/'+kind+'/'+p.name]=p.read_bytes()
for p in (O/'full-ui').glob('*'):
 if p.is_file() and p.suffix in ['.log','.json']:checks['CHECKS/full-ui/'+p.name]=p.read_bytes()
common={**legal,**bridge,**source,**checks}
for n in ['README.md','README.ru.md','RELEASE_NOTES.md','RELEASE_NOTES.ru.md','INSTALL.ru.md','HARDWARE_ACCEPTANCE.md','BUILD.md','RELEASE_VERIFICATION.json']:
 common[n]=(O/n).read_bytes()
for n in ['GALLERY.md','gallery.html']:common[n]=(O/n).read_bytes()
for p in (O/'media').iterdir():
 if p.is_file() and p.suffix in ['.png','.json']:common['media/'+p.name]=p.read_bytes()
for n in ['capture_arrange.c','render_arrange.py','render_mixer.py']:common['SOURCE/media-tools/'+n]=(O/'media'/n).read_bytes()
for n in ['LICENSE','NOTICE.md']:common[n]=(R/n).read_bytes()
common['INSTALLER/mpc_mod_installer.py']=(R/'installer/mpc_mod_installer.py').read_bytes()
records=[]
for item in baseproof['packages']:
 fw=item['firmware'];path=R/item['archive'];assert sha(path.read_bytes())==item['sha256']
 pkg=installer.Package.from_file(path);original=dict(pkg.files);files=dict(original)
 assert sha(files['phone-input.so'])==proof['audio5_library_sha256']
 for n in ['am_usb_names.ko','xdg-dbus-proxy','mpc-mix-bridge.so','mpc-mix-broker','hs-addon.so','hs-fx-ladspa.so']:
  if fw=='1.4' and n=='am_usb_names.ko':assert sha(files[n])==module14_proof['module_sha256'],('module14 source provenance',fw)
  else:assert files[n]==public[fw][n],('third-party provenance',fw,n)
 files.pop(installer.LEGACY_APP_NAME,None);files['phone-input.so']=library
 rev='r34-rc1_'+fw;label='Am MOD r34 RC1 FW '+fw
 for n,b in list(files.items()):
  if n.endswith('.sh'):files[n]=b.replace(proof['audio5_library_sha256'].encode(),proof['library_sha256'].encode()).replace(pkg.revision.encode(),rev.encode())
 meta=json.loads(files['autorun.json']);meta['value0']['scripts'][0]['message']=label
 files['autorun.json']=(json.dumps(meta,ensure_ascii=False,indent=2)+'\n').encode()
 files['sampleboot.txt']=(label+'\n').encode();files['dsb-record.txt']=('Am MOD r34 RC1\nFW '+fw+'\n').encode()
 assert ('# host-firmware='+('1.3.0.12' if fw=='1.3' else '1.4.0.8')).encode() in files['autorun.sh']
 if fw=='1.4':assert b'# legacy-app-sha256=' in files['autorun.sh']
 else:assert b'"$DIR/MPC-Sample-1.3.0.12"' not in files['mod-launcher.sh']
 for parent,child in [('mod-launcher.sh','legacy14-preflight.sh'),('legacy-entry.sh','mod-launcher.sh'),('autorun.sh','legacy-entry.sh')]:
  oldhash=sha(original[child]).encode();assert oldhash in files[parent],(parent,child)
  files[parent]=files[parent].replace(oldhash,sha(files[child]).encode())
 files['autorun.check']=sha(files['autorun.json']+files['autorun.sh']+installer.AUTORUN_CHECK_SALT).encode()
 for n,b in files.items():
  if n.endswith('.sh'):subprocess.run(['wsl','-d','Ubuntu','--','sh','-n'],input=b,check=True)
 for layout in ['am-mod','sampleboot']:
  target=P/(layout+'-'+rev+'.zip');prefix='autorun/' if layout=='am-mod' else 'autorun/mods/AM-Mod-'+rev+'/'
  with zipfile.ZipFile(target,'w',zipfile.ZIP_DEFLATED) as z:
   for n,b in files.items():z.writestr(prefix+n,b)
   for n,b in common.items():z.writestr(n,b)
  with zipfile.ZipFile(target) as z:
   assert z.testzip() is None
   assert not any(Path(n).name==installer.LEGACY_APP_NAME for n in z.namelist())
   assert all(i.file_size<60<<20 for i in z.infolist())
  loaded=installer.Package.from_file(target)
  assert loaded.files==files and loaded.revision==rev
  assert loaded.host_firmware==('1.3.0.12' if fw=='1.3' else '1.4.0.8')
  assert installer.sampleboot_destination(loaded)=='autorun/mods/AM-Mod-'+rev
  assert (loaded.legacy_app_sha256==installer.LEGACY_APP_SHA256)==(fw=='1.4')
  records.append(dict(file=target.name,firmware=fw,version=rev,layout=layout,sha256=sha(target.read_bytes()),payload_sha256={n:sha(b) for n,b in files.items()},firmware_free=True,library_sha256=proof['library_sha256']))
  print('PASS package',target.name,target.stat().st_size,flush=True)
shutil.copy2(O/'installer/MPC-Sample-Mod-Installer.exe',P/'MPC-Sample-Mod-Installer.exe')
shutil.copy2(R/'installer/mpc_mod_installer.py',P/'mpc_mod_installer.py')
(P/'verification.json').write_text(json.dumps(dict(passed=True,version='r34-rc1',packages=records,hardware_tested=False,stable_release_ready=False,published=False,installed=False),indent=2)+'\n')
checksums={p.name:sha(p.read_bytes()) for p in P.iterdir() if p.is_file() and p.name!='SHA256SUMS'}
(P/'SHA256SUMS').write_text(''.join(d+'  '+n+'\n' for n,d in sorted(checksums.items())),encoding='utf-8')
print('PASS 4 firmware-free packages, CRC, loader hash graph, source and licence provenance; installer 1.7.1; no SD writes',flush=True)
