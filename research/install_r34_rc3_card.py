from pathlib import Path
import sys,os,json,hashlib,argparse
R=Path(__file__).resolve().parents[1];O=R/'out/r34-rc3/physical-card';O.mkdir(exist_ok=True);sys.path.insert(0,str(R/'installer'));import mpc_mod_installer as m
ap=argparse.ArgumentParser();ap.add_argument('--card',type=Path,required=True);a=ap.parse_args();root=a.card.resolve();assert str(root).lower()=='d:\\',str(root)
assert (root/'autorun/sampleboot/sampleboot.sh').is_file();last=root/'autorun/sampleboot/last';old_last=last.read_bytes();assert old_last.strip()==b'AM-Mod-r34-rc2_1.4',old_last
pkg=m.Package.from_file(R/'out/r34-rc3/packages-final/am-mod-r34-rc3_1.4.zip');assert pkg.revision=='r34-rc3_1.4' and pkg.host_firmware=='1.4.0.8';target=m.payload_dir(root,'sampleboot',m.sampleboot_destination(pkg));assert not target.exists(),str(target)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
protected={p.relative_to(root).as_posix():sha(p) for p in (root/'MPC-Sample').rglob('*.xpj')}
for p in (root/'VST2 Plugins').rglob('*'):
 if p.is_file():protected[p.relative_to(root).as_posix()]=sha(p)
for name in ['AM-Mod-r34-rc1_1.4','AM-Mod-r34-rc2_1.4']:
 folder=root/'autorun/mods'/name
 if folder.is_dir():
  for p in folder.iterdir():
   if p.is_file():protected[p.relative_to(root).as_posix()]=sha(p)
(O/'protected-before.json').write_text(json.dumps(protected,indent=2));(O/'sampleboot-last-before').write_bytes(old_last);os.environ['MPC_MOD_BACKUP_DIR']=str(O/'backups')
with (O/'install.log').open('w',encoding='utf-8') as log:
 def record(s):log.write(s+'\n');log.flush();print(s,flush=True)
 info=m.install(pkg,m.Card(root,'MPC','exFAT',122131456*1024),log=record,legacy_app=Path('C:/Users/Алексей/Desktop/akai mpc sample/extracted_v1.3.0/partitions/part3/usr/bin/MPC Sample'))
for n,h in info['payload_sha256'].items():assert sha(target/n)==h,n
for n,h in protected.items():assert sha(root/n)==h,n
m._write(last,b'AM-Mod-r34-rc3_1.4\n');m._sync(root);assert last.read_bytes()==b'AM-Mod-r34-rc3_1.4\n'
proof=dict(passed=True,physical_sd_written=True,hardware_boot_tested=False,revision=pkg.revision,target=str(target),package_sha256=pkg.sha256,verified_files=len(info['payload_sha256']),library_sha256=sha(target/'phone-input.so'),protected_files=len(protected),protected_projects=sum(n.lower().endswith('.xpj') for n in protected),old_releases_preserved=True,sampleboot_selected=last.read_text().strip(),backup=info['backup']);(O/'verification.json').write_text(json.dumps(proof,indent=2));print('CARD VERIFIED',json.dumps(proof),flush=True)
