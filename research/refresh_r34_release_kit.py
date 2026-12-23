"""Repack documentation; preserve and verify the exact tested runtime payload."""
from pathlib import Path
import hashlib,json,subprocess,sys,zipfile
R=Path(__file__).resolve().parents[1];O=R/'out/r34-rc1';P=O/'packages';sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
old=json.loads((P/'verification.json').read_text());smoke=json.loads((P/'installation-smoke.json').read_text());assert old['passed'] and smoke['passed'] and len(smoke['checks'])==10
previous={x['file']:x for x in old['packages']}
for n,item in previous.items():assert sha(P/n)==item['sha256'],n
subprocess.run([sys.executable,str(R/'research/package_r34_rc1.py')],check=True)
new=json.loads((P/'verification.json').read_text());current={x['file']:x for x in new['packages']}
assert set(current)==set(previous)
for n,item in current.items():
 assert item['payload_sha256']==previous[n]['payload_sha256'],('runtime changed',n)
 with zipfile.ZipFile(P/n) as z:
  assert z.testzip() is None
  ru=z.read('RELEASE_NOTES.ru.md').decode('utf-8');en=z.read('RELEASE_NOTES.md').decode('utf-8')
  for term in ['Loop + пэды','Синтезаторы и инструменты Arrange','Shift+B3','Hold note','Synth MIDI','Synth Audio','Minicosm','MoonBass','SampleMods','D.S.B Boot','mpc-boot-thingy']:assert term in ru,(n,term)
  for term in ['Loop + pads','Synths and Arrange instruments','Shift+B3','Synth MIDI','Synth Audio']:assert term in en,(n,term)
for check in smoke['checks']:
 n=check['file'];assert check['package_sha256']==previous[n]['sha256']
 check['previous_tested_archive_sha256']=check['package_sha256'];check['package_sha256']=current[n]['sha256'];check['documentation_repack_payload_identical']=True
smoke['documentation_only_repack']=True;smoke['runtime_payload_identity_reverified']=True
(P/'installation-smoke.json').write_text(json.dumps(smoke,indent=2)+'\n',encoding='utf-8')
v=json.loads((O/'release-readiness.json').read_text());v['package_checks']=new['packages'];v['installation_smoke']=smoke;v['documentation_update']='Loop+pad controls and Synth instruments in RU/EN; FX B3 versus Synth Shift+B3 corrected';(O/'release-readiness.json').write_text(json.dumps(v,indent=2)+'\n',encoding='utf-8')
media=P/'r34-rc1-media.zip'
with zipfile.ZipFile(media,'w',zipfile.ZIP_DEFLATED) as z:
 for n in ['GALLERY.md','gallery.html','RELEASE_NOTES.md','RELEASE_NOTES.ru.md','HARDWARE_ACCEPTANCE.md']:z.write(O/n,n)
 for p in (O/'media').iterdir():
  if p.is_file() and p.suffix in ['.png','.json']:z.write(p,'media/'+p.name)
with zipfile.ZipFile(media) as z:assert z.testzip() is None
(P/'SHA256SUMS').write_text(''.join(sha(p)+'  '+p.name+'\n' for p in sorted(P.iterdir()) if p.is_file() and p.name!='SHA256SUMS'),encoding='utf-8')
kit=O/'r34-rc1-release-kit.zip'
with zipfile.ZipFile(kit,'w',zipfile.ZIP_DEFLATED) as z:
 for n in ['START_HERE.md','README.md','README.ru.md','RELEASE_NOTES.md','RELEASE_NOTES.ru.md','GALLERY.md','gallery.html','INSTALL.ru.md','HARDWARE_ACCEPTANCE.md','BUILD.md','RELEASE_VERIFICATION.json','release-readiness.json']:z.write(O/n,n)
 for p in P.iterdir():
  if p.is_file():z.write(p,'packages/'+p.name)
 for p in (O/'media').iterdir():
  if p.is_file() and p.suffix in ['.png','.json']:z.write(p,'media/'+p.name)
with zipfile.ZipFile(kit) as z:
 assert z.testzip() is None
 assert z.read('RELEASE_NOTES.ru.md')==(O/'RELEASE_NOTES.ru.md').read_bytes()
(O/'release-kit.sha256').write_text(sha(kit)+'  '+kit.name+'\n',encoding='utf-8')
print('PASS refreshed all RU/EN descriptions,4packages,mediaZIPandreleasekit;runtimepayloadunchanged;oldinstallationevidenceretainedwithidentityproof',flush=True)
