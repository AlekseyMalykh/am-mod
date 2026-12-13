"""Validate exact dual-OS packages and preflight acceptance/refusal matrix."""
from pathlib import Path
import hashlib,json,os,subprocess,sys,tempfile
R=Path(__file__).resolve().parents[1];O=R/'out/r33a-checks'
sys.path.insert(0,str(R/'installer'));from mpc_mod_installer import Package
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
hosts={'1.3':'b6584cba76e416e432ad202509099d34373dc2c3d6a8fb625f5678bf0193b508','1.4':'473fb7260e597e61cc55d9d30595eb9d9aa1304ff1b88960e633ad19457dc91a'}
kernels={'1.3':'6.12.60-imb-2025-12-03-rt13','1.4':'6.18.59-imb-2026-10-26-rt9'}
roots={'1.3':Path('/home/user/mpc-rootfs-user-20260808'),'1.4':Path('/home/user/fw14/rootfs')}
cases=[]
for version in ('1.3','1.4'):
 P=R/'out'/('ready-r33a_'+version);proof=json.loads((P/'verification.json').read_text());assert proof['passed']
 package=P/('am-mod-r33a_'+version+'-private.zip');assert sha(package)==proof['zip_sha256']
 pkg=Package.from_file(package)
 assert pkg.revision=='r33a_'+version and pkg.host_firmware==proof['host_firmware'] and pkg.stopped_stock_handoff
 for n,h in proof['payload_sha256'].items():assert hashlib.sha256(pkg.files[n]).hexdigest()==h,n
 assert sha(roots[version]/'usr/bin/MPC Sample')==hosts[version]
 assert sha(roots[version]/'usr/lib/systemd/system/ac50.service')=='6b2dc52826263daf19c6f1a945c94bd7ba69b15eb7843df68eebdd63ea311e5d'
 usb=pkg.files['usb-mode.sh'].decode()
 assert ('insmod "$R/am_usb_names.ko"' in usb)==(version=='1.3')
 assert kernels[version] in usb and 'am_mix_profile_read' in usb and 'am_mix_network_prepare' in usb
 with tempfile.TemporaryDirectory(prefix='r33a-profile-') as tmp:
  D=Path(tmp)/'media/MPC/autorun';D.mkdir(parents=True)
  for n in ('MPC-Sample-1.3.0.12','phone-input.so'):(D/n).touch()
  pre=D/'preflight.sh';pre.write_bytes(pkg.files['legacy14-preflight.sh'])
  settings=D.parent/'MPC-Sample/Projects';settings.mkdir(parents=True)
  shell='''hash() { case "$1" in
 '/usr/bin/MPC Sample') printf '%s\\n' "$TEST_HOST_HASH" ;;
 /usr/lib/systemd/system/ac50.service) echo 6b2dc52826263daf19c6f1a945c94bd7ba69b15eb7843df68eebdd63ea311e5d ;;
 */MPC-Sample-1.3.0.12) echo b6584cba76e416e432ad202509099d34373dc2c3d6a8fb625f5678bf0193b508 ;;
 */phone-input.so) printf '%s\\n' "$TEST_LIBRARY_HASH" ;;
 *) return 1 ;; esac; }
uname() { case "$1" in -m) echo aarch64 ;; -r) printf '%s\\n' "$TEST_KERNEL" ;; *) return 1 ;; esac; }
. "$1"
startup_preflight "$2"
'''
  matrix=[('off',0,hosts[version],kernels[version],True),('mix',1,hosts[version],kernels[version],True),('usb18',2,hosts[version],kernels[version],True),('wrong-host',1,hosts['1.4' if version=='1.3' else '1.3'],kernels[version],False),('wrong-kernel',1,hosts[version],'unverified-kernel',False),('lab-stereo',1,hosts[version],'6.12.60-mpclab',True),('lab-usb18-refused',2,hosts[version],'6.12.60-mpclab',False)]
  for name,profile,host,kernel,expected in matrix:
   (settings/'.am-mod-connectivity').write_text('AM_CONNECT '+str(profile)+'\n')
   env={**os.environ,'TEST_HOST_HASH':host,'TEST_KERNEL':kernel,'TEST_LIBRARY_HASH':proof['library_sha256']}
   result=subprocess.run(['sh','-eu','-c',shell,'preflight',str(pre),str(D)],env=env,capture_output=True,text=True)
   assert (result.returncode==0)==expected,(version,name,result.stdout,result.stderr)
   cases.append(dict(os=version,case=name,accepted=expected,passed=True))
  (settings/'.am-mod-connectivity').write_text('AM_CONNECT 1')
  result=subprocess.run(['sh','-eu','-c',shell,'preflight',str(pre),str(D)],env={**env,'TEST_KERNEL':kernels[version]},capture_output=True,text=True)
  assert result.returncode!=0
  cases.append(dict(os=version,case='malformed-profile-refused',accepted=False,passed=True))
 (O/('package-'+version+'.json')).write_text(json.dumps(dict(passed=True,package_sha256=proof['zip_sha256'],library_sha256=proof['library_sha256'],firmware=proof['host_firmware'],installer_parse=True),indent=2))
(O/'profiles-verification.json').write_text(json.dumps(dict(passed=True,cases=cases,real_rootfs_fingerprints_verified=True,guard_execution_with_fixture_host_identity=True,hardware_tested=False),indent=2))
print('PASS exact r33a packages, installer metadata, real rootfs fingerprints and',len(cases),'host/profile acceptance/refusal cases')
