"""Package source-matched r32e1 in direct, SampleBoot and D.S.B layouts.

Run with Windows Python after the ARM build and release checks finish:
  python package_release_r32e1.py --base BASE_R32E.zip --out OUTPUT
No card writes or publication. Uses only committed public source files.
"""
from pathlib import Path
import argparse,hashlib,json,shutil,subprocess,sys,zipfile
R=Path(__file__).resolve().parent;REPO=R.parent;B=R/'build/release-r32e1'
sys.path.insert(0,str(REPO/'installer'))
from mpc_mod_installer import Package,AUTORUN_CHECK_SALT
sha=lambda b:hashlib.sha256(b).hexdigest()
VERSION='r32e1';TITLE='Am MOD r32e1';MODULE='AM-Mod-r32e1'

def shell_check(data):
    subprocess.run(['wsl','-e','sh','-n'],input=data,check=True)

def write_zip(path,files):
    with zipfile.ZipFile(path,'w',zipfile.ZIP_DEFLATED) as z:
        for name,data in sorted(files.items()):
            i=zipfile.ZipInfo(name);i.compress_type=zipfile.ZIP_DEFLATED
            i.external_attr=0o100644<<16;z.writestr(i,data)

def main():
    ap=argparse.ArgumentParser();ap.add_argument('--base',type=Path,required=True);ap.add_argument('--out',type=Path,required=True)
    a=ap.parse_args();a.out.mkdir(parents=True,exist_ok=True)
    assert sha(a.base.read_bytes())=='078e080db0b879a37b9e2382dac1b3f4155f0669bb059a019a08431e8b433caa'
    proof=json.loads((B/'compile-verification.json').read_text());assert proof['passed']
    assert '-DAM_MOD_VERSION="r32e1"' in proof['compiler_flags']
    for n,h in proof['sources_sha256'].items():assert sha((R/n).read_bytes())==h,n
    results=json.loads((B/'suite-results.json').read_text())
    for retry in sorted(B.glob('retry*-results.json')):results.update(json.loads(retry.read_text()))
    assert len(results)==20 and all(v==0 for v in results.values()),results
    reports={'compile':proof}
    for n in results:
        name=n.replace('_','-');p=json.loads((R/'build'/name/'verification.json').read_text())
        assert p['passed'],name
        for f,h in p['sources_sha256'].items():assert sha((R/f).read_bytes())==h,(name,f)
        reports[name]=p
    commit=subprocess.check_output(['git','rev-parse','HEAD'],cwd=REPO,text=True).strip()
    tracked=subprocess.check_output(['git','ls-files','-z'],cwd=REPO).decode().split('\0')
    for n in tracked:
        if n.startswith(('sd-mod-session/src/','installer/')):
            committed=subprocess.check_output(['git','show',commit+':'+n],cwd=REPO)
            assert committed.replace(b'\r\n',b'\n')==(REPO/n).read_bytes().replace(b'\r\n',b'\n'),n
    with zipfile.ZipFile(a.base) as z:
        original={n[8:]:z.read(n) for n in z.namelist() if n.startswith('autorun/') and n.count('/')==1}
    payload=dict(original);launcher=payload['mod-launcher.sh']
    library=(B/'phone-input.so').read_bytes();assert sha(library)==proof['library_sha256'] and VERSION.encode() in library
    splash=(B/'boot-splash').read_bytes();assert b'Version r32e1' in splash
    for n,data in [('phone-input.so',library),('boot-splash',splash)]:
        old=sha(payload[n]).encode();assert launcher.count(old)==(2 if n=='boot-splash' else 1)
        launcher=launcher.replace(old,sha(data).encode());payload[n]=data
    payload['mod-launcher.sh']=launcher
    entry=payload['autorun.sh'];old=sha(original['mod-launcher.sh']).encode()
    assert entry.count(old)==1 and entry.count(b'ENTRY_BEGIN revision=r32e\'')==1
    entry=entry.replace(old,sha(launcher).encode()).replace(b'ENTRY_BEGIN revision=r32e\'',b'ENTRY_BEGIN revision=r32e1\'')
    payload['autorun.sh']=entry
    manifest=json.loads(payload['autorun.json']);manifest['value0']['scripts'][0]['message']=TITLE
    payload['autorun.json']=(json.dumps(manifest,indent=2)+'\n').encode()
    payload['autorun.check']=sha(payload['autorun.json']+entry+AUTORUN_CHECK_SALT).encode()
    payload['sampleboot.txt']=(TITLE+'\n').encode();payload['dsb-record.txt']=(TITLE+'\n'+VERSION+'\n').encode()
    payload['PIANO-TEST-README.ru.txt']=(REPO/'docs/RELEASE_NOTES-r32e1.ru.md').read_bytes()
    for n in ['autorun.sh','mod-launcher.sh']:shell_check(payload[n])
    allowed={'phone-input.so','boot-splash','mod-launcher.sh','autorun.sh','autorun.json','autorun.check','sampleboot.txt','dsb-record.txt','PIANO-TEST-README.ru.txt'}
    assert all(v==original[n] for n,v in payload.items() if n not in allowed)
    common={}
    for n in tracked:
        if not n:continue
        p=REPO/n
        if n.startswith('docs/') or n in ['README.md','README.ru.md','README.es.md','CHANGELOG.md','LICENSE','NOTICE.md']:
            common[n]=p.read_bytes()
        if n.startswith(('sd-mod-session/','installer/')):
            assert not any(part in ('build','vendor','__pycache__') for part in p.parts)
            common['SOURCE/'+n]=p.read_bytes()
    for name,p in reports.items():common['SOURCE/verification/'+name+'.json']=(json.dumps(p,indent=2)+'\n').encode()
    common['SOURCE/verification/bootstrap.log']=(B/'bootstrap.log').read_bytes()
    common['SOURCE/verification/phone-routes.log']=(B/'phone-routes.log').read_bytes()
    common['SOURCE/verification/source-commit.json']=(json.dumps({'commit':commit,'version':VERSION},indent=2)+'\n').encode()
    common['README_RU.md']=common['README.ru.md']
    common['CHANGES.ru.txt']=(REPO/'docs/RELEASE_NOTES-r32e1.ru.md').read_bytes()
    packages={}
    for filename,prefix in [('am-mod-r32e1.zip','autorun/'),('sampleboot-r32e1.zip','autorun/mods/'+MODULE+'/'),('dsb-r32e1.zip','autorun/os/'+MODULE+'/')]:
        target=a.out/filename;files={**common,**{prefix+n:v for n,v in payload.items()}}
        write_zip(target,files);pkg=Package.from_file(target);assert pkg.revision==VERSION
        with zipfile.ZipFile(target) as z:
            assert z.testzip() is None
            for n,v in payload.items():assert z.read(prefix+n)==v
            for n in proof['linked_sources']:assert z.read('SOURCE/sd-mod-session/'+n)==(R/n).read_bytes()
        packages[filename]=sha(target.read_bytes())
    report=dict(passed=True,revision=VERSION,source_commit=commit,library_sha256=sha(library),
                packages=packages,payload_sha256={n:sha(v) for n,v in payload.items()},
                current_checks=sorted(reports),hardware_tested=False,published=False,
                new_recorded_passes_require_new_play=True,variable_tempo_export=False,mpc_mix_bridge=False,
                firmware='1.3.0.12',project_metronome_default=80)
    (a.out/'package-verification.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
    (a.out/'release-verification-r32e1.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
    for n in ['MPC-Sample-Mod-Installer.exe','mpc_mod_installer.py']:
        source=a.base.parent/n;expected='3d54375b149c29b6b4120608129cd7cc7e058d2a5568e39ebe28782846f2144a' if n.endswith('.exe') else '40565bf1c6820b9a42b8956228265d1a18e42fa21fcfb098181a3ddae505bcb2'
        assert sha(source.read_bytes())==expected
        if n.endswith('.py'):assert source.read_bytes()==(REPO/'installer/mpc_mod_installer.py').read_bytes()
        shutil.copy2(source,a.out/n)
    assets=[*packages,'MPC-Sample-Mod-Installer.exe','mpc_mod_installer.py','package-verification.json','release-verification-r32e1.json']
    (a.out/'SHA256SUMS.txt').write_text(''.join(sha((a.out/n).read_bytes())+'  '+n+'\n' for n in assets),encoding='utf-8')
    print('PASS r32e1:',commit,'3 layouts,',len(reports),'current verification reports; hardware acceptance pending')
if __name__=='__main__':main()
