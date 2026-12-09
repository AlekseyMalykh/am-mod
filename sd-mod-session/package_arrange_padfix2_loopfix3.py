"""Package aligned native EventList/Sequence loop periods after event publication; no card writes or publication."""
from pathlib import Path
import hashlib,json,subprocess,sys,zipfile
R=Path(__file__).resolve().parent
ROOT=Path('/mnt/c/Users/Алексей/Desktop/akai mpc sample')
O=ROOT/'releases/r32d-padfix2-loopfix3'
VERSION='r32d-padfix2-loopfix3'
TITLE='Am MOD r32d-padfix2-loopfix3'
# Keep the existing prototype directory so a card update replaces it in place.
MODULE='AM-Mod-Rows3'
sha=lambda b:hashlib.sha256(b).hexdigest()
sys.path.insert(0,str(R.parent/'installer'))
from mpc_mod_installer import Package,AUTORUN_CHECK_SALT
sys.path.insert(0,str(R))
from package_piano_controls import write_zip,GIT
proof=json.loads((R/'build/r32d-padfix2-loopfix3/compile-verification.json').read_text())
assert '-DMPC_SYNTH_CHANNELS_TRIAL=1' in proof['compiler_flags']
assert proof['passed'] and '-DAM_MOD_VERSION="'+VERSION+'"' in proof['compiler_flags']
checks={'compile':proof}
names='pattern-tools arrangement-ui arrange-record-ui block-instruments arrange-audio arrange-audio-player arrangement-separate arrangement-native-material synth-tracks synth-live-native sample-record-ui native-input-isolation synth-scope synth-archive source-view2 fx-layout synth-hold piano-synth-input synth-queue synth-mixer synth-channels-live synth-solo arrange-pcm-clock source-control2 arrange-midi-take levels-toggle-native sample-record-loop mixer-session piano-roll transport-clock arrange-preflight'.split()
for name in names:
 checks[name]=json.loads((R/'build'/name/'verification.json').read_text())
for name,p in checks.items():
 assert p['passed'],name
 for f,h in p['sources_sha256'].items():assert sha((R/f).read_bytes())==h,(name,f)
base=ROOT/'releases/r32c/am-mod-r32c.zip'
assert sha(base.read_bytes())=='ad35d0d28a08225678f954e34a346fdc2926fa9db80376431748e52ab35f26cb'
with zipfile.ZipFile(base) as z:
 assert z.testzip() is None
 files={n:z.read(n) for n in z.namelist() if not n.endswith('/')}
old=dict(files)
lib=(R/'build/r32d-padfix2-loopfix3/phone-input.so').read_bytes()
assert sha(lib)==proof['library_sha256'] and VERSION.encode() in lib
assert sha(lib)=='d7bde03008164028ab20f141e926a504aceb9fddeed2475c143bb34c868ff76d'
O.mkdir(parents=True,exist_ok=True)
assert not any(O.iterdir()), f"Output directory is not empty: {O}"
splash=R/'build/r32d-padfix2-loopfix3/boot-splash'
subprocess.run(['aarch64-linux-gnu-gcc','-std=c11','-O2','-static','-Wall','-Wextra','-Werror','-DAM_MOD_VERSION="'+VERSION+'"','src/early_drm_splash.c','-o',str(splash)],cwd=R,check=True)
launcher=files['autorun/mod-launcher.sh']
for name,data in [('phone-input.so',lib),('boot-splash',splash.read_bytes())]:
 key='autorun/'+name;previous=sha(files[key]).encode()
 assert launcher.count(previous)==(2 if name=='boot-splash' else 1)
 launcher=launcher.replace(previous,sha(data).encode());files[key]=data
files['autorun/mod-launcher.sh']=launcher
entry=files['autorun/autorun.sh'];previous=sha(old['autorun/mod-launcher.sh']).encode()
assert entry.count(previous)==1 and entry.count(b'ENTRY_BEGIN revision=r32c')==1
entry=entry.replace(previous,sha(launcher).encode()).replace(b'ENTRY_BEGIN revision=r32c',b'ENTRY_BEGIN revision='+VERSION.encode())
files['autorun/autorun.sh']=entry
manifest=json.loads(files['autorun/autorun.json']);manifest['value0']['scripts'][0]['message']=TITLE
files['autorun/autorun.json']=(json.dumps(manifest,indent=2)+'\n').encode()
files['autorun/autorun.check']=sha(files['autorun/autorun.json']+entry+AUTORUN_CHECK_SALT).encode()
for name in ['autorun/sampleboot.txt','autorun/dsb-record.txt']:
 if name in files:
  lines=files[name].replace(b'Am MOD r32c',TITLE.encode()).replace(b'AM-Mod-r32c',MODULE.encode()).splitlines()
  lines[0]=TITLE.encode()
  if name.endswith('dsb-record.txt') and len(lines)>1:lines[1]=VERSION.encode()
  files[name]=b'\n'.join(lines)+b'\n'
for name in ['autorun/autorun.sh','autorun/mod-launcher.sh']:
 subprocess.run(['sh','-n'],input=files[name],check=True)
for name in list(files):
 if name.startswith('SOURCE/verification/') or name.startswith('SOURCE/sd-mod-session/src/'):del files[name]
for p in (R/'src').rglob('*'):
 if p.is_file():files['SOURCE/sd-mod-session/'+p.relative_to(R).as_posix()]=p.read_bytes()
files['SOURCE/sd-mod-session/package_arrange_padfix2_loopfix3.py']=Path(__file__).read_bytes()
for name,path in {
 'native-boundaries-arm.log':'build/transport-clock/arm.log',
 'native-boundaries-ubsan.log':'build/transport-clock/arm-ubsan.log',
 'arrange-record-arm.log':'build/arrange-record-ui/arm.log',
 'arrange-record-ubsan.log':'build/arrange-record-ui/arm-ubsan.log',
 'preservation.json':str(ROOT/'analysis/loopfix3/preservation.json'),
 'loopfix2-hardware-evidence.json':str(ROOT/'analysis/loopfix2-audio-stops/evidence.json'),
 'pcm-long-loop-arm.log':'build/arrange-audio-player/arm.log',
 'pcm-long-loop-ubsan.log':'build/arrange-audio-player/arm-ubsan.log',
 'diag2-evidence.json':str(ROOT/'analysis/arrange-loop-fix3/diag2-evidence.json'),
}.items():files['SOURCE/verification/loopfix3/'+name]=(R/path).read_bytes()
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
files['CHANGES.ru.txt']=(R.parent/'docs/ARRANGE_LOOPFIX3.ru.md').read_bytes()
for name in ('README_RU.md','README.ru.md'):
 files[name]=files['CHANGES.ru.txt']
files['README.md']=b'# Am MOD r32d-padfix2-loopfix3\n\nNative EventList modulo period aligned with Sequence Loop after event publication. Retains corrected Loop position and Continue entry. Adds actual EventList/Sequence consumer regression and long PCM loop coverage. Active Loop edge highlighting retained. Hardware acceptance pending. Not for publication. See docs/ARRANGE_LOOPFIX3.ru.md.\n'

files.pop('README.es.md',None)
files['autorun/PIANO-TEST-README.ru.txt']=files['CHANGES.ru.txt']
tracked=subprocess.check_output([GIT,'ls-files','-z'],cwd=R.parent).decode().split('\0')
for name in tracked:
 if not name or not name.startswith(('sd-mod-session/','installer/')):continue
 p=R.parent/name
 if p.is_file():files['SOURCE/'+name]=p.read_bytes()
for name,p in checks.items():files['SOURCE/verification/'+name+'.json']=(json.dumps(p,indent=2)+'\n').encode()
files['SOURCE/verification/bootstrap.log']=(R/'build/r32d-padfix2-loopfix3/bootstrap.log').read_bytes()
files['SOURCE/verification/phone-routes.log']=(R/'build/r32d-padfix2-loopfix3/phone-routes.log').read_bytes()
commit=subprocess.check_output([GIT,'rev-parse','HEAD'],cwd=R.parent).decode().strip()
dirty=bool(subprocess.check_output([GIT,'status','--porcelain'],cwd=R.parent).strip())
files['SOURCE/verification/source-changes.patch']=subprocess.check_output([GIT,'diff','--binary','HEAD'],cwd=R.parent)
files['SOURCE/sd-mod-session/package_block_instruments2.py']=(R/'package_block_instruments2.py').read_bytes()
files['SOURCE/verification/source-base-commit.txt']=(commit+'\n').encode()
files['SOURCE/verification/build.json']=(json.dumps(proof,indent=2)+'\n').encode()
# Generated public hook headers are required for rebuilding but ignored in Git.
for name in ('build/r23a/build-info.json','build/phone_hooks.h','build/pad_lighting_project.h','build/tab_screens.h'):
 files['SOURCE/sd-mod-session/'+name]=(R/name).read_bytes()
for p in (R/'src').rglob('*'):
 if p.is_file():files['SOURCE/sd-mod-session/'+p.relative_to(R).as_posix()]=p.read_bytes()
# Author FX binaries are retained byte-for-byte from the pinned public r32c package.
files['SOURCE/verification/r32c-fx-provenance.json']=(json.dumps({n:sha(files['autorun/'+n]) for n in ('hs-addon.so','hs-fx-ladspa.so')},indent=2)+'\n').encode()
files['SOURCE/sd-mod-session/package_arrange_padfix2_loopfix3.py']=Path(__file__).read_bytes()
for p in R.glob('check*'):
 if p.is_file():files['SOURCE/sd-mod-session/'+p.name]=p.read_bytes()
for p in R.glob('verify*.py'):files['SOURCE/sd-mod-session/'+p.name]=p.read_bytes()
for name,path in {
 'native-boundaries-arm.log':'build/transport-clock/arm.log',
 'native-boundaries-ubsan.log':'build/transport-clock/arm-ubsan.log',
 'arrange-record-arm.log':'build/arrange-record-ui/arm.log',
 'arrange-record-ubsan.log':'build/arrange-record-ui/arm-ubsan.log',
 'preservation.json':str(ROOT/'analysis/loopfix3/preservation.json'),
 'loopfix2-hardware-evidence.json':str(ROOT/'analysis/loopfix2-audio-stops/evidence.json'),
 'pcm-long-loop-arm.log':'build/arrange-audio-player/arm.log',
 'pcm-long-loop-ubsan.log':'build/arrange-audio-player/arm-ubsan.log',
}.items():files['SOURCE/verification/loopfix3/'+name]=(R/path).read_bytes()
snapshot={n:sha(b) for n,b in files.items() if n.startswith('SOURCE/')}
files['SOURCE/verification/source-snapshot.json']=(json.dumps(dict(base_commit=commit,working_tree_modified=dirty,files_sha256=snapshot),indent=2)+'\n').encode()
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
for name in packages:
 target=O/name
 assert Package.from_file(target).revision==VERSION
 prefix='autorun/mods/'+MODULE+'/' if name.startswith('sampleboot-') else 'autorun/os/'+MODULE+'/' if name.startswith('dsb-') else 'autorun/'
 with zipfile.ZipFile(target) as z:
  assert z.testzip() is None,name
  for path,data in payload.items():assert sha(z.read(prefix+path))==sha(data),(name,path)
  for path,h in snapshot.items():assert sha(z.read(path))==h,(name,path)
  assert sha(z.read(prefix+'phone-input.so'))==proof['library_sha256'],name
report=dict(passed=True,revision=VERSION,title=TITLE,module=MODULE,base_sha256=sha(base.read_bytes()),library_sha256=sha(lib),packages=packages,payload_sha256={n:sha(b) for n,b in payload.items()},checks=list(checks),source_base_commit=commit,working_tree_modified=dirty,source_snapshot_sha256=sha(files['SOURCE/verification/source-snapshot.json']),full_preload_constructor=True,exact_package_full_vm_boot_tested=False,hardware_tested=False,card_written=False,published=False,prototype=True)
(O/'package-verification.json').write_text(json.dumps(report,indent=2)+'\n')
(O/'SHA256SUMS.txt').write_text(''.join(h+'  '+n+'\n' for n,h in packages.items()))
print(json.dumps(dict(passed=True,files=len(payload),packages=packages),indent=2))
