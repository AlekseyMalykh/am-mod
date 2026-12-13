"""Package the checked BLOCK1 library over the exact accepted START1 wrapper."""
import hashlib
import json
from pathlib import Path
import subprocess
import zipfile

ROOT=Path(__file__).resolve().parents[1];SRC=ROOT/'sd-mod-session';BUILD=ROOT/'out/r32e1-block1-ready';OUT=ROOT/'out/block1-ready'
BASE=ROOT/'out/startup1-candidate/am-mod-legacy14-start1-private.zip'
MODULE='AM-Mod-r32e1-Legacy14-Block1'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
digest=lambda b:hashlib.sha256(b).hexdigest()
assert sha(BASE)=='e5eaa78aefc1a01d284a2306f8291af0aae0d39ecbbe90ae3d530dceb0056722'
full=json.loads((BUILD/'verification.json').read_text())
assert full['passed'] and full['full_preload_constructor'] and full['version']=='r32e1-block1'
assert sha(BUILD/'phone-input.so')==full['library_sha256']
for n,h in full['sources_sha256'].items():assert sha(BUILD/'source/sd-mod-session'/n)==h,n
for compiled in (BUILD/'source/sd-mod-session/src').rglob('*'):
    if not compiled.is_file() or compiled.name=='early_drm_splash.c':continue
    current=SRC/'src'/compiled.relative_to(BUILD/'source/sd-mod-session/src')
    assert current.read_bytes().replace(b'\r\n',b'\n')==compiled.read_bytes().replace(b'\r\n',b'\n'),current
checks={}
for suite in ('pattern-tools','arrange-record-ui'):
    report=SRC/'build'/suite/'verification.json';data=json.loads(report.read_text())
    assert data['passed'] and data['checks']
    if suite=='pattern-tools':assert {'host','host-asan','arm','arm-ubsan','ui','ui-ubsan','pattern-rgb','pattern-rgb-ubsan'}<=set(data['checks'])
    for n,h in data['sources_sha256'].items():assert sha(SRC/n)==h,(suite,n)
    checks[suite]=dict(checks=data['checks'],report_sha256=sha(report))
for mode in ('host','host-asan','arm','arm-ubsan'):
    assert 'PASS block editing Store:' in (SRC/'build/pattern-tools'/(mode+'.log')).read_text(),mode
    assert 'PASS clip-window Store:' in (SRC/'build/pattern-tools'/(mode+'.log')).read_text(),mode
for mode in ('ui','ui-ubsan'):
    assert 'PASS clip-window Piano Roll:' in (SRC/'build/pattern-tools'/(mode+'.log')).read_text(),mode
for mode in ('arm','arm-ubsan'):
    assert 'PASS block edit UI:' in (SRC/'build/arrange-record-ui'/(mode+'.log')).read_text(),mode
paste=ROOT/'out/block-paste-ui/verification.json';data=json.loads(paste.read_text());assert data['passed'] and len(data['checks'])==2
assert data['overlap_refusal_message']
assert data['pattern_suite_sha256']==sha(SRC/'build/pattern-tools/verification.json')
for n,h in data['sources_sha256'].items():assert sha(SRC/n)==h,n
checks['clip-paste-ui']=dict(checks=data['checks'],report_sha256=sha(paste))
start=ROOT/'out/r32e1-start1/source/sd-mod-session/src';compiled=BUILD/'source/sd-mod-session/src'
changed=sorted(p.name for p in compiled.iterdir() if p.is_file() and
    (not (start/p.name).exists() or p.read_bytes().replace(b'\r\n',b'\n')!=(start/p.name).read_bytes().replace(b'\r\n',b'\n')))
assert changed==sorted(['arrangement_ui.inc','pattern_tools.cc','pattern_tools.h','piano_roll_native.inc','pattern_roll.inc','arrange_join_patterns.inc','pattern_clip_window.inc','pattern_host.inc']),changed
prefix='autorun/mods/AM-Mod-r32e1-Legacy14-Start1/'
with zipfile.ZipFile(BASE) as z:
    assert z.testzip() is None
    old={n[len(prefix):]:z.read(n) for n in z.namelist() if n.startswith(prefix) and not n.endswith('/')}
assert len(old)==97
files=dict(old);files['phone-input.so']=(BUILD/'phone-input.so').read_bytes()
def replace(parent,child):
    before=digest(old[child]).encode();after=digest(files[child]).encode()
    assert before in files[parent],(parent,child)
    files[parent]=files[parent].replace(before,after)
replace('legacy14-preflight.sh','phone-input.so');replace('mod-launcher.sh','phone-input.so')
replace('mod-launcher.sh','legacy14-preflight.sh');replace('legacy-entry.sh','mod-launcher.sh');replace('autorun.sh','legacy-entry.sh')
meta=json.loads(files['autorun.json']);meta['value0']['scripts'][0]['message']='FW 1.4 | BLOCK1 edit'
files['autorun.json']=(json.dumps(meta,indent=2)+'\n').encode();files['sampleboot.txt']=b'FW 1.4 | BLOCK1 edit\n'
files['autorun.check']=digest(files['autorun.json']+files['autorun.sh']+b'f7bed1c9-7e90-4731-9194-c996666b4331').encode()
changed_payload=sorted(n for n,b in files.items() if b!=old[n])
assert changed_payload==sorted(['phone-input.so','legacy14-preflight.sh','mod-launcher.sh','legacy-entry.sh','autorun.sh','autorun.json','autorun.check','sampleboot.txt'])
for n,b in files.items():
    if n.endswith('.sh'):subprocess.run(['sh','-n'],input=b,check=True)
OUT.mkdir(exist_ok=False)
target=OUT/'am-mod-legacy14-block1-private.zip'
with zipfile.ZipFile(target,'x',zipfile.ZIP_DEFLATED) as z:
    for n,b in sorted(files.items()):z.writestr('autorun/mods/'+MODULE+'/'+n,b)
with zipfile.ZipFile(target) as z:
    assert z.testzip() is None
    for n,b in files.items():assert digest(z.read('autorun/mods/'+MODULE+'/'+n))==digest(b),n
report=dict(passed=True,module=MODULE,base_sha256=sha(BASE),library_sha256=full['library_sha256'],zip_sha256=sha(target),
    checks=checks,compile_report_sha256=sha(BUILD/'verification.json'),changed_start1_sources=changed,
    changed_payload=changed_payload,payload_sha256={n:digest(b) for n,b in files.items()},
    startup_helper_unchanged=True,usb_adapter_unchanged=True,hardware_tested=False,installed=False)
(OUT/'verification.json').write_text(json.dumps(report,indent=2)+'\n')
print('PASS BLOCK1 full compile/preload, checked suites, CRC and 97 payload:',target,sha(target))
