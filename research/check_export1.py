"""Targeted ARM export menu and naming checks, normal and UBSan."""
from pathlib import Path
import argparse,hashlib,json,subprocess,resource
R=Path(__file__).resolve().parents[1];S=R/'sd-mod-session'
parser=argparse.ArgumentParser();parser.add_argument('--output',type=Path,default=R/'out/export1-checks');args=parser.parse_args();O=args.output.resolve();O.mkdir(exist_ok=True)
checks=[]
for name,source in [('naming',['check_naming_shift.c','src/phone_input.c']),('song',['check_song_ui.c']),('song-midi',['check_song_ui.c'])]:
 for sanitized in (False,True):
  label=name+('-ubsan' if sanitized else '')
  flags=['-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'] if sanitized else []
  if name=='song-midi':flags+=['-DMPC_MIDI_TOOLS=1']
  cmd=['aarch64-linux-gnu-gcc','-O1','-g','-Wall','-Wextra','-Werror','-Ibuild','-Isrc','-ffunction-sections','-fdata-sections','-mbranch-protection=standard',*flags,'-Wl,--gc-sections',*source,'-Wl,--no-as-needed','-lstdc++','-ldl','-pthread','-lm','-o',str(O/label)]
  subprocess.run(cmd,cwd=S,check=True)
  cmd=['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808',str(O/label)]
  if name.startswith('song'):cmd+=['/home/user/mpc-legacy-on14-lab/share/MPC-Sample-1.3.0.12']
  result=subprocess.run(cmd,cwd=S,capture_output=True,text=True,timeout=60,preexec_fn=lambda:resource.setrlimit(resource.RLIMIT_CORE,(0,0)))
  (O/(label+'.log')).write_text(result.stdout+result.stderr)
  assert not result.returncode,(label,result.stdout,result.stderr)
  checks.append(label);print('PASS',label,flush=True)
names=['sd-mod-session/src/phone_native.c','sd-mod-session/src/song_ui.c','sd-mod-session/check_naming_shift.c','sd-mod-session/check_song_ui.c']
proof=dict(passed=True,checks=checks,sources_sha256={n:hashlib.sha256((R/n).read_bytes()).hexdigest() for n in names},hardware_tested=False)
(O/'verification.json').write_text(json.dumps(proof,indent=2)+'\n')
