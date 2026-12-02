"""Local candidate over the last installed release; no card writes."""
from pathlib import Path
import hashlib,json,subprocess,sys,zipfile
R=Path(__file__).resolve().parent
ROOT=Path('/mnt/c/Users/Алексей/Desktop/akai mpc sample')
O=ROOT/'releases/r32c'
VERSION='r32c'
TITLE='Am MOD r32c'
MODULE='AM-Mod-r32c'
sha=lambda b:hashlib.sha256(b).hexdigest()
sys.path.insert(0,str(R.parent/'installer'))
from mpc_mod_installer import Package,AUTORUN_CHECK_SALT
sys.path.insert(0,str(R))
from package_piano_controls import write_zip,GIT
proof=json.loads((R/'build/r32c/compile-verification.json').read_text())
assert proof['passed'] and '-DAM_MOD_VERSION="'+VERSION+'"' in proof['compiler_flags']
checks={'compile':proof}
names='piano-roll pattern-tools arrangement-ui arrange-record-ui arrange-surface synth-hold synth-archive sample-record sample-record-groups native-input-isolation sample-record-native sample-record-ui sample-record-stock-switch source-control2 source-view2 knob-reset arrange-midi-take record-count-in transport-strip transport-clock spectrum-line advanced-fx fx-layout mixer-step1 input-eq-spectrum pad-eq synth-live-native arrange-audio-player arrange-audio-clock rear-mix-input-fx hs-bundle hs-launcher hs-visual'.split()
for name in names:
 checks[name]=json.loads((R/'build'/name/'verification.json').read_text())
for name,p in checks.items():
 assert p['passed'],name
 for f,h in p['sources_sha256'].items():assert sha((R/f).read_bytes())==h,(name,f)
base=ROOT/'releases/r32b-arrange-release1/am-mod-r32b-arrange-release1.zip'
assert sha(base.read_bytes())=='fe8ef57e4a2fab0047220bc5226f03b7a269486dbd067689d70ebc8378efa499'
with zipfile.ZipFile(base) as z:
 assert z.testzip() is None
 files={n:z.read(n) for n in z.namelist() if not n.endswith('/')}
old=dict(files)
lib=(R/'build/r32c/phone-input.so').read_bytes()
assert sha(lib)==proof['library_sha256'] and VERSION.encode() in lib
O.mkdir(parents=True,exist_ok=True)
splash=R/'build/r32c/boot-splash'
subprocess.run(['aarch64-linux-gnu-gcc','-std=c11','-O2','-static','-Wall','-Wextra','-Werror','-DAM_MOD_VERSION="'+VERSION+'"','src/early_drm_splash.c','-o',str(splash)],cwd=R,check=True)
launcher=files['autorun/mod-launcher.sh']
for name,data in [('phone-input.so',lib),('boot-splash',splash.read_bytes())]:
 key='autorun/'+name;previous=sha(files[key]).encode()
 assert launcher.count(previous)==(2 if name=='boot-splash' else 1)
 launcher=launcher.replace(previous,sha(data).encode());files[key]=data
files['autorun/mod-launcher.sh']=launcher
entry=files['autorun/autorun.sh'];previous=sha(old['autorun/mod-launcher.sh']).encode()
assert entry.count(previous)==1 and entry.count(b'ENTRY_BEGIN revision=r32b-arrange-release1')==1
entry=entry.replace(previous,sha(launcher).encode()).replace(b'ENTRY_BEGIN revision=r32b-arrange-release1',b'ENTRY_BEGIN revision='+VERSION.encode())
files['autorun/autorun.sh']=entry
manifest=json.loads(files['autorun/autorun.json']);manifest['value0']['scripts'][0]['message']=TITLE
files['autorun/autorun.json']=(json.dumps(manifest,indent=2)+'\n').encode()
files['autorun/autorun.check']=sha(files['autorun/autorun.json']+entry+AUTORUN_CHECK_SALT).encode()
for name in ['autorun/sampleboot.txt','autorun/dsb-record.txt']:
 if name in files:files[name]=files[name].replace(b'Am MOD Arrange Release 1',TITLE.encode()).replace(b'AM-Mod-Arrange-Release1',MODULE.encode())
for name in ['autorun/autorun.sh','autorun/mod-launcher.sh']:
 subprocess.run(['sh','-n'],input=files[name],check=True)
for name in list(files):
 if name.startswith('SOURCE/verification/') or name.startswith('SOURCE/sd-mod-session/src/'):del files[name]
for p in (R/'src').rglob('*'):
 if p.is_file():files['SOURCE/sd-mod-session/'+p.relative_to(R).as_posix()]=p.read_bytes()
for name,p in checks.items():files['SOURCE/verification/'+name+'.json']=(json.dumps(p,indent=2)+'\n').encode()
for p in R.glob('check*'):
 if p.is_file():files['SOURCE/sd-mod-session/'+p.name]=p.read_bytes()
for p in R.glob('verify*.py'):files['SOURCE/sd-mod-session/'+p.name]=p.read_bytes()
files['SOURCE/sd-mod-session/build_mixer_r27r.py']=(R/'build_mixer_r27r.py').read_bytes()
# Replace candidate documentation and stale source metadata with the release snapshot.
for name in list(files):
 if name.startswith(('docs/','SOURCE/')) or name.startswith('README') or name.startswith('CHANGES') or name in ('CHANGELOG.md','NOTICE.md','LICENSE'):
  del files[name]
for p in (R.parent/'docs').rglob('*'):
 if p.is_file():files[p.relative_to(R.parent).as_posix()]=p.read_bytes()
for name in ('README.md','README.ru.md','README.es.md','CHANGELOG.md','NOTICE.md','LICENSE'):
 files[name]=(R.parent/name).read_bytes()
files['README_RU.md']=files['README.ru.md']
files['CHANGES.ru.txt']=(R.parent/'docs/RELEASE_NOTES-r32c.ru.md').read_bytes()
files['autorun/PIANO-TEST-README.ru.txt']=files['CHANGES.ru.txt']
tracked=subprocess.check_output([GIT,'ls-files','-z'],cwd=R.parent).decode().split('\0')
for name in tracked:
 if not name or not name.startswith(('sd-mod-session/','installer/')):continue
 p=R.parent/name
 if p.is_file():files['SOURCE/'+name]=p.read_bytes()
for name,p in checks.items():files['SOURCE/verification/'+name+'.json']=(json.dumps(p,indent=2)+'\n').encode()
files['SOURCE/verification/bootstrap.log']=(R/'build/r32c/bootstrap.log').read_bytes()
files['SOURCE/verification/phone-routes.log']=(R/'build/r32c/phone-routes.log').read_bytes()
commit=subprocess.check_output([GIT,'rev-parse','HEAD'],cwd=R.parent).decode().strip()
assert not subprocess.check_output([GIT,'status','--porcelain'],cwd=R.parent).strip(),'Commit the release snapshot before packaging'
files['SOURCE/verification/source-commit.txt']=(commit+'\n').encode()
files['SOURCE/verification/build.json']=(json.dumps(proof,indent=2)+'\n').encode()
# Generated public hook headers are required for rebuilding but ignored in Git.
for name in ('build/r23a/build-info.json','build/phone_hooks.h','build/pad_lighting_project.h','build/tab_screens.h'):
 files['SOURCE/sd-mod-session/'+name]=(R/name).read_bytes()
for p in (R/'src').rglob('*'):
 if p.is_file():files['SOURCE/sd-mod-session/'+p.relative_to(R).as_posix()]=p.read_bytes()
assert checks['hs-bundle']['binaries_sha256']==checks['hs-visual']['binaries_sha256']
assert sha(files['autorun/hs-addon.so'])==checks['hs-bundle']['binaries_sha256']['addon.so']
assert sha(files['autorun/hs-fx-ladspa.so'])==checks['hs-bundle']['binaries_sha256']['hs-fx-ladspa.so']
ergonomics=json.loads((ROOT/'hs-private/bundle-review/ergonomics-verification.json').read_text())
assert ergonomics['passed'] and ergonomics['binaries_sha256']==checks['hs-bundle']['binaries_sha256']
files['SOURCE/verification/hs-ergonomics.json']=(json.dumps(ergonomics,indent=2)+'\n').encode()
normal=O/('am-mod-'+VERSION+'.zip');write_zip(normal,files)
assert Package.from_file(normal).revision==VERSION
payload={n[8:]:b for n,b in files.items() if n.startswith('autorun/')}
assert len(payload)==93
for name,data in payload.items():
 if name not in {'PIANO-TEST-README.ru.txt','phone-input.so','boot-splash','mod-launcher.sh','autorun.sh','autorun.json','autorun.check','sampleboot.txt','dsb-record.txt'}:assert data==old['autorun/'+name],name
packages={normal.name:sha(normal.read_bytes())}
for suffix,prefix in [('sampleboot','autorun/mods/'+MODULE+'/'),('dsb','autorun/os/'+MODULE+'/')]:
 target=O/((suffix+'-'+VERSION+'.zip') if suffix=='sampleboot' else ('dsb-'+VERSION+'.zip'))
 write_zip(target,{prefix+n[8:] if n.startswith('autorun/') else n:b for n,b in files.items()})
 packages[target.name]=sha(target.read_bytes())
report=dict(passed=True,revision=VERSION,title=TITLE,module=MODULE,base_sha256=sha(base.read_bytes()),library_sha256=sha(lib),packages=packages,payload_sha256={n:sha(b) for n,b in payload.items()},checks=list(checks),source_commit=commit,full_preload_constructor=True,exact_package_full_vm_boot_tested=False,hardware_tested=False,card_written=False,published=False)
(O/'package-verification.json').write_text(json.dumps(report,indent=2)+'\n')
(O/'SHA256SUMS.txt').write_text(''.join(h+'  '+n+'\n' for n,h in packages.items()))
print(json.dumps(dict(passed=True,files=len(payload),packages=packages),indent=2))
