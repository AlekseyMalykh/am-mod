"""Clean RC2 library and matching boot splash builds; no card writes."""
from pathlib import Path
import argparse,subprocess,concurrent.futures,json,hashlib
p=argparse.ArgumentParser();p.add_argument('--candidate',type=Path,required=True);p.add_argument('--reproduce',action='store_true');a=p.parse_args()
O=a.candidate.resolve();S=O/'source/sd-mod-session';D=O/('objects-final-reproduced' if a.reproduce else 'objects-final');D.mkdir(exist_ok=False)
v=json.loads((O/'rc1-build.json').read_text());previous=json.loads((O/'rc1-verification.json').read_text());assert previous['passed'] and v['library_sha256']==previous['library_sha256']
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
snapshot={p.relative_to(S).as_posix():sha(p) for p in (S/'src').rglob('*') if p.is_file()}
changed={n for n in snapshot if v['sources_sha256'].get(n)!=snapshot[n]}
expected={'memory_guard.h','memory_guard_ui.inc','music_ui.c','music_ui.h','phone_native.c','song_ui.c','song_ui.h','mixer_view.c','mixer_control.c','external_plugin_ui.cc','mod_build.h'}
assert changed=={'src/'+n for n in expected},changed
commands=[]
for i,c in enumerate(v['commands']):
 c=list(c)
 while '-MF' in c:
  n=c.index('-MF');del c[n:n+2]
 c=[x for x in c if x not in ('-MMD','-MD')]
 c=[('-DAM_MOD_VERSION="r34-rc2"' if x.startswith('-DAM_MOD_VERSION=') else x) for x in c]
 c[-1]=str(D/('%03u-'%i+Path(c[c.index('-c')+1]).name+'.o'));commands.append(c)
def build(c):
 r=subprocess.run(c,cwd=S,capture_output=True,text=True)
 if r.returncode:raise RuntimeError(c[c.index('-c')+1]+'\n'+r.stderr)
with concurrent.futures.ThreadPoolExecutor(max_workers=3) as pool:
 for n,f in enumerate(concurrent.futures.as_completed([pool.submit(build,c) for c in commands]),1):
  f.result()
  if n%25==0 or n==len(commands):print('CLEAN COMPILE',n,'/',len(commands),flush=True)
library=O/('phone-input-reproduced.so' if a.reproduce else 'phone-input.so')
link=['aarch64-linux-gnu-g++','-shared','-Wl,-z,noexecstack,-z,relro,-z,now','-Wl,--no-undefined',*[c[-1] for c in commands],'-ldl','-pthread','-lm','-o',str(library)];subprocess.run(link,check=True)
assert snapshot=={p.relative_to(S).as_posix():sha(p) for p in (S/'src').rglob('*') if p.is_file()}
helpers={}
for fw in ['1.3','1.4']:
 helper=O/('boot-splash-'+fw+('-reproduced' if a.reproduce else ''))
 command=['aarch64-linux-gnu-gcc','-O2','-static','-Wall','-Wextra','-Werror','-DAM_MOD_VERSION="r34-rc2_'+fw+'"','src/early_drm_splash.c','-o',str(helper)];subprocess.run(command,cwd=S,check=True);helpers[fw]={'sha256':sha(helper),'command':command}
 assert ('Version r34-rc2_'+fw).encode() in helper.read_bytes()
 if a.reproduce:assert sha(helper)==sha(O/('boot-splash-'+fw))
record={'version':'r34-rc2','commands':commands,'link_command':link,'library_sha256':sha(library),'sources_sha256':snapshot,'changed_from_rc1':sorted(changed),'clean_translation_units':len(commands),'reused_objects':0,'helpers':helpers,'hardware_tested':False}
if a.reproduce:assert sha(library)==sha(O/'phone-input.so');record['byte_identical_rebuild']=True
(O/('reproduce-build.json' if a.reproduce else 'build.json')).write_text(json.dumps(record,indent=2)+'\n');print('BUILT',record['library_sha256'],flush=True)
