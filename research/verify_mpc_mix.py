"""Reproducible local checks; no device/SD changes. Run inside Ubuntu WSL."""
from pathlib import Path
import subprocess,os,json,hashlib,shutil,tempfile,argparse
R=Path(__file__).resolve().parents[1];S=R/'sd-mod-session';B=R/'mpc-mix-bridge'
parser=argparse.ArgumentParser();parser.add_argument('--output',type=Path,default=R/'out/mix1-checks');parser.add_argument('--build',type=Path);args=parser.parse_args();O=args.output;O.mkdir(exist_ok=True)
env={**os.environ,'CARGO_TARGET_DIR':'/home/user/am-mod-mix-target','CARGO_TARGET_AARCH64_UNKNOWN_LINUX_GNU_LINKER':'aarch64-linux-gnu-gcc'}
checks=[]
def run(name,args,cwd=R,environment=None):
 p=subprocess.run(list(map(str,args)),cwd=cwd,env=environment or env,text=True,capture_output=True,timeout=300)
 (O/(name+'.log')).write_text(p.stdout+p.stderr)
 if p.returncode:print((p.stdout+p.stderr)[-6000:],flush=True)
 p.check_returncode();checks.append(name);print('PASS',name,flush=True);return p.stdout
cargo='/home/user/.cargo/bin/cargo'
run('rust-host',[cargo,'test','--locked','-p','mpc-chop-bridge','--features','am-mod'],B)
run('sdk-host',[cargo,'test','--locked','-p','mpc-sample-sdk','--features','am-mod'],B)
run('rust-arm',[cargo,'build','--locked','--release','--target','aarch64-unknown-linux-gnu','-p','mpc-chop-bridge','--lib','--features','am-mod'],B)
bridge=Path(env['CARGO_TARGET_DIR'])/'aarch64-unknown-linux-gnu/release/libmpc_chop_bridge.so';shutil.copyfile(bridge,O/'mpc-mix-bridge.so')
symbols=run('bridge-exports',['aarch64-linux-gnu-nm','-D','--defined-only',bridge])
names={line.split()[-1] for line in symbols.splitlines() if line.split()}
assert not {'snd_pcm_writei','snd_pcm_readi','snd_pcm_readn','snd_pcm_hw_params_set_channels'}&names
assert {'am_mix_bridge_start','am_mix_bridge_sum','am_mix_bridge_write','am_mix_bridge_paint','am_mix_bridge_invalidate'}<=names
run('broker-arm',['aarch64-linux-gnu-gcc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-static',S/'src/mpc_mix_broker.c','-o',O/'mpc-mix-broker'])
run('broker-host',['gcc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror',S/'src/mpc_mix_broker.c','-o','/home/user/am-mod-mix-broker-host'])
run('preferences-build',['gcc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-fsanitize=address,undefined',S/'check_lighting_preferences.c',S/'src/music_settings.c','-pthread','-lm','-o',O/'preferences'])
run('preferences',[O/'preferences'])
run('usb',['python3','verify_usb.py'],S)
common=['aarch64-linux-gnu-gcc','-O1','-g','-std=c11','-Wall','-Wextra','-Werror','-mbranch-protection=standard','-Ibuild','-DMPC_PAD_EQ=1','-DMPC_MIX_UI_PROOF=1']
inputs=['check_pad_eq_ui.c','check_header_toggle.S','src/step_abi.S','src/music_ui.c','src/phone_input.c','src/pad_eq.c','src/pad_eq_native.c','src/music_settings.c','src/fx_eq.c','-pthread','-ldl','-lm']
for name,extra in [('ui',[]),('ui-ubsan',['-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'])]:
 run(name+'-build',common+extra+inputs+['-o',O/name],S)
 text=run(name,['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808',O/name,'/home/user/mpc-legacy-on14-lab/share/MPC-Sample-1.3.0.12',O/(name+'-draw.txt')],S)
 assert 'PASS MPC Mix menu:' in text
run('bootstrap-on-build',['aarch64-linux-gnu-gcc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-mbranch-protection=standard','-rdynamic','check_mpc_mix_bootstrap.c','-ldl','-lm','-o',O/'bootstrap-on'],S)
if args.build:
 run('sample-paint-build',['aarch64-linux-gnu-gcc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-mbranch-protection=standard','-rdynamic','check_mpc_mix_paint.c','-ldl','-lm','-o',O/'sample-paint'],S)
 run('sample-paint',['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808',O/'sample-paint','/home/user/mpc-legacy-on14-lab/share/MPC-Sample-1.3.0.12',args.build/'phone-input.so',args.build/'bootstrap-patches.bin'],S)
with tempfile.TemporaryDirectory(prefix='am-mix-profile-') as tmp:
 profile=Path(tmp)/'.am-mod-connectivity'
 for data,expected in [(b'AM_CONNECT 0\n',0),(b'AM_CONNECT 1\n',1),(b'AM_CONNECT 2\n',2),(b'AM_CONNECT 3\n',None),(b'AM_CONNECT 1',None)]:
  profile.write_bytes(data)
  p=subprocess.run(['sh','-c','. "$1"; am_mix_profile_read "$2" || exit 12; printf "%s" "$mix_profile"','profile',R/'research/mpc_mix_profile.inc.sh',tmp],capture_output=True,text=True)
  assert p.returncode==12 if expected is None else p.returncode==0 and p.stdout==str(expected)
 checks.append('strict-canonical-profile')
sources={str(p.relative_to(R)):hashlib.sha256(p.read_bytes()).hexdigest() for root in (B,S/'src') for p in root.rglob('*') if p.is_file() and p.suffix in ('.rs','.toml','.c','.h','.inc')}
proof=dict(passed=True,checks=checks,no_sdk_alsa_exports=True,bridge_sha256=hashlib.sha256(bridge.read_bytes()).hexdigest(),sources_sha256=sources,hardware_tested=False,ios_client_tested=False)
(O/'verification.json').write_text(json.dumps(proof,indent=2));print('PASS MIX1 local verification complete',len(checks),flush=True)
