"""FIX3 over exact FIX2; network-only change, compiled libraries preserved."""
from pathlib import Path
import hashlib,json,subprocess,zipfile
R=Path(__file__).resolve().parents[1];O=R/'out/mix3-ready';O.mkdir(exist_ok=True)
sha=lambda b:hashlib.sha256(b).hexdigest()
old=json.loads((R/'out/mix2-ready/verification.json').read_text())
base=R/'out/mix2-ready/am-mod-legacy14-mix1-private.zip'
assert sha(base.read_bytes())==old['zip_sha256']
prefix='autorun/mods/'+old['module']+'/'
with zipfile.ZipFile(base) as z:
 assert z.testzip() is None
 files={n:z.read(prefix+n) for n in old['payload_sha256']}
for n,h in old['payload_sha256'].items():assert sha(files[n])==h,n
before=dict(files)
usb=files['usb-mode.sh'].decode()
helper=(R/'research/mpc_mix_network.inc.sh').read_text()
assert usb.count('case "${1:-}" in')==1
usb=usb.replace('case "${1:-}" in',helper+'\ncase "${1:-}" in')
start=usb.index('    if [ "$mix_profile" = 1 ]; then',usb.index(' prepare)'))
end=usb.index('        exit 0\n    fi',start)
usb=usb[:start]+'''        if [ "$mix_profile" = 1 ]; then
            am_mix_network_prepare || refuse MPC_MIX_NETWORK_CONFIG
        fi
'''+usb[end:]
assert usb.count(' restore)\n')==1
usb=usb.replace(' restore)\n',' restore)\n    am_mix_network_restore || refuse MPC_MIX_NETWORK_OWNERSHIP\n')
files['usb-mode.sh']=usb.encode()
def propagate(parent,child):
 a=sha(before[child]).encode();b=sha(files[child]).encode()
 assert a in files[parent],(parent,child)
 files[parent]=files[parent].replace(a,b)
propagate('mod-launcher.sh','usb-mode.sh')
launcher=files['mod-launcher.sh'].decode()
needle="        echo '--- Host USB IPv4 ---'"
assert launcher.count(needle)==1
launcher=launcher.replace(needle,'''        echo '--- MPC Mix RAM network configuration ---'
        cat /run/systemd/network/10-am-mpcmix-usb.network 2>&1 || true
        ip -details link show usb0 2>&1 || true
        networkctl status usb0 --no-pager 2>&1 || true
'''+needle)
files['mod-launcher.sh']=launcher.encode()
propagate('legacy-entry.sh','mod-launcher.sh');propagate('autorun.sh','legacy-entry.sh')
meta=json.loads(files['autorun.json']);meta['value0']['scripts'][0]['message']='FW 1.4 | MIX1 FIX3'
files['autorun.json']=(json.dumps(meta,indent=2)+'\n').encode();files['sampleboot.txt']=b'FW 1.4 | MIX1 FIX3\n'
files['autorun.check']=sha(files['autorun.json']+files['autorun.sh']+b'f7bed1c9-7e90-4731-9194-c996666b4331').encode()
for n,b in files.items():
 if n.endswith('.sh'):subprocess.run(['sh','-n'],input=b,check=True)
 (O/n).write_bytes(b)
target=O/'am-mod-legacy14-mix1-private.zip'
with zipfile.ZipFile(target,'w',zipfile.ZIP_DEFLATED) as z:
 for n,b in files.items():z.writestr(prefix+n,b)
with zipfile.ZipFile(target) as z:
 assert z.testzip() is None
 for n,b in files.items():assert sha(z.read(prefix+n))==sha(b)
for n in ('phone-input.so','mpc-mix-bridge.so','mpc-mix-broker'):assert files[n]==before[n]
proof={**old,'zip_sha256':sha(target.read_bytes()),'payload_sha256':{n:sha(b) for n,b in files.items()},'installed':False,'fix':3,'compiled_libraries_unchanged':True,'network_helper_sha256':sha(helper.encode())}
proof.pop('usb_network_checks_sha256',None)
(O/'verification.json').write_text(json.dumps(proof,indent=2)+'\n')
print('PASS FIX3 package: 101 SHA/CRC; all compiled libraries unchanged',proof['zip_sha256'])
