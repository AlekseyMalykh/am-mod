"""Private EXPORT1 candidate based on accepted MIX1 FIX3. No card writes."""
from pathlib import Path
import hashlib,json,subprocess,zipfile
R=Path(__file__).resolve().parents[1];O=R/'out/export1-ready';B=R/'out/r32e1-export1';O.mkdir(exist_ok=True)
sha=lambda b:hashlib.sha256(b).hexdigest()
build=json.loads((B/'verification.json').read_text());assert build['passed'] and build['version']=='r32e1-export1'
checks=json.loads((R/'out/export1-checks/verification.json').read_text());assert checks['passed']
arrange=json.loads((R/'sd-mod-session/build/arrangement-ui/verification.json').read_text());assert arrange['passed']
for n,h in checks['sources_sha256'].items():assert sha((R/n).read_bytes())==h,n
for n,h in build['sources_sha256'].items():assert sha((B/'source/sd-mod-session'/n).read_bytes())==h,n
for n in ('src/phone_native.c','src/song_ui.c'):assert (R/'sd-mod-session'/n).read_bytes()==(B/'source/sd-mod-session'/n).read_bytes()
old=json.loads((R/'out/mix3-ready/verification.json').read_text());base=R/'out/mix3-ready/am-mod-legacy14-mix1-private.zip'
assert sha(base.read_bytes())==old['zip_sha256']
prefix='autorun/mods/'+old['module']+'/'
with zipfile.ZipFile(base) as z:
 assert z.testzip() is None
 files={n:z.read(prefix+n) for n in old['payload_sha256']}
for n,h in old['payload_sha256'].items():assert sha(files[n])==h,n
before=dict(files);files['phone-input.so']=(B/'phone-input.so').read_bytes()
assert sha(files['phone-input.so'])==build['library_sha256']
def propagate(parent,child):
 a=sha(before[child]).encode();b=sha(files[child]).encode()
 assert a in files[parent],(parent,child);files[parent]=files[parent].replace(a,b)
propagate('legacy14-preflight.sh','phone-input.so')
propagate('mod-launcher.sh','phone-input.so');propagate('mod-launcher.sh','legacy14-preflight.sh')
propagate('legacy-entry.sh','mod-launcher.sh');propagate('autorun.sh','legacy-entry.sh')
module='AM-Mod-r32e1-Legacy14-Export1';label='FW 1.4 | EXPORT1 + Mix'
meta=json.loads(files['autorun.json']);meta['value0']['scripts'][0]['message']=label
files['autorun.json']=(json.dumps(meta,indent=2)+'\n').encode();files['sampleboot.txt']=(label+'\n').encode()
files['autorun.check']=sha(files['autorun.json']+files['autorun.sh']+b'f7bed1c9-7e90-4731-9194-c996666b4331').encode()
for n,b in files.items():
 if n.endswith('.sh'):subprocess.run(['sh','-n'],input=b,check=True)
 (O/n).write_bytes(b)
for n in ('usb-mode.sh','mpc-mix-bridge.so','mpc-mix-broker'):assert files[n]==before[n]
assert b'PrivateNetwork=yes' in files['mod-launcher.sh']
target=O/'am-mod-legacy14-export1-private.zip'
with zipfile.ZipFile(target,'w',zipfile.ZIP_DEFLATED) as z:
 for n,b in files.items():z.writestr('autorun/mods/'+module+'/'+n,b)
with zipfile.ZipFile(target) as z:
 assert z.testzip() is None
 for n,b in files.items():assert sha(z.read('autorun/mods/'+module+'/'+n))==sha(b)
proof=dict(passed=True,module=module,label=label,base_zip_sha256=old['zip_sha256'],zip_sha256=sha(target.read_bytes()),library_sha256=build['library_sha256'],payload_sha256={n:sha(b) for n,b in files.items()},mix_fix3_network_and_bridge_preserved=True,hardware_tested=False,installed=False,checks_sha256=sha((R/'out/export1-checks/verification.json').read_bytes()),arrange_checks_sha256=sha((R/'sd-mod-session/build/arrangement-ui/verification.json').read_bytes()))
(O/'verification.json').write_text(json.dumps(proof,indent=2)+'\n')
print('PASS EXPORT1 package CRC and',len(files),'payload SHA',proof['zip_sha256'])
