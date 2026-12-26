from pathlib import Path
import subprocess,concurrent.futures,json,hashlib
R=Path(__file__).resolve().parents[1];S=R/'sd-mod-session';O=R/'out/rc3-device-review';D=O/'objects-production-check-final';D.mkdir(exist_ok=False)
v=json.loads((R.parent/'r34-rc2-memory-splash/out/r34-rc2/build.json').read_text());sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
snapshot={p.relative_to(S).as_posix():sha(p) for p in (S/'src').rglob('*') if p.is_file()};commands=[]
for i,c in enumerate(v['commands']):
 c=list(c);c=[('-DAM_MOD_VERSION="r34-rc3-dev"' if x.startswith('-DAM_MOD_VERSION=') else x) for x in c];c[-1]=str(D/('%03u-'%i+Path(c[c.index('-c')+1]).name+'.o'));commands.append(c)
def build(c):
 p=subprocess.run(c,cwd=S,text=True,capture_output=True)
 if p.returncode:raise RuntimeError(c[c.index('-c')+1]+'\n'+p.stdout+p.stderr)
with concurrent.futures.ThreadPoolExecutor(max_workers=3) as pool:
 for n,f in enumerate(concurrent.futures.as_completed([pool.submit(build,c) for c in commands]),1):
  f.result()
  if n%25==0 or n==len(commands):print('CLEAN COMPILE',n,'/',len(commands),flush=True)
library=O/'phone-input-production-check.so';link=['aarch64-linux-gnu-g++','-shared','-Wl,-z,noexecstack,-z,relro,-z,now','-Wl,--no-undefined',*[c[-1] for c in commands],'-ldl','-pthread','-lm','-o',str(library)];subprocess.run(link,check=True)
assert snapshot=={p.relative_to(S).as_posix():sha(p) for p in (S/'src').rglob('*') if p.is_file()}
(O/'production-build-check.json').write_text(json.dumps(dict(passed=True,commands=commands,link_command=link,source_sha256=snapshot,library_sha256=sha(library),hardware_tested=False,installed=False,clean_units=len(commands)),indent=2))
print('LINK PASS',sha(library),flush=True)
