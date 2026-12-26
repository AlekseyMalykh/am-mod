"""Targeted RC3 policy, display and boot helper regression checks."""
from pathlib import Path
import argparse,subprocess,json
p=argparse.ArgumentParser();p.add_argument('--candidate',type=Path,required=True);a=p.parse_args();O=a.candidate.resolve();S=O/'source/sd-mod-session';C=O/'checks';C.mkdir(exist_ok=True);records={}
def run(name,cmd,timeout=120):
 r=subprocess.run(cmd,cwd=S,capture_output=True,text=True,timeout=timeout);(C/(name+'.log')).write_text(r.stdout+r.stderr)
 if r.returncode:print(r.stdout+r.stderr,flush=True)
 r.check_returncode();records[name]=True;print('PASS',name,flush=True)
for label,cc,flags,runner in [('memory-host','gcc',['-fsanitize=address,undefined','-fno-sanitize-recover=all'],[]),('memory-arm','aarch64-linux-gnu-gcc',['-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'],['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808'])]:
 exe=C/label;run(label+'-compile',[cc,'-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-Wno-address','-Wno-misleading-indentation',*flags,'check_memory_guard.c','-o',str(exe)]);run(label,[*runner,str(exe)])
for fw in ['1.3','1.4']:
 for mode,flags in [('normal',[]),('ubsan',['-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'])]:
  name='drm-'+fw+'-'+mode;exe=C/name;run(name+'-compile',['aarch64-linux-gnu-gcc','-O1','-g','-Wall','-Wextra','-Werror','-DAM_MOD_VERSION="r34-rc3_'+fw+'"',*flags,'check_early_drm.c','-o',str(exe)]);run(name,['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808',str(exe)])
run('full-ui-bootstrap-compile',['aarch64-linux-gnu-gcc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-c','check_external_full_ui.c','-o',str(C/'full-ui-bootstrap.o')])
run('full-ui-probe-compile',['aarch64-linux-gnu-g++','-std=c++17','-O1','-g','-Wall','-Wextra','-Werror','-c','check_external_full_ui.cc','-o',str(C/'full-ui-probe.o')])
run('full-ui-probe-link',['aarch64-linux-gnu-g++','-rdynamic',str(C/'full-ui-bootstrap.o'),str(C/'full-ui-probe.o'),'-pthread','-ldl','-lm','-o',str(C/'full-ui-probe')])
(C/'targeted.json').write_text(json.dumps({'passed':True,'checks':records},indent=2)+'\n')
