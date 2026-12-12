"""Pinned private START1 candidate. Prepares/reviews locally; never writes SD."""
import argparse
import hashlib
import json
import re
from pathlib import Path
import subprocess
import zipfile
from transform import transform, once

ROOT=Path(__file__).resolve().parents[2]
OUT=ROOT/'out/startup1-candidate'
BASE=ROOT/'out/legacy14-ui2/am-mod-legacy14-ui2-private.zip'
BUILD=ROOT/'out/r32e1-start1'
MODULE='AM-Mod-r32e1-Legacy14-Start1'
sha=lambda b:hashlib.sha256(b).hexdigest()

def prepare():
    assert sha(BASE.read_bytes())=='07cdc6957a1e1c7c9172bebe4c5bccdc18cea8c9fb65d037af9e17fd6bd4a792'
    proof=json.loads((BUILD/'verification.json').read_text())
    assert proof['passed'] and proof['version']=='r32e1-start1' and proof['full_preload_constructor']
    library=(BUILD/'phone-input.so').read_bytes();assert sha(library)==proof['library_sha256']
    OUT.mkdir(parents=True,exist_ok=True)
    assert not (OUT/'package-verification.json').exists()
    helper=OUT/'boot-splash'
    subprocess.run(['aarch64-linux-gnu-gcc','-std=c11','-O2','-static','-Wall','-Wextra','-Werror',
                    '-DAM_MOD_VERSION="r32e1-start1"','src/early_drm_splash.c','-o',str(helper)],cwd=ROOT/'sd-mod-session',check=True)
    prefix='autorun/mods/AM-Mod-r32e1-Legacy14-UI2/'
    with zipfile.ZipFile(BASE) as z:
        assert z.testzip() is None
        files={n[len(prefix):]:z.read(n) for n in z.namelist() if n.startswith(prefix) and not n.endswith('/')}
    assert len(files)==97
    files,old=transform(files,helper.read_bytes())
    files['phone-input.so']=library
    def replace(name,before,after):
        assert before in files[name], name
        files[name]=files[name].replace(before,after)
    replace('legacy14-preflight.sh',sha(old['phone-input.so']).encode(),sha(library).encode())
    for child in ('legacy14-preflight.sh','boot-splash','phone-input.so'):
        replace('mod-launcher.sh',sha(old[child]).encode(),sha(files[child]).encode())
    replace('legacy-entry.sh',sha(old['mod-launcher.sh']).encode(),sha(files['mod-launcher.sh']).encode())
    replace('autorun.sh',sha(old['legacy-entry.sh']).encode(),sha(files['legacy-entry.sh']).encode())
    meta=json.loads(files['autorun.json']);meta['value0']['scripts'][0]['message']='FW 1.4 | START1 boot'
    files['autorun.json']=(json.dumps(meta,indent=2)+'\n').encode()
    files['sampleboot.txt']=b'FW 1.4 | START1 boot\n'
    salt=b'f7bed1c9-7e90-4731-9194-c996666b4331'
    files['autorun.check']=sha(files['autorun.json']+files['autorun.sh']+salt).encode()
    payload=OUT/'payload';payload.mkdir(exist_ok=True)
    for n,b in files.items():
        dest=payload/n;dest.parent.mkdir(parents=True,exist_ok=True);dest.write_bytes(b)
        if n.endswith('.sh'):subprocess.run(['sh','-n',str(dest)],check=True)
    # Functional UI2 sources must differ only by explicit profiling blocks.
    # Includes are compared too; no unreviewed Arrange/DSP changes enter START1.
    baseline=ROOT/'out/r32e1-ui2-final/source/sd-mod-session/src'
    compiled=BUILD/'source/sd-mod-session/src'
    changed=[]
    for p in baseline.rglob('*'):
        if not p.is_file():continue
        rel=p.relative_to(baseline)
        if p.read_bytes().replace(b'\r\n',b'\n')!=(compiled/rel).read_bytes().replace(b'\r\n',b'\n'):
            changed.append(rel.as_posix())
            profiled=(compiled/rel).read_text()
            stripped=re.sub(r'^#ifdef MPC_STARTUP_METRICS\n.*?^#endif\n','',profiled,flags=re.M|re.S)
            assert stripped==p.read_text(),rel
    assert sorted(changed)==['mixer_live_native.c','phone_native.c','startup_project.cc'],changed
    proof=dict(passed=True,module=MODULE,base_sha256=sha(BASE.read_bytes()),library_sha256=sha(library),
        full_preload_constructor=True,changed_ui2_library_sources=changed,
        changed_payload=sorted(n for n in files if files[n]!=old[n]),
        payload_sha256={n:sha(b) for n,b in files.items()},hardware_tested=False,installed=False)
    (OUT/'prepared.json').write_text(json.dumps(proof,indent=2)+'\n')
    print('PREPARED',MODULE,sha(library))

def package():
    proof=json.loads((OUT/'prepared.json').read_text())
    checks=json.loads((OUT/'verification.json').read_text())
    assert checks['passed'] and checks['prepared_sha256']==sha((OUT/'prepared.json').read_bytes())
    for n,h in checks['sources_sha256'].items():assert sha((ROOT/n).read_bytes())==h,n
    vm=json.loads((OUT/'systemd-vm-verification.json').read_text());assert vm['passed'] and vm['real_systemd']
    for n,h in vm['sources_sha256'].items():assert sha((ROOT/n).read_bytes())==h,n
    preflight=json.loads((OUT/'preflight-vm-verification.json').read_text())
    assert preflight['passed'] and preflight['prepared_sha256']==sha((OUT/'prepared.json').read_bytes())
    for n,h in preflight['sources_sha256'].items():assert sha((ROOT/n).read_bytes())==h,n
    full=json.loads((BUILD/'verification.json').read_text())
    assert full['passed'] and full['library_sha256']==proof['library_sha256']
    for n,h in full['sources_sha256'].items():
        compiled=BUILD/'source/sd-mod-session'/n
        assert sha(compiled.read_bytes())==h,n
        assert (ROOT/'sd-mod-session'/n).read_bytes().replace(b'\r\n',b'\n')==compiled.read_bytes().replace(b'\r\n',b'\n'),n
    for compiled in (BUILD/'source/sd-mod-session/src').rglob('*'):
        if not compiled.is_file() or compiled.name=='early_drm_splash.c':continue
        current=ROOT/'sd-mod-session/src'/compiled.relative_to(BUILD/'source/sd-mod-session/src')
        assert current.read_bytes().replace(b'\r\n',b'\n')==compiled.read_bytes().replace(b'\r\n',b'\n'),str(current)
    target=OUT/'am-mod-legacy14-start1-private.zip'
    if not target.exists():
        with zipfile.ZipFile(target,'x',zipfile.ZIP_DEFLATED) as z:
            for n,h in proof['payload_sha256'].items():
                b=(OUT/'payload'/n).read_bytes();assert sha(b)==h,n
                z.writestr('autorun/mods/'+MODULE+'/'+n,b)
    with zipfile.ZipFile(target) as z:
        assert z.testzip() is None
        for n,h in proof['payload_sha256'].items():
            assert sha((OUT/'payload'/n).read_bytes())==h,n
            assert sha(z.read('autorun/mods/'+MODULE+'/'+n))==h,n
    proof.update(zip_sha256=sha(target.read_bytes()),checks_sha256=sha((OUT/'verification.json').read_bytes()),
        vm_checks_sha256=sha((OUT/'systemd-vm-verification.json').read_bytes()))
    (OUT/'package-verification.json').write_text(json.dumps(proof,indent=2)+'\n')
    print('PACKAGED',target,proof['zip_sha256'])

if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('action',choices=['prepare','package']);a=p.parse_args()
    prepare() if a.action=='prepare' else package()
