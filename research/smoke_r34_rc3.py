"""Install actual RC packages into disposable synthetic cards only."""
from pathlib import Path
import json,tempfile,os,hashlib,sys
R=Path(__file__).resolve().parents[1];O=R/'out/r34-rc3';P=O/'packages-final';sys.path.insert(0,str(R/'installer'));import mpc_mod_installer as m
proof=json.loads((P/'verification.json').read_text());assert proof['passed'];records=[]
app=Path('C:/Users/Алексей/Desktop/akai mpc sample/extracted_v1.3.0/partitions/part3/usr/bin/MPC Sample')
for record in proof['packages']:
 modes=['sampleboot'] if record['layout']=='sampleboot' else ['direct','sampleboot','dsb-boot','boot-thingy-app']
 for mode in modes:
  with tempfile.TemporaryDirectory(prefix='package-smoke-',dir=O) as tmp:
   root=Path(tmp)/'card';a=root/'autorun';a.mkdir(parents=True)
   if mode=='sampleboot':
    boot=a/'sampleboot';boot.mkdir()
    (a/'autorun.sh').write_bytes(b'#!/bin/sh\n# SAMPLEBOOT\nexec sh sampleboot/sampleboot.sh\n')
    (boot/'sampleboot.sh').write_bytes(b'synthetic boot script');(boot/'sampleboot-ui').write_bytes(b'synthetic menu');(boot/'sampleboot.conf').write_bytes(b'ROOT_FILES=""\n')
    (boot/'last').write_bytes(b'AM-Mod-r33c-arrange-audio5_1.4\n')
   elif mode=='dsb-boot':
    (a/'boot').mkdir();(a/'dsb-boot.conf').write_bytes(b'THEME=records\n');(a/'boot/boot.sh').write_bytes(b'HSBOOT_DIR=card\n');(a/'boot/hsboot').write_bytes(b'synthetic dsb menu');(a/'autorun.sh').write_bytes(b'synthetic DSB root entry')
    other=a/'os/OtherMod';other.mkdir(parents=True);(other/'sentinel').write_bytes(b'preserve DSB app')
   elif mode=='boot-thingy-app':
    mark=root/m.BOOT_MARK;mark.parent.mkdir(parents=True);mark.write_bytes(b'synthetic boot-thingy marker');(a/'autorun.sh').write_bytes(b'synthetic boot-thingy root entry')
    other=a/'apps/other';other.mkdir(parents=True);(other/'sentinel').write_bytes(b'preserve boot-thingy app')
   for name in ['AM-Mod-r33c-arrange-audio4_1.4','AM-Mod-r33c-arrange-audio5_1.4']:
    folder=a/'mods'/name;folder.mkdir(parents=True);(folder/'sentinel').write_bytes(name.encode())
   project=root/'MPC-Sample/Projects/synthetic.xpj';project.parent.mkdir(parents=True);project.write_bytes(b'synthetic project sentinel')
   plugin=root/'VST2 Plugins/Synthetic/plugin.json';plugin.parent.mkdir(parents=True);plugin.write_bytes(b'{"sentinel":true}')
   before={p.relative_to(root).as_posix():p.read_bytes() for p in root.rglob('*') if p.is_file()}
   os.environ['MPC_MOD_BACKUP_DIR']=str(Path(tmp)/'backups')
   pkg=m.Package.from_file(P/record['file']);assert pkg.revision==record['version'] and pkg.sha256==record['sha256']
   info=m.install(pkg,m.Card(root,'TEST','exFAT',64_000_000_000),log=lambda s:None,legacy_app=app if record['firmware']=='1.4' else None)
   assert info.get('mode','direct')==mode
   target=m.payload_dir(root,mode,m.sampleboot_destination(pkg) if mode=='sampleboot' else None);assert target.is_dir()
   for n,digest in record['payload_sha256'].items():assert m.sha256((target/n).read_bytes())==digest,n
   for n,b in before.items():assert (root/n).read_bytes()==b,('old file changed',mode,n)
   assert (target/m.LEGACY_APP_NAME).exists()==(record['firmware']=='1.4')
   if mode=='boot-thingy-app':assert pkg.message.encode() in (root/m.APP_DIR/'boot.entry').read_bytes()
   records.append(dict(file=record['file'],package_sha256=pkg.sha256,mode=mode,passed=True,old_files_preserved=len(before),target=target.relative_to(root).as_posix(),payload_verified=len(record['payload_sha256']),local_legacy_app_supplied=record['firmware']=='1.4',synthetic_card=True))
   print('PASS synthetic card install',record['file'],mode,flush=True)
(P/'installation-smoke.json').write_text(json.dumps(dict(passed=True,checks=records,physical_sd_written=False),indent=2)+'\n',encoding='utf-8')
