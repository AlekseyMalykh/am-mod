"""Prepare a separate 1.3 system VM and disposable SD image, not physical media."""
from pathlib import Path
import hashlib,json,os,shutil,struct,subprocess
R=Path(__file__).resolve().parents[1];L=Path('/home/user/am-r33a-lab');S=L/'out/run';S.mkdir(parents=True,exist_ok=True)
assert not (S/'emmc.qcow2').exists(),'Refuse existing VM disk'
lab=Path('/opt/mpc-sample-lab/lab.py').read_text()
lab=lab.replace('OUT = os.path.join(LAB, "out")','OUT = "/opt/mpc-sample-lab/out"')
lab=lab.replace('RUN = os.path.join(OUT, "run")','RUN = "/home/user/am-r33a-lab/out/run"')
needle='WIN = sys.platform == "win32"';assert needle in lab
lab=lab.replace(needle,'PORTS = {name: port + 10000 for name, port in PORTS.items()}\n'+needle)
(L/'lab.py').write_text(lab)
shutil.copytree('/opt/mpc-sample-lab/panel',L/'panel',ignore=shutil.ignore_patterns('__pycache__'),dirs_exist_ok=True)
(L/'share').mkdir(exist_ok=True)
subprocess.run(['qemu-img','create','-q','-f','qcow2','-F','qcow2','-b','/opt/mpc-sample-lab/out/emmc.base.qcow2',str(S/'emmc.qcow2')],check=True)
image=S/'sdcard.img';size=512*1024*1024
with image.open('xb') as f:
 f.truncate(size);mbr=bytearray(512);mbr[446:462]=struct.pack('<B3sB3sII',0,b'\0\2\0',7,b'\xff\xff\xff',2048,size//512-2048);mbr[510:]=b'\x55\xaa';f.seek(0);f.write(mbr)
loop=subprocess.check_output(['losetup','--find','--show','--offset','1048576',str(image)],text=True).strip()
mount=L/'sd-build';mount.mkdir(exist_ok=True)
try:
 subprocess.run(['mkfs.exfat','-L','MPC',loop],check=True,stdout=subprocess.DEVNULL)
 subprocess.run(['mount',loop,str(mount)],check=True)
 try:
  payload=R/'out/ready-r33a_1.3';proof=json.loads((payload/'verification.json').read_text())
  (mount/'autorun').mkdir()
  for n,h in proof['payload_sha256'].items():
   data=(payload/n).read_bytes();assert hashlib.sha256(data).hexdigest()==h,n
   (mount/'autorun'/n).write_bytes(data)
  projects=mount/'MPC-Sample/Projects';projects.mkdir(parents=True);(projects/'.am-mod-connectivity').write_text('AM_CONNECT 1\n')
  os.sync()
 finally:subprocess.run(['umount',str(mount)],check=True)
finally:subprocess.run(['losetup','-d',loop],check=True)
print('Prepared isolated 1.3 VM; ports 15551..15557, SSH 12022, panel 18765. Physical SD untouched.')
