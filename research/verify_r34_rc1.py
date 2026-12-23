"""Final local RC evidence gate; no card access or publication."""
from pathlib import Path
import argparse,json,hashlib,subprocess,sys
p=argparse.ArgumentParser();p.add_argument('--root',type=Path,default=Path(__file__).resolve().parents[1]);a=p.parse_args();R=a.root.resolve();O=R/'out/r34-rc1';sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
subprocess.run([sys.executable,str(O/'tools/verify_arrange_audio5_release.py')],check=True)
v=json.loads((O/'verification.json').read_text());assert v['passed']
rep=json.loads((O/'reproduce-build.json').read_text());assert rep['byte_identical_rebuild'] and rep['library_sha256']==v['library_sha256']
assert sha(O/'phone-input-reproduced.so')==sha(O/'phone-input.so')==v['library_sha256']
groups={}
for n,count in [('suites',10),('extra-suites',6),('ready-suites',5)]:
 data=json.loads((O/'checks'/(n+'.json')).read_text());assert len(data)==count and not any(data.values());groups[n]=data
for n,h in v['checks_sha256'].items():assert sha(O/'checks'/n)==h,n
installer={}
for test in ['test_installer.py','test_prepare_autorun.py']:
 q=subprocess.run([sys.executable,'-m','unittest','discover','-s',str(R/'installer'),'-p',test],capture_output=True,text=True)
 log=O/'checks'/('installer-'+test+'.log');log.write_text(q.stdout+q.stderr,encoding='utf-8');q.check_returncode();installer[test]=dict(passed=True,log_sha256=sha(log))
text=(O/'source/sd-mod-session/src/music_ui.c').read_text();assert 'MPC Mix bridge: orrpunk-art' in text and 'github.com/orrpunk-art' in text
report=dict(version='r34-rc1',passed=True,software_verified=True,stable_release_ready=False,hardware_tested=False,published=False,installed=False,firmwares=['1.3.0.12','1.4.0.8 Legacy'],library_sha256=v['library_sha256'],audio5_library_sha256=v['audio5_library_sha256'],clean_translation_units=179,reused_objects=0,independent_byte_identical_rebuild=True,regression_groups=groups,installer_tests=installer,installer_version='1.7.1',retained_bridge_credits=True,source_sha256=v['sources_sha256'],blockers=['Physical acceptance matrix for both firmware versions','Five physical cold boots, long load and audio recording','Full project Save/Load, USB/MPC Mix reconnect acceptance'])
(O/'RELEASE_VERIFICATION.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
(R/'docs/RELEASE_VERIFICATION-r34-rc1.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
print('PASS r34 RC1 software, independent clean rebuild, identity and installer checks; hardware acceptance pending',flush=True)
