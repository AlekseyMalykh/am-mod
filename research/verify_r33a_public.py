"""Exercise the actual public ZIPs on temporary cards, never a physical drive."""
from pathlib import Path
import hashlib, json, os, sys, tempfile
R=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(R/'installer'))
import mpc_mod_installer as m
O=R/'out/r33a-public'
proof=json.loads((O/'verification.json').read_text())
app=Path(sys.argv[1])
assert m.sha256(app.read_bytes())==m.LEGACY_APP_SHA256
cases=[]
for v in ('1.3','1.4'):
 for mode in ('direct','sampleboot','dsb-boot','boot-thingy-app'):
  with tempfile.TemporaryDirectory(prefix='r33a-public-') as tmp:
   root=Path(tmp)/'card';root.mkdir()
   os.environ['MPC_MOD_BACKUP_DIR']=str(Path(tmp)/'backups')
   (root/'MPC-Sample/Projects').mkdir(parents=True)
   project=root/'MPC-Sample/Projects/song.xpj';project.write_bytes(b'owner project sentinel')
   boot={}
   if mode=='sampleboot': boot={'autorun/autorun.sh':b'# SAMPLEBOOT\n','autorun/sampleboot/sampleboot.sh':b'boot script','autorun/sampleboot/sampleboot-ui':b'boot binary','autorun/mods/Other/keep':b'other mod'}
   if mode=='dsb-boot': boot={'autorun/autorun.sh':b'DSB entry','autorun/dsb-boot.conf':b'THEME=records','autorun/boot/boot.sh':b'HSBOOT_DIR=card','autorun/boot/hsboot':b'boot binary','autorun/os/Other/keep':b'other mod'}
   if mode=='boot-thingy-app': boot={m.BOOT_MARK:b'mpc-boot-thingy','autorun/autorun.sh':b'boot entry','autorun/apps/other/boot.entry':b'title=Other\n'}
   for n,b in boot.items():
    p=root/n;p.parent.mkdir(parents=True,exist_ok=True);p.write_bytes(b)
   card=m.Card(root,'TEST','exFAT',64_000_000_000)
   archive=O/('am-mod-r33a_'+v+'.zip')
   pkg=m.Package.from_file(archive)
   assert m.LEGACY_APP_NAME not in pkg.files
   assert pkg.message=='Am MOD r33a · FW '+v
   if v=='1.4':
    before={p.relative_to(root).as_posix():p.read_bytes() for p in root.rglob('*') if p.is_file()}
    try: m.install(pkg,card,lambda _:None)
    except m.InstallError: pass
    else: raise AssertionError('Missing local application accepted')
    after={p.relative_to(root).as_posix():p.read_bytes() for p in root.rglob('*') if p.is_file()}
    assert before==after, 'Missing app changed card'
   receipt=m.install(pkg,card,lambda _:None,legacy_app=app if v=='1.4' else None)
   assert receipt.get('mode','direct')==mode
   assert project.read_bytes()==b'owner project sentinel'
   for n,b in boot.items(): assert (root/n).read_bytes()==b,n
   dest=m.payload_dir(root,mode,m.sampleboot_destination(pkg) if mode=='sampleboot' else None)
   for n,h in receipt['payload_sha256'].items(): assert m.sha256((dest/n).read_bytes())==h,n
   if mode=='dsb-boot': assert (dest/'dsb-record.txt').read_text()=='Am MOD r33a\nFW '+v+'\n'
   if mode=='boot-thingy-app': assert ('title=Am MOD r33a · FW '+v) in (root/m.APP_DIR/'boot.entry').read_text(encoding='utf-8')
   # A fresh package must reuse the installed local app without a second prompt.
   m.install(m.Package.from_file(archive),card,lambda _:None)
   if mode=='sampleboot':
    module_pkg=m.Package.from_file(O/('sampleboot-r33a_'+v+'.zip'))
    m.install(module_pkg,card,lambda _:None)
    assert module_pkg.sampleboot_module=='AM-Mod-r33a_'+v
   for n,b in boot.items(): assert (root/n).read_bytes()==b,n
   cases.append(dict(version=v,mode=mode,passed=True,boot_and_project_preserved=True,receipt_hashes_verified=True,local_app_reused=v=='1.4'))
   print('PASS public install/update',v,mode,flush=True)
proof['installer_cases']=cases
proof['installer_version']=m.__version__
proof['installer_source_sha256']=m.sha256((R/'installer/mpc_mod_installer.py').read_bytes())
(O/'verification.json').write_text(json.dumps(proof,indent=2)+'\n')
