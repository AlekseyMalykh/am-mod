from pathlib import Path
import json,shutil,hashlib,zipfile,sys,subprocess
R=Path.cwd();O=R/'out/r34-rc3';P=O/'packages-final';P.mkdir(exist_ok=True);old=R.parent/'r34-rc2-memory-splash/out/r34-rc2/packages-final';S=O/'source/sd-mod-session';sha=lambda b:hashlib.sha256(b).hexdigest()
b=json.loads((O/'build.json').read_text());rep=json.loads((O/'reproduce-build.json').read_text());assert rep['byte_identical_rebuild'] and rep['library_sha256']==b['library_sha256']
for fw in ['1.3','1.4']:assert 'PASS' in (O/'full-ui'/ (fw+'.log')).read_text()
notes=(R/'docs/RELEASE_NOTES-r34-rc3.md').read_text(encoding='utf-8')
ru=(R/'docs/RELEASE_NOTES-r34-rc3.ru.md').read_text(encoding='utf-8')
for name,text in [('RELEASE_NOTES.md',notes),('RELEASE_NOTES.ru.md',ru),('BUILD.md','# Build RC3\n\nCopy SOURCE/exact-library into CANDIDATE. Run python SOURCE/release-tools/build_r34_rc3.py --candidate CANDIDATE, then repeat with --reproduce. Requires Linux/WSL and AArch64 GCC/G++. The parent RC2 proofs are bundled; no firmware or physical card writes are performed.\n')]: (O/name).write_text(text,encoding='utf-8')
(R/'docs/RELEASE_NOTES-r34-rc3.md').write_text(notes);(R/'docs/RELEASE_NOTES-r34-rc3.ru.md').write_text(ru,encoding='utf-8')
for n in ['README.md','README.ru.md','README.es.md']:
 p=R/n;t=p.read_text();t=t.replace('r34-rc2','r34-rc3').replace('r34 RC2','r34 RC3').replace('RC2 is','RC3 is').replace('RC2 —','RC3 —');t='\n'.join(x for x in t.split('\n') if 'r34-rc3-cover.png' not in x);p.write_text(t,encoding='utf-8')
for lang in ['', '.ru']:
 for stem in ['INSTALL','HARDWARE_ACCEPTANCE']:
  src=R/'docs'/f'{stem}-r34-rc2{lang}.md'
  if src.exists():(R/'docs'/f'{stem}-r34-rc3{lang}.md').write_text(src.read_text().replace('r34-rc2','r34-rc3').replace('RC2','RC3'),encoding='utf-8')
groups=['source-control2','source-view2','external-quantized-labels','block-instruments','source-routing','synth-tracks','arrange-playback-session','arrange-synth-backend','rc3-record-ui','rc3-performance','chords','rc3-freeze']
tests={}
for group in groups:
 path=R/'sd-mod-session/build'/group/'verification.json';v=json.loads(path.read_text());assert v['passed'],group
 for n,h in v.get('sources_sha256',v.get('source_sha256',{})).items():assert sha((R/'sd-mod-session'/n).read_bytes())==h,(group,n)
 tests[group]=sha(path.read_bytes());dest=O/'checks'/group;dest.mkdir(exist_ok=True)
 for file in path.parent.iterdir():
  if file.suffix in ('.log','.json'):shutil.copy2(file,dest/file.name)
assert json.loads((O/'full-ui/verification.json').read_text())['passed']
assert json.loads((O/'checks/targeted.json').read_text())['passed']
for src in [S,R/'sd-mod-session']:assert b['sources_sha256']=={p.relative_to(src).as_posix():sha(p.read_bytes()) for p in (src/'src').rglob('*') if p.is_file()}
for file in (R/'sd-mod-session').iterdir():
 if file.is_file() and file.suffix in ('.py','.c','.cc','.h','.inc','.S','.json'):shutil.copy2(file,S/file.name)
proof={'version':'r34-rc3','passed':True,'hardware_tested':False,'library_sha256':b['library_sha256'],'independent_byte_identical_rebuild':True,'clean_translation_units':179,'tests_sha256':tests,'full_ui_firmware':['1.3','1.4'],'memory_max_bytes':1073741824,'limitations':['Legacy projects retain independent saved instruments','Live keyboard and Arrange retain separate DSP voice ownership','Tempo editing during recording is blocked','Native render delay can remain; Cancel dismisses UI immediately','Overlapping nonlinear Synth parts require joint render']}
(O/'RELEASE_VERIFICATION.json').write_text(json.dumps(proof,indent=2));records=[]
for fw in ['1.3','1.4']:
 for layout in ['am-mod','sampleboot']:
  name=f'{layout}-r34-rc3_{fw}.zip';src=old/f'{layout}-r34-rc2_{fw}.zip'
  with zipfile.ZipFile(src) as z:files={n:z.read(n) for n in z.namelist() if not n.endswith('/')}
  prefix='autorun/' if layout=='am-mod' else f'autorun/mods/AM-Mod-r34-rc2_{fw}/';runtime={n[len(prefix):]:v for n,v in files.items() if n.startswith(prefix)};original=dict(runtime)
  runtime['phone-input.so']=(O/'phone-input.so').read_bytes();runtime['boot-splash']=(O/f'boot-splash-{fw}').read_bytes()
  for n,data in list(runtime.items()):
   if n.endswith('.sh'):runtime[n]=data.replace(sha(original['phone-input.so']).encode(),sha(runtime['phone-input.so']).encode()).replace(sha(original['boot-splash']).encode(),sha(runtime['boot-splash']).encode()).replace(f'r34-rc2_{fw}'.encode(),f'r34-rc3_{fw}'.encode()).replace(b'MemoryMax=800M',b'MemoryMax=1024M')
  meta=json.loads(runtime['autorun.json']);meta['value0']['scripts'][0]['message']='Am MOD r34 RC3 FW '+fw;runtime['autorun.json']=(json.dumps(meta,indent=2)+'\n').encode();runtime['sampleboot.txt']=('Am MOD r34 RC3 FW '+fw+'\n').encode();runtime['dsb-record.txt']=('Am MOD r34 RC3\nFW '+fw+'\n').encode()
  for parent,child in [('mod-launcher.sh','legacy14-preflight.sh'),('legacy-entry.sh','mod-launcher.sh'),('autorun.sh','legacy-entry.sh')]:runtime[parent]=runtime[parent].replace(sha(original[child]).encode(),sha(runtime[child]).encode())
  runtime['autorun.check']=sha(runtime['autorun.json']+runtime['autorun.sh']+b'f7bed1c9-7e90-4731-9194-c996666b4331').encode()
  common={n:v for n,v in files.items() if not n.startswith(prefix)}
  for p in (S/'src').rglob('*'):
   if p.is_file():common['SOURCE/exact-library/sd-mod-session/'+p.relative_to(S).as_posix()]=p.read_bytes()
  for p in S.rglob('*'):
   if p.is_file() and p.relative_to(S).parts[0]!='src':common['SOURCE/exact-library/sd-mod-session/'+p.relative_to(S).as_posix()]=p.read_bytes()
  for n in ['build.json','reproduce-build.json','rc2-build.json','rc2-verification.json','expected-changes.json']:common['SOURCE/exact-library/'+n]=(O/n).read_bytes()
  for n in ['build_r34_rc3.py','check_r34_rc3.py']:common['SOURCE/release-tools/'+n]=(R/'research'/n).read_bytes()
  for n in ['README.md','README.ru.md','RELEASE_NOTES.md','RELEASE_NOTES.ru.md','BUILD.md','RELEASE_VERIFICATION.json']:common[n]=(O/n).read_bytes()
  for p in (O/'checks').rglob('*'):
   if p.is_file() and p.suffix in ('.log','.json'):common['CHECKS/RC3/'+p.relative_to(O/'checks').as_posix()]=p.read_bytes()
  for p in (O/'full-ui').glob('*.log'):common['CHECKS/RC3/full-ui/'+p.name]=p.read_bytes()
  common['INSTALLER/mpc_mod_installer.py']=(R/'installer/mpc_mod_installer.py').read_bytes()
  destprefix='autorun/' if layout=='am-mod' else f'autorun/mods/AM-Mod-r34-rc3_{fw}/'
  with zipfile.ZipFile(P/name,'w',zipfile.ZIP_DEFLATED) as z:
   for n,data in runtime.items():z.writestr(destprefix+n,data)
   for n,data in common.items():z.writestr(n,data)
  with zipfile.ZipFile(P/name) as z:assert z.testzip() is None
  records.append({'file':name,'firmware':fw,'version':'r34-rc3_'+fw,'layout':layout,'sha256':sha((P/name).read_bytes()),'payload_sha256':{n:sha(v) for n,v in runtime.items()}});print('PACKAGED',name,flush=True)
(P/'verification.json').write_text(json.dumps({'passed':True,'packages':records},indent=2))
for n in ['MPC-Sample-Mod-Installer.exe','mpc_mod_installer.py']:shutil.copy2(O/'installer-published'/n,P/n)
for n in ['RELEASE_VERIFICATION.json']:shutil.copy2(O/n,P/n)
for lang in ['', '.ru']:shutil.copy2(O/('RELEASE_NOTES'+lang+'.md'),P/('RELEASE_NOTES-r34-rc3'+lang+'.md'))
(P/'SHA256SUMS').write_text(''.join(sha(p.read_bytes())+'  '+p.name+'\n' for p in sorted(P.iterdir()) if p.is_file() and p.name!='SHA256SUMS'))
with zipfile.ZipFile(P/'r34-rc3-release-kit.zip','w',zipfile.ZIP_DEFLATED) as z:
 for p in sorted(P.iterdir()):
  if p.is_file() and p.name!='r34-rc3-release-kit.zip':z.write(p,p.name)
(P/'release-kit.sha256').write_text(sha((P/'r34-rc3-release-kit.zip').read_bytes())+'  r34-rc3-release-kit.zip\n')
print('RC3 packages, source, licences, proofs and kit ready')
