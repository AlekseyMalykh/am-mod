"""Shell execution of released preflight and clean-stock loader handoff."""
from pathlib import Path
import json, os, subprocess, tempfile, zipfile
R=Path(__file__).resolve().parents[1];O=R/'out/r33a-public'
proof=json.loads((O/'verification.json').read_text());cases=[]
hosts={'1.3':'b6584cba76e416e432ad202509099d34373dc2c3d6a8fb625f5678bf0193b508','1.4':'473fb7260e597e61cc55d9d30595eb9d9aa1304ff1b88960e633ad19457dc91a'}
kernels={'1.3':'6.12.60-imb-2025-12-03-rt13','1.4':'6.18.59-imb-2026-10-26-rt9'}
for v in ('1.3','1.4'):
 with zipfile.ZipFile(O/('am-mod-r33a_'+v+'.zip')) as z:
  files={n.removeprefix('autorun/'):z.read(n) for n in z.namelist() if n.startswith('autorun/')}
 lib=next(p['library_sha256'] for p in proof['packages'] if p['version']=='r33a_'+v)
 with tempfile.TemporaryDirectory() as tmp:
  d=Path(tmp)/'media/MPC/autorun';d.mkdir(parents=True)
  settings=d.parent/'MPC-Sample/Projects';settings.mkdir(parents=True)
  (d/'sampleboot.inplace').touch()
  for n in ('phone-input.so','MPC-Sample-1.3.0.12'): (d/n).touch()
  (d/'preflight.sh').write_bytes(files['legacy14-preflight.sh'])
  shell='''hash() { case "$1" in
 '/usr/bin/MPC Sample') echo "$HOST" ;;
 /usr/lib/systemd/system/ac50.service) echo 6b2dc52826263daf19c6f1a945c94bd7ba69b15eb7843df68eebdd63ea311e5d ;;
 */MPC-Sample-1.3.0.12) echo b6584cba76e416e432ad202509099d34373dc2c3d6a8fb625f5678bf0193b508 ;;
 */phone-input.so) echo "$LIB" ;; *) return 1 ;; esac; }
uname() { case "$1" in -m) echo aarch64 ;; -r) echo "$KERNEL" ;; esac; }
. "$1"
startup_preflight "$2"
'''
  matrix=[('off',0,hosts[v],kernels[v],True),('mix',1,hosts[v],kernels[v],True),('usb18',2,hosts[v],kernels[v],True),('wrong-host',1,'bad',kernels[v],False),('wrong-kernel',1,hosts[v],'bad',False),('vm-stereo',1,hosts[v],'6.12.60-mpclab',True),('vm-usb18',2,hosts[v],'6.12.60-mpclab',False),('malformed',-1,hosts[v],kernels[v],False)]
  for name,profile,host,kernel,accept in matrix:
   (settings/'.am-mod-connectivity').write_text('AM_CONNECT '+str(profile)+'\n')
   result=subprocess.run(['sh','-eu','-c',shell,'check',str(d/'preflight.sh'),str(d)],env={**os.environ,'HOST':host,'KERNEL':kernel,'LIB':lib},capture_output=True,text=True)
   assert (result.returncode==0)==accept,(v,name,result.stderr,result.stdout)
   cases.append(dict(version=v,case='preflight-'+name,passed=True,accepted=accept))
  entry=files['legacy-entry.sh'].decode()
  start=entry.index('if [ ! -x /run/sampleboot/sampleboot-ui ]')
  end=entry.index(': # SD startup logs',start)
  runtime=Path(tmp)/'sampleboot-ui'
  fragment=entry[start:end].replace('/run/sampleboot/sampleboot-ui',str(runtime))
  for mode in ('sampleboot','inactive','active','wrong-hash','override','start-fails','wrong-process'):
   if runtime.exists():runtime.unlink()
   if mode=='sampleboot':runtime.touch();runtime.chmod(0o700)
   pre='''DIR="$1"; mode="$2"; active=0
[ "$mode" != active ] || active=1
entry_line() { echo "$*"; }
sha256sum() { case "$1" in '/usr/bin/MPC Sample') [ "$mode" != wrong-hash ] || { echo bad; return; }; echo HOSTHASH ;;
 *) echo 6b2dc52826263daf19c6f1a945c94bd7ba69b15eb7843df68eebdd63ea311e5d ;; esac; }
systemctl() { case "$1" in
 is-active) [ "$active" = 1 ] ;;
 start) [ "$mode" != start-fails ] || return 1; active=1; echo STARTED ;;
 show) case "$4" in FragmentPath) echo /usr/lib/systemd/system/ac50.service ;; DropInPaths) [ "$mode" != override ] || echo override ;; MainPID) echo 42 ;; esac ;;
 esac; }
stat() { case "$*" in */proc/*/exe*) [ "$mode" != wrong-process ] || { echo different; return; } ;; esac; echo identity; }
sleep() { :; }
'''.replace('HOSTHASH',hosts[v])
   result=subprocess.run(['sh','-eu','-c',pre+fragment+'\necho HANDOFF_OK\n','check',str(d),mode],capture_output=True,text=True,timeout=10)
   accept=mode in ('sampleboot','inactive','active')
   assert (result.returncode==0)==accept,(v,mode,result.stdout,result.stderr)
   assert ('STARTED' in result.stdout)==(mode in ('inactive','wrong-process')),(mode,result.stdout)
   cases.append(dict(version=v,case='handoff-'+mode,passed=True,accepted=accept))
  assert ('cp "$STOCK" "$R/MPC-Sample"' in files['mod-launcher.sh'].decode()) == (v=='1.3')
  print('PASS public preflight and loader handoff',v,flush=True)
proof['public_boot_cases']=cases
(O/'verification.json').write_text(json.dumps(proof,indent=2)+'\n')
