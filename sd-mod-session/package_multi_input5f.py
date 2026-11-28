"""Package stage 3 over pinned r31a; no card writes or publication."""
from pathlib import Path,PurePosixPath
import argparse,hashlib,json,subprocess,sys,tempfile,zipfile
R=Path(__file__).resolve().parent;B=R/'build/multi-input-r5f';VERSION='r31a-input5f'
sha=lambda data:hashlib.sha256(data).hexdigest()

def write_zip(path,files):
 with zipfile.ZipFile(path,'w',zipfile.ZIP_DEFLATED) as z:
  for name,data in sorted(files.items()):
   p=PurePosixPath(name);assert not p.is_absolute() and '..' not in p.parts and '\\' not in name
   item=zipfile.ZipInfo(name);item.compress_type=zipfile.ZIP_DEFLATED
   item.external_attr=(0o100755 if name.endswith('.sh') or p.name in ('apply-session','stage-data','temp-workspace','boot-splash') else 0o100644)<<16
   z.writestr(item,data)
 with zipfile.ZipFile(path) as z:assert z.testzip() is None and len(z.namelist())==len(set(z.namelist()))

def main():
 parser=argparse.ArgumentParser();parser.add_argument('--base',required=True,type=Path);parser.add_argument('--output',type=Path,default=B/'package');a=parser.parse_args();a.output.mkdir(parents=True,exist_ok=True)
 assert sha(a.base.read_bytes())=='fc1f89ccb49768dbe202fed2dc25142d9aebfac14131cad3ee53dc898c778203','Requires exact published r31a ZIP'
 proofs={}
 for label,path in [('build',B/'compile-verification.json'),('sources',R/'build/source-control2/verification.json'),('master',R/'build/source-native2/verification.json'),('routing',R/'build/source-routing/verification.json'),('source-eq',R/'build/source-spectrum/verification.json'),('input-eq',R/'build/input-eq-spectrum/verification.json'),('view',R/'build/source-view2/verification.json'),('archive',R/'build/mixer-archive/verification.json'),('model',R/'build/mixer-model/verification.json'),('legacy-rear',R/'build/rear-mix-input-fx/verification.json'),('mixer',R/'build/mixer-step1/verification.json'),('record-core',R/'build/sample-record/verification.json'),('record-ui',R/'build/sample-record-ui/verification.json'),('record-native',R/'build/sample-record-native/verification.json'),('pad-group',R/'build/pad-commit-group/verification.json'),('arrangement',R/'build/arrangement/verification.json'),('arrange-audio',R/'build/arrange-audio/verification.json'),('audio-ranges',R/'build/arrange-audio-ranges/verification.json'),('audio-cache',R/'build/arrange-audio-cache/verification.json'),('command-rtti',R/'build/command-rtti/verification.json'),('power-question',R/'build/power-button/verification.json'),('pad-history-abi',R/'build/pad-history-abi/verification.json'),('audio-refresh',R/'build/arrange-audio-refresh/verification.json'),('arrange-preflight',R/'build/arrange-preflight/verification.json'),('arrange-record-ui',R/'build/arrange-record-ui/verification.json'),('arrange-ui-regression',R/'build/arrangement-ui/verification.json'),('arrange-signature',R/'build/arrange-signature/verification.json'),('native-isolation',R/'build/native-input-isolation/verification.json'),('synth-hold',R/'build/synth-hold/verification.json'),('synth-queue',R/'build/synth-queue/verification.json')]:
  proof=json.loads(path.read_text());assert proof['passed'],label
  for name,h in proof['sources_sha256'].items():assert sha((R/name).read_bytes())==h,(label,name)
  proofs[label]=proof
 assert '-DMPC_MULTI_INPUT_STAGE1=1' in proofs['build']['compiler_flags'] and '-DMPC_MULTI_INPUT_STAGE2=1' in proofs['build']['compiler_flags']
 assert '-DMPC_MULTI_INPUT_STAGE3=1' in proofs['build']['compiler_flags']
 assert '-DMPC_MULTI_INPUT_STAGE4=1' in proofs['build']['compiler_flags']
 assert '-DMPC_MULTI_INPUT_STAGE5=1' in proofs['build']['compiler_flags']
 assert any(VERSION in flag for flag in proofs['build']['compiler_flags'])
 sys.path.insert(0,str(R.parent/'installer'));from mpc_mod_installer import Package,AUTORUN_CHECK_SALT
 with zipfile.ZipFile(a.base) as z:files={i.filename:z.read(i) for i in z.infolist() if not i.is_dir()}
 original=dict(files);launcher=files['autorun/mod-launcher.sh']
 library=(B/'phone-input.so').read_bytes();assert sha(library)==proofs['build']['library_sha256'] and VERSION.encode() in library
 splash=B/'boot-splash'
 subprocess.run(['aarch64-linux-gnu-gcc','-std=c11','-O2','-static','-Wall','-Wextra','-Werror','-DAM_MOD_VERSION="'+VERSION+'"','src/early_drm_splash.c','-o',str(splash)],cwd=R,check=True)
 for name,data in [('phone-input.so',library),('boot-splash',splash.read_bytes())]:
  old=sha(files['autorun/'+name]).encode();assert launcher.count(old)==(2 if name=='boot-splash' else 1),(name,'hash chain')
  launcher=launcher.replace(old,sha(data).encode());files['autorun/'+name]=data
 files['autorun/mod-launcher.sh']=launcher
 entry=files['autorun/autorun.sh'];old=sha(original['autorun/mod-launcher.sh']).encode();assert entry.count(old)==1
 entry=entry.replace(old,sha(launcher).encode());assert entry.count(b'ENTRY_BEGIN revision=r31a')==1
 files['autorun/autorun.sh']=entry.replace(b'ENTRY_BEGIN revision=r31a',('ENTRY_BEGIN revision='+VERSION).encode())
 manifest=json.loads(files['autorun/autorun.json']);manifest['value0']['scripts'][0]['message']='Am MOD '+VERSION+' - Input Test 5f'
 files['autorun/autorun.json']=(json.dumps(manifest,indent=2)+'\n').encode()
 files['autorun/autorun.check']=sha(files['autorun/autorun.json']+files['autorun/autorun.sh']+AUTORUN_CHECK_SALT).encode()
 files['autorun/sampleboot.txt']=b'Am MOD Input Test 5f\n'
 readme=(R/'MULTI_INPUT_STAGE5F_RU.md').read_bytes();files['README.ru.md']=readme
 files['docs/MULTI_INPUT_STAGE5A_RU.md']=(R/'MULTI_INPUT_STAGE5A_RU.md').read_bytes()
 files['docs/MULTI_INPUT_STAGE4_RU.md']=(R/'MULTI_INPUT_STAGE4_RU.md').read_bytes()
 files['README.md']=b'# Am MOD r31a-input5f - Input Test 5f\n\nExperimental simultaneous Sample Record: Synth and selected Mic/Rear/USB Stereo or Split. One synchronized stereo WAV per unique target pad; Dry, Source FX or complete Track FX taps. B2 To Seq. Includes Input Test 2b mixer layout/FX and EQ spectrum fix. Adds Arrange Record with persisted AAR2 audio clips and regenerated Seq 128 playback. Adds minimized Arrange capture with real input meters, growing clip previews and optional Follow. Skips missing audio with a warning, reserves original audio pads for automatic recording destinations and gives native Power dialogs priority over recording controls. Fixes native Undo coalescer crash after recording (missing command RTTI prefix) and adds visible B2 Minimize in Arrange Record. Checks event/routing/length/list/replacement failures before Extract allocation and avoids recorder-reserved cached pads. Adds AAR3 nondestructive trim/split/join and cursor playback via native Extract into additional free pads; prepared ranges consume pads/memory, FX refresh before each new playback/export without new PCM, no automatic cache cleanup or time stretch. Fixes destination signature length calculation for 6/8. Fixes Hold re-press, synth Mic Off monitoring, all target-pad lights and explicit Shift+DATA arm. Adds native dry-monitor isolation, B1 Record Synth (default Off), default Stereo and automatic free-pad targets. Stereo Balance is unchanged. Not hardware verified. See README.ru.md.\n'
 files['docs/MULTI_INPUT_PLAN.ru.md']=(R.parent/'docs/MULTI_INPUT_PLAN.ru.md').read_bytes()
 for name in ('autorun.sh','mod-launcher.sh'):subprocess.run(['sh','-n','/dev/stdin'],input=files['autorun/'+name],check=True)
 source_prefix='SOURCE/'+VERSION+'/'
 # Ship current owned source, including headers and local build/test recipes.
 for path in (R/'src').rglob('*'):
  if path.is_file():files[source_prefix+path.relative_to(R).as_posix()]=path.read_bytes()
 for pattern in ('*.py','check*.c','check*.cc','check*.S','check*.inc'):
  for path in R.glob(pattern):files[source_prefix+path.name]=path.read_bytes()
 for name in ('MULTI_INPUT_STAGE5F_RU.md','build/r23a/build-info.json','build/phone_hooks.h','build/pad_lighting_project.h'):
  files[source_prefix+name]=(R/name).read_bytes()
 for name in ('LICENSE','NOTICE.md'):files[source_prefix+name]=(R.parent/name).read_bytes()
 for label,proof in proofs.items():files[source_prefix+'verification/'+label+'.json']=(json.dumps(proof,indent=2)+'\n').encode()
 baseline=json.loads((R/'build/source-regression-baseline.json').read_text());assert baseline['preexisting']
 files[source_prefix+'verification/known-baseline-failure.json']=(json.dumps(baseline,indent=2)+'\n').encode()
 files[source_prefix+'verification/bootstrap.log']=(B/'bootstrap.log').read_bytes()
 normal=a.output/('am-mod-'+VERSION+'.zip');write_zip(normal,files)
 pkg=Package.from_file(normal);assert pkg.revision==VERSION
 # A second, isolated module for an already installed SampleBoot. Its archive
 # does not contain the bootloader's root files or the stable AM-Mod module.
 prefix='autorun/mods/AM-Mod-Input-Test5f/'
 isolated={prefix+name[8:]:data for name,data in files.items() if name.startswith('autorun/')}
 isolated.update({name:data for name,data in files.items() if not name.startswith('autorun/')})
 isolated['INSTALL-Input-Test5f.txt']=('SampleBoot: unpack into the card root. A separate '+prefix+' module appears; select Am MOD Input Test 5f. Do not use the normal installer for this nested package. Existing bootloader and stable AM-Mod files are preserved.\n').encode()
 nested=a.output/('am-mod-'+VERSION+'-sampleboot.zip');write_zip(nested,isolated)
 with tempfile.TemporaryDirectory(prefix='input-coexist-',dir=B) as tmp:
  root=Path(tmp);sentinels={'autorun/autorun.sh':b'bootloader root','autorun/mods/AM-Mod/autorun.sh':b'stable module'}
  for name,data in sentinels.items():p=root/name;p.parent.mkdir(parents=True,exist_ok=True);p.write_bytes(data)
  with zipfile.ZipFile(nested) as z:z.extractall(root)
  for name,data in sentinels.items():assert (root/name).read_bytes()==data
  for name,data in isolated.items():assert (root/name).read_bytes()==data
 changed=[name[8:] for name in files if name.startswith('autorun/') and files[name]!=original.get(name)]
 report=dict(passed=True,revision=VERSION,base='r31a',base_sha256=sha(a.base.read_bytes()),library_sha256=sha(library),changed_payload=changed,packages={normal.name:sha(normal.read_bytes()),nested.name:sha(nested.read_bytes())},targeted_checks={name:proof.get('checks',[]) for name,proof in proofs.items() if name!='build'},known_preexisting_regression=baseline,source_hashes_verified=True,full_preload=True,sampleboot_coexistence_fixture=True,hardware_tested=False,card_written=False,published=False)
 (a.output/'package-verification.json').write_text(json.dumps(report,ensure_ascii=False,indent=2)+'\n')
 (a.output/'SHA256SUMS.txt').write_text(''.join(h+'  '+name+'\n' for name,h in report['packages'].items()))
 (a.output/'README.ru.md').write_bytes(readme)
 print(json.dumps(report,ensure_ascii=False,indent=2))

if __name__=='__main__':main()
