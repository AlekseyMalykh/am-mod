"""Root, disposable outer netns; actual ARM AM + Rust runs in another netns."""
import argparse,json,os,pathlib,shutil,socket,subprocess,sys,time,urllib.request
R=pathlib.Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser();parser.add_argument('--output',type=pathlib.Path,default=R/'out/mix1-checks');parser.add_argument('--build',type=pathlib.Path,default=R/'out/r32e1-mix1-final');args=parser.parse_args();O=args.output;B=args.build
APP=pathlib.Path('/run/mpc-trial-app');assert not APP.exists(),'Refusing existing runtime'
subprocess.run(['ip','link','set','lo','up'],check=True)
subprocess.run(['ip','addr','add','192.168.155.1/32','dev','lo'],check=True)
APP.mkdir(mode=0o700);shutil.copyfile(O/'mpc-mix-bridge.so',APP/'mpc-mix-bridge.so')
broker=child=None
log=(O/'integrated-network.log').open('w')
try:
 broker=subprocess.Popen(['/home/user/am-mod-mix-broker-host',str(APP/'mpc-mix.sock')],stdout=log,stderr=log)
 child=subprocess.Popen(['unshare','-n','--','qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808',str(O/'bootstrap-on'),'/home/user/mpc-legacy-on14-lab/share/MPC-Sample-1.3.0.12',str(B/'phone-input.so'),str(B/'bootstrap-patches.bin')],env={**os.environ,'AM_MIX_BOOTSTRAP_SERVE':'1'},stdout=log,stderr=log)
 opener=urllib.request.build_opener(urllib.request.ProxyHandler({}))
 health=None
 for _ in range(120):
  if child.poll() is not None:break
  try:health=json.loads(opener.open('http://192.168.155.1:8787/api/health',timeout=.3).read());break
  except OSError:time.sleep(.05)
 assert health is not None,'No actual ARM bridge health'
 state=json.loads(opener.open('http://192.168.155.1:8787/api/state',timeout=3).read())
 assert state['apiVersion']==1 and state['padInsert'] and state['masterInsert'] and not state['sequenceClock'] and not state['saveSupported']
 ws=socket.create_connection(('192.168.155.1',8787),timeout=3)
 ws.sendall(b'GET /api/events HTTP/1.1\r\nHost: 192.168.155.1:8787\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Version: 13\r\nSec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\n\r\n')
 data=b''
 while b'\r\n\r\n' not in data:data+=ws.recv(8192)
 assert b'101 Switching Protocols' in data
 head,frame=data.split(b'\r\n\r\n',1)
 if not frame:frame=ws.recv(8192)
 assert frame and frame[0]&15 in (1,9),'No events WS frame'
 ws.close()
 assert child.wait(timeout=25)==0,'ARM integrated harness failed'
 log.flush();assert 'PASS ARM integrated Mix On:' in (O/'integrated-network.log').read_text()
 proof=dict(passed=True,actual_arm_bridge=True,isolated_application_network=True,health=health,capabilities=state,websocket_upgrade=True,websocket_frame=True,hardware_tested=False,ios_client_tested=False)
 (O/'integrated-network-verification.json').write_text(json.dumps(proof,indent=2))
 print('PASS actual ARM AM + Rust bridge: HTTP health/state and WebSocket events through passed host USB socket, with the application still isolated')
finally:
 for process in (child,broker):
  if process and process.poll() is None:process.terminate();process.wait(timeout=5)
 log.close()
 for name in ('mpc-mix.sock','mpc-mix-bridge.so'):
  path=APP/name
  if path.exists():path.unlink()
 APP.rmdir()
