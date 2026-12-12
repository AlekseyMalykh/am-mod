"""Exercise exact host/legacy/library checks on firmware 1.4 in the private VM."""
import argparse
import hashlib
import importlib
import json
import os
from pathlib import Path
import subprocess
import sys

HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1];OUT=ROOT/'out/startup1-candidate'
p=argparse.ArgumentParser();p.add_argument('--lab-tools',type=Path,required=True);a=p.parse_args()
sys.path.insert(0,str(a.lab_tools));lab,_,_=importlib.import_module('qemu_lab').load_lab('1.4.0.8')
assert str(Path(lab.RUN)/'emmc.qcow2') in json.dumps(lab.qmp('query-block'))
assert str(Path(lab.RUN).parent)=='/home/user/am-startup1-vm-20261213'
remote='/run/am-start1-preflight-'+str(os.getpid())
ssh=['ssh',*lab.ssh_base(),'root@127.0.0.1']
subprocess.run([*ssh,'mkdir '+remote+' '+remote+'/autorun '+remote+'/cache'],check=True,capture_output=True)
for n in ('MPC-Sample-1.3.0.12','phone-input.so'):
    b=(OUT/'payload'/n).read_bytes()
    r=subprocess.run([*ssh,'cat > '+remote+'/autorun/'+n],input=b,capture_output=True,timeout=60)
    assert r.returncode==0,r.stderr
script='set -eu\nPATH=/usr/sbin:/usr/bin:/sbin:/bin\n'+(HERE/'hash.sh').read_text()
script+='\nR='+remote+'\nD="$R/autorun"\nstartup_hash_cache="$R/cache"\n'
script+=(OUT/'payload/legacy14-preflight.sh').read_text()
script+='''
startup_preflight "$D"
[ "$(hash '/usr/bin/MPC Sample')" = 473fb7260e597e61cc55d9d30595eb9d9aa1304ff1b88960e633ad19457dc91a ]
hash "$D/MPC-Sample-1.3.0.12" >/dev/null
hash "$D/phone-input.so" >/dev/null
[ "$(grep -c '^FULL ' "$R/cache/trace")" = 4 ]
[ "$(grep -c '^HIT ' "$R/cache/trace")" = 3 ]
echo PASS_EXACT_FIRMWARE_BASE_LIBRARY_ON_REAL_14_ROOTFS
mkdir -p "$R/MPC-Sample/Projects"
printf 'AM_USBAUDIO 2\n' > "$R/MPC-Sample/Projects/.am-mod-usb-audio"
if (startup_preflight "$D"); then exit 31; fi
echo PASS_INVALID_USB_SETTING_REFUSED
rm -f "$R/MPC-Sample/Projects/.am-mod-usb-audio"
printf corrupted-library > "$D/phone-input.so"
if (startup_preflight "$D"); then exit 32; fi
echo PASS_MUTATED_LIBRARY_REFUSED_AFTER_CACHED_PASS
cat "$R/cache/trace"
'''
(OUT/'checks/preflight-vm.sh').write_text(script)
r=subprocess.run([*ssh,'/bin/sh -s'],input=script,text=True,capture_output=True,timeout=60)
(OUT/'checks/preflight-vm.log').write_text(r.stdout+r.stderr);print(r.stdout,r.stderr)
assert r.returncode==0
assert 'PASS_MUTATED_LIBRARY_REFUSED_AFTER_CACHED_PASS' in r.stdout
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
result=dict(passed=True,physical_device=False,real_firmware_rootfs=True,vm=lab.RUN,
    prepared_sha256=sha(OUT/'prepared.json'),script_sha256=sha(OUT/'checks/preflight-vm.sh'),
    sources_sha256={str(p.relative_to(ROOT)):sha(p) for p in (HERE/'verify_vm_preflight.py',HERE/'hash.sh')})
(OUT/'preflight-vm-verification.json').write_text(json.dumps(result,indent=2)+'\n')
