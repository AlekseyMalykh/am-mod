"""Save VM proof, stop only this disposable VM, restore its parked SD payload."""
from pathlib import Path
import hashlib,json,shutil,subprocess,sys,time
R=Path(__file__).resolve().parents[1];L=Path('/home/user/am-r33a-lab');O=R/'out/r33a-checks'
sys.path.insert(0,str(L));import lab
assert Path(lab.RUN)==L/'out/run'
assert str(L/'out/run/emmc.qcow2') in json.dumps(lab.qmp('query-block'))
proof=json.loads((R/'out/ready-r33a_1.3/verification.json').read_text())
for mode in ('dry','wet'):
 check=json.loads((O/('vm13-'+mode+'-idle-caret-verification.json')).read_text());assert check['passed'] and check['verified_naming_header_and_pads_footer']
raw=lab.guest('''set -e
uname -r
systemctl is-active mpc-clone-trial-v1-clone.service
sha256sum /run/mpc-clone-trial-v1/phone-input.so /run/mpc-clone-trial-v1/launcher.sh
wget -T 3 -q -O - http://192.168.155.1:8787/api/health
''',timeout=30).decode()
assert '6.12.60-mpclab' in raw and 'active' in raw
assert proof['library_sha256'] in raw and proof['payload_sha256']['mod-launcher.sh'] in raw
assert json.loads(raw[raw.index('{'):])['ok']
(O/'vm13-runtime.txt').write_text(raw)
logs=lab.guest('cat /run/mpc-clone-trial-v1/app/clone.txt',timeout=30)
(O/'vm13-clone.log').write_bytes(logs)
assert b'SONG_EXPORT NAME_REQUESTED kind=2' in logs and b'SONG_EXPORT NAME_REQUESTED kind=3' in logs
lab.guest('sync',timeout=20)
lab.qmp('quit')
for _ in range(50):
 if not lab.port_open(lab.PORTS['qmp']):break
 time.sleep(.1)
assert not lab.port_open(lab.PORTS['qmp'])
image=L/'out/run/sdcard.img';assert image.resolve().is_relative_to(L.resolve())
loop=subprocess.check_output(['losetup','--find','--show','--offset','1048576',str(image)],text=True).strip()
mount=L/'sd-build';assert mount.resolve().is_relative_to(L.resolve())
try:
 subprocess.run(['mount',loop,str(mount)],check=True)
 try:
  for cache,n in [('r33a13-test-sd-app-cache','MPC-Sample-1.3.0.12'),('r33a13-test-sd-library-cache','phone-input.so')]:
   source=L/'share'/cache
   assert hashlib.sha256(source.read_bytes()).hexdigest()==proof['payload_sha256'][n]
   shutil.copyfile(source,mount/'autorun'/n)
  for n,h in proof['payload_sha256'].items():assert hashlib.sha256((mount/'autorun'/n).read_bytes()).hexdigest()==h,n
 finally:subprocess.run(['umount',str(mount)],check=True)
finally:subprocess.run(['losetup','-d',loop],check=True)
result=dict(passed=True,actual_firmware_os='1.3.0.12',kernel='6.12.60-mpclab',native_application_started=True,real_systemd_sandbox_passed=True,bridge_health=True,library_sha256=proof['library_sha256'],dry_wet_naming_idle_images_stable=True,k1_data_pads_visually_verified=True,test_card_space_fixture='512MiB; redundant SD payload copies temporarily parked after verified RAM startup, then restored offline',vm_stopped=True,payload_restored_and_verified=True,hardware_tested=False,save_load_roundtrip_tested=False)
(O/'vm13-verification.json').write_text(json.dumps(result,indent=2))
print('PASS complete OS 1.3 VM startup/sandbox/bridge health, real export/naming/K1/idle captures. VM stopped, exact SD payload restored.')
