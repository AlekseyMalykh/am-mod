"""Read/control only the separate r33a test VM; capture its native LCD."""
from pathlib import Path
import argparse,hashlib,json,sys,time,urllib.request
R=Path(__file__).resolve().parents[1];L=Path('/home/user/am-r33a-lab')
sys.path.insert(0,str(L));import lab
assert Path(lab.RUN)==L/'out/run'
assert str(L/'out/run/emmc.qcow2') in json.dumps(lab.qmp('query-block'))
p=argparse.ArgumentParser();p.add_argument('stage',choices=['initial','song','pattern','export','stems','wet','idle','idle-caret','encoder','pads','space','dismiss']);a=p.parse_args()
def control(name,action='press',**kwargs):
 data=json.dumps(dict(name=name,action=action,**kwargs)).encode()
 return urllib.request.urlopen(urllib.request.Request('http://127.0.0.1:18765/control',method='POST',data=data),timeout=5).read()
def press(name):control(name,value=100);time.sleep(.15);control(name,'release');time.sleep(.5)
def shift_b1():control('SHIFT');time.sleep(.8);press('SCREEN 1');time.sleep(.8);control('SHIFT','release');time.sleep(1)
def capture(name):
 out=R/'out/r33a-checks'/('vm13-'+name+'.ppm');result=lab.qmp('screendump',filename=str(out));assert 'error' not in result,result;assert out.exists();print(out);return out
if a.stage=='initial':
 print(lab.guest('uname -r; systemctl is-active mpc-clone-trial-v1-clone.service; wget -T 3 -q -O - http://192.168.155.1:8787/api/health',timeout=15).decode())
 print([name for name in json.loads((L/'panel/controls.json').read_text())['controls'] if any(s in name for s in ('SONG','SHIFT','SCREEN','DATA','PAD'))][:30])
elif a.stage=='space':
 # The native 400MiB reserve exceeds this small test card's free space.
 # After verified startup, temporarily park its redundant payload copies on
 # the private host share. The live app/library remain in verified RAM.
 print(lab.guest('''set -e
mkdir -p /run/r33a-lab-share
mount -t 9p -o trans=virtio,version=9p2000.L lab /run/r33a-lab-share
test ! -e /run/r33a-lab-share/r33a13-test-sd-app-cache
test ! -e /run/r33a-lab-share/r33a13-test-sd-library-cache
mv /media/MPC/autorun/MPC-Sample-1.3.0.12 /run/r33a-lab-share/r33a13-test-sd-app-cache
mv /media/MPC/autorun/phone-input.so /run/r33a-lab-share/r33a13-test-sd-library-cache
df -m /media/MPC
''',timeout=30).decode())
elif a.stage=='song':press('STOP');control('SHIFT');time.sleep(.8);press('PAD 12');time.sleep(.8);control('SHIFT','release');time.sleep(1)
elif a.stage=='pattern':press('PAD 1')
elif a.stage=='dismiss':press('SCREEN 3')
elif a.stage=='export':shift_b1()
elif a.stage in ('stems','wet'):
 # DATA is a relative encoder; one clockwise tick selects the first Stems.
 if a.stage=='wet':press('SCREEN 1')
 press('SAMPLE');control('SHIFT');time.sleep(.8);press('PAD 12');time.sleep(.8);control('SHIFT','release');time.sleep(1)
 press('SCREEN 1');press('SCREEN 1');shift_b1();capture('stems-menu');control('DATA','turn',value=2 if a.stage=='wet' else 1);time.sleep(.8);capture('stems-selected');press('SCREEN 3');time.sleep(3)
elif a.stage=='idle':time.sleep(2)
elif a.stage=='idle-caret':
 proof_file=R/'out/r33a-checks/vm13-idle-caret-verification.json'
 proof_file.write_text(json.dumps(dict(passed=False,reason='test in progress; require unobscured native naming header')))
 # Reference was visually inspected as Cancel / Erase / Do It + Input(K1),
 # not taken automatically from whichever dialog happens to be on screen.
 reference=(R/'out/r33a-checks/vm13-name-reference.ppm').read_bytes().split(b'\n255\n',1)[1]
 hashes=[]
 for frame in range(16):
  file=capture('idle-caret-%02d'%frame);header,pixels=file.read_bytes().split(b'\n255\n',1)
  assert b'320 240' in header and len(pixels)==320*240*3
  assert pixels[:320*32*3]==reference[:320*32*3],'Naming dialog obscured or closed'
  footer=lambda data:b''.join(data[(y*320+35)*3:(y*320+114)*3] for y in range(188,233))
  assert footer(pixels)==footer(reference),'Pads K1 footer absent or changed'
  crop=b''.join(pixels[(y*320+4)*3:(y*320+316)*3] for y in range(110,175))
  hashes.append(hashlib.sha256(crop).hexdigest());time.sleep(.25)
 proof=dict(passed=len(set(hashes))==1,frames=16,unique_name_field_images=len(set(hashes)),region=[4,110,316,175],verified_naming_header_and_pads_footer=True,hardware_tested=False,actual_vm_native_renderer=True)
 proof_file.write_text(json.dumps(proof,indent=2));print(proof);assert proof['passed']
elif a.stage in ('encoder','pads'):control('K1','set',value=0 if a.stage=='encoder' else 127);time.sleep(1)
capture(a.stage)
