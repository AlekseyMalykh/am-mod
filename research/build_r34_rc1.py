"""Build only the frozen RC source. Linux/WSL; no firmware or SD writes."""
from pathlib import Path
import argparse,hashlib,json,subprocess,concurrent.futures,shlex
p=argparse.ArgumentParser();p.add_argument('--candidate',type=Path,required=True);p.add_argument('--jobs',type=int,default=3);p.add_argument('--reproduce',action='store_true');a=p.parse_args()
O=a.candidate.resolve();S=O/'source/sd-mod-session';D=O/('objects-reproduced' if a.reproduce else 'objects');D.mkdir(exist_ok=False);library=O/('phone-input-reproduced.so' if a.reproduce else 'phone-input.so')
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
proof=json.loads((O/'baseline.json').read_text());snapshot={p.relative_to(S).as_posix():sha(p) for p in (S/'src').rglob('*') if p.is_file()}
assert proof['passed'] and snapshot==proof['sources_sha256']
commands=[]
for i,old in enumerate(proof['commands']):
 c=list(old)
 while '-MF' in c:
  n=c.index('-MF');del c[n:n+2]
 c=[x for x in c if x not in ('-MMD','-MD')]
 c=[('-DAM_MOD_VERSION="r34-rc1"' if x.startswith('-DAM_MOD_VERSION=') else x) for x in c]
 name=c[c.index('-c')+1];c[-1]=str(D/('%03u-'%i+Path(name).name+'.o'))
 c[c.index('-c'):c.index('-c')]=['-MMD','-MF',str(D/('%03u.d'%i))];commands.append(c)
def compile_one(item):
 i,c=item;p=subprocess.run(c,cwd=S,capture_output=True,text=True)
 if p.returncode:(D/('%03u.log'%i)).write_text(p.stdout+p.stderr);raise RuntimeError(c[c.index('-c')+1]+': '+p.stderr[-2000:])
 return i
with concurrent.futures.ThreadPoolExecutor(max_workers=a.jobs) as pool:
 for n,f in enumerate(concurrent.futures.as_completed([pool.submit(compile_one,x) for x in enumerate(commands)]),1):
  f.result()
  if n%20==0 or n==len(commands):print('CLEAN COMPILE',n,'/',len(commands),flush=True)
assert snapshot=={p.relative_to(S).as_posix():sha(p) for p in (S/'src').rglob('*') if p.is_file()}
deps={}
for i,c in enumerate(commands):
 text=(D/('%03u.d'%i)).read_text().replace('\\\n',' ');files={}
 for name in shlex.split(text.split(':',1)[1]):
  q=Path(name);q=(S/q).resolve() if not q.is_absolute() else q.resolve();assert q.is_file(),q
  try:key=q.relative_to(S).as_posix()
  except ValueError:key=str(q)
  files[key]=sha(q)
 deps[c[c.index('-c')+1]]=files
link=['aarch64-linux-gnu-g++','-shared','-Wl,-z,noexecstack,-z,relro,-z,now','-Wl,--no-undefined',*[c[-1] for c in commands],'-ldl','-pthread','-lm','-o',str(library)]
subprocess.run(link,check=True)
record=dict(built=True,passed=False,version='r34-rc1',based_on=proof['based_on'],audio5_library_sha256=proof['library_sha256'],library_sha256=sha(library),sources_sha256=snapshot,dependencies_sha256=deps,commands=commands,link_command=link,clean_translation_units=len(commands),reused_objects=0,installed=False,hardware_tested=False,compiler=subprocess.check_output(['aarch64-linux-gnu-g++','--version'],text=True))
if a.reproduce:
 assert sha(library)==sha(O/'phone-input.so'),'Independent clean rebuild differs'
 record['byte_identical_rebuild']=True
(O/('reproduce-build.json' if a.reproduce else 'build.json')).write_text(json.dumps(record,indent=2)+'\n')
print('PASS r34-rc1 clean compile/link; verification pending',record['library_sha256'],flush=True)
