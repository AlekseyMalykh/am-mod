"""Rebuild all frozen FIX3 library inputs, replacing only the two UI sources."""
from pathlib import Path
import argparse,concurrent.futures,hashlib,json,shutil,subprocess
parser=argparse.ArgumentParser();parser.add_argument('--version',choices=['r32e1-export1','r33a_1.3','r33a_1.4'],default='r32e1-export1');args=parser.parse_args()
R=Path(__file__).resolve().parents[1];B=R/'out/r32e1-mix2-final';O=R/'out'/args.version
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
old=json.loads((B/'verification.json').read_text());assert old['passed'] and sha(B/'phone-input.so')==old['library_sha256']
O.mkdir(exist_ok=True);source=O/'source/sd-mod-session'
shutil.copytree(B/'source/sd-mod-session',source,dirs_exist_ok=True)
for n,h in old['sources_sha256'].items():assert sha(source/n)==h,n
for n in ('src/phone_native.c','src/song_ui.c'):shutil.copyfile(R/'sd-mod-session'/n,source/n)
flags=[f.replace('r32e1-mix2',args.version) for f in old['compiler_flags']]
commands=[]
for cmd in old['commands']:
 if '-c' not in cmd:continue
 n=cmd[cmd.index('-c')+1]
 if not n.startswith('src/'):continue
 assert cmd[0] in ('aarch64-linux-gnu-gcc','aarch64-linux-gnu-g++')
 commands.append([cmd[0],*[f for f in cmd[1:cmd.index('-c')] if f not in old['compiler_flags']],*flags,'-c',n,'-o',str(O/('object-%03d.o'%len(commands)))])
assert len(commands)==old['release_source_count']
digests={n:sha(source/n) for n in old['sources_sha256']}
def run(cmd):
 result=subprocess.run(cmd,cwd=source,capture_output=True,text=True)
 if result.returncode:raise RuntimeError(' '.join(cmd)+'\n'+result.stdout+result.stderr)
 return result
with concurrent.futures.ThreadPoolExecutor(max_workers=2) as pool:
 for i,_ in enumerate(pool.map(run,commands),1):
  if i%20==0:print('Compiled',i,'/',len(commands),flush=True)
objects=[cmd[-1] for cmd in commands]
library=O/'phone-input.so'
run(['aarch64-linux-gnu-g++','-shared','-Wl,-z,noexecstack,-z,relro,-z,now','-Wl,--no-undefined',*objects,'-ldl','-pthread','-lm','-o',str(library)])
shutil.copyfile(B/'bootstrap-patches.bin',O/'bootstrap-patches.bin')
run(['aarch64-linux-gnu-gcc','-O1','-g','-Wall','-Wextra','-Werror','-mbranch-protection=standard','-rdynamic','check_resample_bootstrap.c','-ldl','-lm','-o',str(O/'bootstrap')])
sysroot='/home/user/fw14/rootfs' if args.version.endswith('_1.4') else '/home/user/mpc-rootfs-user-20260808'
result=run(['qemu-aarch64','-L',sysroot,str(O/'bootstrap'),'/home/user/mpc-legacy-on14-lab/share/MPC-Sample-1.3.0.12',str(library),str(O/'bootstrap-patches.bin')])
(O/'bootstrap.log').write_text(result.stdout+result.stderr)
assert 'PASS real full preload constructor' in result.stdout and 'SONG_UI INSTALLED' in result.stderr
assert digests=={n:sha(source/n) for n in digests}
for n in ('src/phone_native.c','src/song_ui.c'):assert sha(source/n)==sha(R/'sd-mod-session'/n)
if args.version.startswith('r33a'):
 run(['aarch64-linux-gnu-gcc','-std=c11','-O2','-static','-Wall','-Wextra','-Werror','-DAM_MOD_VERSION="'+args.version+'"',str(R/'sd-mod-session/src/early_drm_splash.c'),'-o',str(O/'boot-splash')])
proof=dict(passed=True,version=args.version,sysroot=sysroot,library_sha256=sha(library),base_library_sha256=old['library_sha256'],sources_sha256=digests,compiler_flags=flags,release_source_count=len(commands),full_preload_constructor=True,hardware_tested=False,installed=False)
(O/'verification.json').write_text(json.dumps(proof,indent=2)+'\n')
print('PASS complete EXPORT1 preload',proof['library_sha256'],flush=True)
