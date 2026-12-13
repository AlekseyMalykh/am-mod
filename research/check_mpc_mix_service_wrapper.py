"""Run as root under unshare -n. Test the actual packaged launch wrapper/unit limits."""
from pathlib import Path
import argparse,os,subprocess,tempfile,socket,array,time,json,shutil,hashlib,uuid
R=Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser();parser.add_argument('--output',type=Path,default=R/'out/mix1-checks');parser.add_argument('--source',type=Path,default=R/'out/mix1-servicefix-ready/mod-launcher.sh');args=parser.parse_args();O=args.output;source=args.source
text=source.read_text();assert 'TasksMax=16\n' in text
subprocess.run(['ip','link','set','lo','up'],check=True)
subprocess.run(['ip','addr','add','192.168.155.1/32','dev','lo'],check=True)
cases=[]
for profile in (1,0,2):
 with tempfile.TemporaryDirectory(prefix='am-mix-wrapper-',dir='/run') as tmp:
  p=Path(tmp);(p/'app').mkdir();(p/'storage-meta').mkdir();settings=p/'MPC-Sample/Projects';settings.mkdir(parents=True)
  (settings/'.am-mod-connectivity').write_text('AM_CONNECT '+str(profile)+'\n')
  (p/'storage-meta/save-path').write_text(str(p/'MPC-Sample')+'\n')
  old='R=/run/mpc-clone-trial-v1\n';assert text.count(old)==1
  (p/'launcher.sh').write_text(text.replace(old,'R='+tmp+'\n'))
  shutil.copyfile('/home/user/am-mod-mix-broker-host',p/'mpc-mix-broker');(p/'mpc-mix-broker').chmod(0o500)
  unit='am-mix-wrapper-'+uuid.uuid4().hex[:8]
  properties=['TasksMax=16','MemoryMax=16M','NoNewPrivileges=yes','ProtectSystem=strict','ProtectHome=yes','ReadWritePaths='+str(p/'app'),'RestrictAddressFamilies=AF_INET AF_UNIX','NetworkNamespacePath=/proc/'+str(os.getpid())+'/ns/net']
  args=['systemd-run','--quiet','--unit='+unit]
  for prop in properties:args+=['-p',prop]
  args+=['/bin/sh',str(p/'launcher.sh'),'mix-broker']
  subprocess.run(args,check=True,capture_output=True,text=True)
  listener=None
  try:
   if profile==1:
    for _ in range(100):
     if (p/'app/mpc-mix.sock').exists():break
     time.sleep(.03)
    channel=socket.socket(socket.AF_UNIX);channel.settimeout(3);channel.connect(str(p/'app/mpc-mix.sock'))
    tag,ancillary,_,_=channel.recvmsg(1,socket.CMSG_SPACE(4));assert tag==b'M'
    ids=array.array('i');ids.frombytes(ancillary[0][2]);listener=socket.socket(fileno=ids[0]);channel.close()
    assert listener.getsockname()==('192.168.155.1',8787)
    peer=socket.create_connection(('192.168.155.1',8787),timeout=2);listener.settimeout(2);accepted,_=listener.accept();peer.sendall(b'MIX1');assert accepted.recv(4)==b'MIX1';accepted.close();peer.close()
    assert subprocess.check_output(['systemctl','is-active',unit],text=True).strip()=='active'
   else:
    for _ in range(100):
     state=subprocess.check_output(['systemctl','show',unit,'-p','ActiveState','--value'],text=True).strip()
     if state in ('inactive','failed'):break
     time.sleep(.03)
    assert state=='inactive' and not(p/'app/mpc-mix.sock').exists()
   journal=subprocess.check_output(['journalctl','-u',unit,'--no-pager','-n','25'],text=True)
   assert 'Cannot fork' not in journal
   cases.append(dict(profile=profile,passed=True,listener=profile==1))
  finally:
   if listener:listener.close()
   stopped=subprocess.run(['systemctl','stop',unit],capture_output=True)
   assert stopped.returncode in (0,5),stopped.stderr
   subprocess.run(['systemctl','reset-failed',unit],capture_output=True)
proof=dict(passed=True,cases=cases,actual_packaged_launcher_sha256=hashlib.sha256(source.read_bytes()).hexdigest(),real_systemd_sandbox=True,hardware_tested=False)
(O/'service-wrapper-verification.json').write_text(json.dumps(proof,indent=2))
print('PASS exact packaged launcher under real systemd sandbox: Stereo+Mix opens/passes USB listener; Off and USB18 start no listener; no Cannot fork')
