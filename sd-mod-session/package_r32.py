"""Package Am MOD r32 / r32a (--version=r32a) over the published r31a ZIP (standard layout: autorun/ + docs + SOURCE).
Replaces the library and boot splash, adds optional FX add-on loading to the launcher, re-pins
every hash and re-signs autorun.check. Never writes a card or publishes.
    python3 package_r32.py --base am-mod-r31a.zip --out OUTDIR"""
from pathlib import Path,PurePosixPath
import argparse,hashlib,json,re,subprocess,sys,zipfile
R=Path(__file__).resolve().parent;ROOT=R.parent;V=next((x.split('=',1)[1] for x in sys.argv if x.startswith('--version=')),'r32');B=R/'build'/V
sys.path.insert(0,str(ROOT/'installer'));sys.path.insert(0,str(R))
from mpc_mod_installer import Package,AUTORUN_CHECK_SALT
from patch_launcher_addons import patch as addons_patch
sha=lambda b:hashlib.sha256(b).hexdigest()

def write_zip(path,files):
    with zipfile.ZipFile(path,'w',zipfile.ZIP_DEFLATED) as z:
        for n,b in sorted(files.items()):
            p=PurePosixPath(n);assert not p.is_absolute() and '..' not in p.parts and '\\' not in n,n
            i=zipfile.ZipInfo(n);i.compress_type=zipfile.ZIP_DEFLATED
            i.external_attr=(0o100755 if n.endswith('.sh') or p.name in ('apply-session','stage-data','temp-workspace','boot-splash') else 0o100644)<<16
            z.writestr(i,b)
    with zipfile.ZipFile(path) as z:assert z.testzip() is None and len(z.namelist())==len(set(z.namelist()))

def main():
    p=argparse.ArgumentParser();p.add_argument('--base',type=Path,required=True);p.add_argument('--out',type=Path,required=True);p.add_argument('--version',default='r32');a=p.parse_args()
    assert sha(a.base.read_bytes())=='fc1f89ccb49768dbe202fed2dc25142d9aebfac14131cad3ee53dc898c778203','needs the published r31a ZIP'
    with zipfile.ZipFile(a.base) as z:base={i.filename:z.read(i) for i in z.infolist() if not i.is_dir()}
    files={n:b for n,b in base.items() if n.startswith('autorun/')}
    original=dict(files)
    library=(B/'phone-input.so').read_bytes();assert V.encode() in library
    defined=subprocess.run(['aarch64-linux-gnu-nm','-D','--defined-only',str(B/'phone-input.so')],capture_output=True,text=True,check=True).stdout
    assert not re.search(r'\b(fx_hs_|hs_heat|hs_bass|hs_saturator)',defined),'built-in HS DSP still linked'
    splash=B/'boot-splash'
    subprocess.run(['aarch64-linux-gnu-gcc','-std=c11','-O2','-static','-Wall','-Wextra','-Werror','-DAM_MOD_VERSION="'+V+'"','src/early_drm_splash.c','-o',str(splash)],cwd=R,check=True)
    launcher=files['autorun/mod-launcher.sh']
    for n,data in (('phone-input.so',library),('boot-splash',splash.read_bytes())):
        old=sha(files['autorun/'+n]).encode();assert launcher.count(old)==(2 if n=='boot-splash' else 1),n
        launcher=launcher.replace(old,sha(data).encode());files['autorun/'+n]=data
    launcher=addons_patch(launcher)
    files['autorun/mod-launcher.sh']=launcher
    entry=files['autorun/autorun.sh'];old=sha(original['autorun/mod-launcher.sh']).encode();assert entry.count(old)==1
    entry=entry.replace(old,sha(launcher).encode());assert entry.count(b'ENTRY_BEGIN revision=r31a')==1
    files['autorun/autorun.sh']=entry.replace(b'ENTRY_BEGIN revision=r31a',b'ENTRY_BEGIN revision='+V.encode())
    m=json.loads(files['autorun/autorun.json']);m['value0']['scripts'][0]['message']='Am MOD '+V
    files['autorun/autorun.json']=(json.dumps(m,indent=2)+'\n').encode()
    files['autorun/autorun.check']=sha(files['autorun/autorun.json']+files['autorun/autorun.sh']+AUTORUN_CHECK_SALT).encode()
    assert files['autorun/sampleboot.txt']==b'Am MOD\n'
    for n in ('autorun.sh','mod-launcher.sh'):subprocess.run(['sh','-n','/dev/stdin'],input=files['autorun/'+n],check=True)
    # Documentation: top-level files and every docs/ file the READMEs link to, recursively.
    for n in ('README.md','README.ru.md','README.es.md','CHANGELOG.md','LICENSE','NOTICE.md'):files[n]=(ROOT/n).read_bytes()
    queue=[ROOT/'README.md',ROOT/'README.ru.md',ROOT/'README.es.md'];seen=set()
    while queue:
        doc=queue.pop()
        for link in re.findall(r'(?:\]\(|src=")([^)"#\s]+)',doc.read_text(encoding='utf-8')):
            if '://' in link or link.startswith('mailto:'):continue
            t=(doc.parent/link).resolve()
            if not t.is_relative_to((ROOT/'docs').resolve()) or not t.is_file() or t in seen:continue
            seen.add(t);files[t.relative_to(ROOT.resolve()).as_posix()]=t.read_bytes()
            if t.suffix.lower()=='.md':queue.append(t)
    # Source: everything needed to rebuild the library and check it.
    for path in sorted((R/'src').rglob('*')):
        if path.is_file():files['SOURCE/sd-mod-session/'+path.relative_to(R).as_posix()]=path.read_bytes()
    for pattern in ('build_mixer_r27r.py','build_r32.sh','package_r32.py','patch_launcher_addons.py','check_fx_addon.c','fake_addon.c','check*.c','check*.cc','check*.S','check*.inc','verify*.py'):
        for path in R.glob(pattern):files['SOURCE/sd-mod-session/'+path.name]=path.read_bytes()
    for n in ('build/r23a/build-info.json','build/phone_hooks.h','build/pad_lighting_project.h'):files['SOURCE/sd-mod-session/'+n]=(R/n).read_bytes()
    for n in ('installer/mpc_mod_installer.py','installer/test_installer.py'):files['SOURCE/'+n]=(ROOT/n).read_bytes()
    src_text=b''.join(b for n,b in files.items() if n.startswith('SOURCE/'))
    assert not any('/hs_dsp/' in n or n.endswith(('/fx_hs.c','/fx_hs.h')) for n in files),'HS DSP source must not ship';del src_text
    a.out.mkdir(parents=True,exist_ok=True);target=a.out/f'am-mod-{V}.zip';write_zip(target,files)
    data=target.read_bytes();pkg=Package(data,target.name);assert pkg.revision==V,pkg.revision
    result=dict(passed=True,revision=V,base='am-mod-r31a.zip',base_sha256=sha(a.base.read_bytes()),package_sha256=sha(data),
        library_sha256=sha(library),splash_sha256=sha(splash.read_bytes()),
        payload_sha256={n[8:]:sha(b) for n,b in files.items() if n.startswith('autorun/')},
        changed_payload=sorted(n[8:] for n in files if n.startswith('autorun/') and files[n]!=original.get(n)),
        fx_addons_loader=True,built_in_hs_effects=False,hardware_tested=False,published=False)
    (a.out/'package-verification.json').write_text(json.dumps(result,indent=2)+'\n')
    (a.out/'SHA256SUMS.txt').write_text(result['package_sha256']+'  '+target.name+'\n')
    print(target,result['package_sha256'],result['changed_payload'])
if __name__=='__main__':main()
