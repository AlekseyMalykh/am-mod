"""Root WSL: firmware USB network config in disposable namespace, DHCP offer."""
from pathlib import Path
import argparse,hashlib,json, os, pwd, socket, struct, subprocess, tempfile, time, uuid
R=Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser();parser.add_argument('--fix3',action='store_true');args=parser.parse_args()
O=R/('out/mix3-checks' if args.fix3 else 'out/mix2-checks');O.mkdir(exist_ok=True)
def run(*a):
 result=subprocess.run(a,capture_output=True,text=True)
 assert result.returncode==0,(a,result.stdout,result.stderr)
 return result.stdout
assert os.geteuid()==0
unit='am-mix-network-'+uuid.uuid4().hex[:8]
ns=unit
with tempfile.TemporaryDirectory(prefix=unit,dir='/run') as tmp:
 p=Path(tmp)
 for name in ('config','state','empty'): (p/name).mkdir(mode=0o755)
 p.chmod(0o755)
 account=pwd.getpwnam('systemd-network')
 for name in ('state','state/links','state/leases','state/lldp'):
  (p/name).mkdir(exist_ok=True)
  os.chown(p/name,account.pw_uid,account.pw_gid)
 config=Path('/home/user/fw14/rootfs/usr/lib/systemd/network/50-usb-gadget.network').read_bytes()
 if args.fix3:
  helper=(R/'research/mpc_mix_network.inc.sh').read_text()
  assert helper in (R/'out/mix3-ready/usb-mode.sh').read_text()
  # Exercise exact helper lifecycle against temporary paths and command sinks.
  test=p/'helper.sh';test.write_text(helper.replace('/run/systemd/network',str(p/'config')))
  lifecycle='''. "$1"
systemctl() { :; }; networkctl() { :; }
ip() { echo '3: usb0 inet 192.168.155.1/28 scope global usb0'; }
am_mix_network_prepare
[ -f "$AM_MIX_NETWORK" ]
am_mix_network_owned
am_mix_network_restore
[ ! -e "$AM_MIX_NETWORK" ]
printf foreign > "$AM_MIX_NETWORK"
if am_mix_network_prepare; then exit 31; fi
if am_mix_network_restore; then exit 32; fi
[ "$(cat "$AM_MIX_NETWORK")" = foreign ]
rm "$AM_MIX_NETWORK"
'''
  run('sh','-eu','-c',lifecycle,'lifecycle',str(test))
  config=run('sh','-c','. "$1"; am_mix_network_text','config',str(test)).encode()
 (p/'config/50-usb-gadget.network').write_bytes(config)
 run('ip','netns','add',ns)
 run('ip','netns','add',ns+'-peer')
 try:
  run('ip','-n',ns,'link','add','usb0','type','veth','peer','name','peer0')
  run('ip','-n',ns,'link','set','peer0','netns',ns+'-peer')
  for name in ('lo','usb0'):run('ip','-n',ns,'link','set',name,'up')
  if not args.fix3:run('ip','-n',ns+'-peer','link','set','peer0','up')
  run('systemd-run','--quiet','--unit='+unit,'-p','NetworkNamespacePath=/run/netns/'+ns,
      '-p','Environment=SYSTEMD_LOG_LEVEL=debug',
      '-p','BindReadOnlyPaths='+str(p/'config')+':/run/systemd/network',
      '-p','BindReadOnlyPaths='+str(p/'empty')+':/etc/systemd/network',
      '-p','BindReadOnlyPaths='+str(p/'empty')+':/usr/lib/systemd/network',
      '-p','BindPaths='+str(p/'state')+':/run/systemd/netif',
      '/usr/lib/systemd/systemd-networkd')
  for _ in range(100):
   addr=run('ip','-n',ns,'-4','-o','addr','show','usb0')
   if '192.168.155.1/28' in addr:break
   time.sleep(.1)
  assert '192.168.155.1/28' in addr,run('journalctl','-u',unit,'--no-pager','-n','30')
  if args.fix3:
   assert 'LOWER_UP' not in run('ip','-n',ns,'link','show','usb0')
   run('ip','-n',ns+'-peer','link','set','peer0','up')
  time.sleep(1)
  # A real DHCP DISCOVER from the USB peer must receive an OFFER.
  client=p/'dhcp.py'
  client.write_text('''import socket,struct,json
s=socket.socket(socket.AF_INET,socket.SOCK_DGRAM);s.setsockopt(socket.SOL_SOCKET,socket.SO_BINDTODEVICE,b'peer0\\0');s.setsockopt(socket.SOL_SOCKET,socket.SO_BROADCAST,1);s.settimeout(4);s.bind(('',68))
mac=bytes.fromhex(open('/sys/class/net/peer0/address').read().strip().replace(':',''))
xid=0x4d504331
packet=struct.pack('!BBBBIHH4s4s4s4s16s64s128s',1,1,6,0,xid,0,0x8000,b'\\0'*4,b'\\0'*4,b'\\0'*4,b'\\0'*4,mac,b'',b'')+bytes.fromhex('63825363350101370401033633ff')
r=socket.socket(socket.AF_PACKET,socket.SOCK_RAW,socket.htons(0x0800));r.bind(('peer0',0));r.settimeout(4)
s.sendto(packet.ljust(300,b'\\0'),('255.255.255.255',67))
while True:
 frame=r.recv(4096);ip=frame[14:];ihl=(ip[0]&15)*4
 if ip[9]!=17 or struct.unpack('!HH',ip[ihl:ihl+4])!=(67,68):continue
 data=ip[ihl+8:];peer=(socket.inet_ntoa(ip[12:16]),67);break
assert data[0]==2 and struct.unpack('!I',data[4:8])[0]==xid
assert bytes.fromhex('350102') in data[240:]
address=socket.inet_ntoa(data[16:20]);assert address.startswith('192.168.155.') and address!='192.168.155.1'
print(json.dumps(dict(dhcp_offer=address,server=peer[0])))
''')
  offer=json.loads(run('ip','netns','exec',ns+'-peer','python3',str(client)))
  proof=dict(passed=True,firmware_config=not args.fix3,ram_ipv4_config=args.fix3,configured_without_carrier=args.fix3,helper_lifecycle_verified=args.fix3,usb_ipv4=True,**offer,hardware_tested=False)
  if args.fix3:proof['network_helper_sha256']=hashlib.sha256(helper.encode()).hexdigest()
  (O/'usb-network-verification.json').write_text(json.dumps(proof,indent=2))
  print('PASS firmware USB IPv4 and real DHCP offer in isolated namespace:',offer)
 finally:
  journal=run('journalctl','-u',unit,'--no-pager','-n','200')
  (O/'usb-network.log').write_text(journal)
  print('\n'.join(line for line in journal.splitlines() if 'DHCP' in line or 'fail' in line.lower()))
  subprocess.run(['systemctl','stop',unit],capture_output=True)
  subprocess.run(['systemctl','reset-failed',unit],capture_output=True)
  run('ip','netns','del',ns)
  run('ip','netns','del',ns+'-peer')
