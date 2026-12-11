from pathlib import Path
import hashlib,json,os,subprocess
R=Path(__file__).resolve().parent;O=R/'build/arrange-tempo';O.mkdir(exist_ok=True)
stock=Path(os.environ['MPC_STOCK_APP']);assert hashlib.sha256(stock.read_bytes()).hexdigest()=='b6584cba76e416e432ad202509099d34373dc2c3d6a8fb625f5678bf0193b508'
tracked=['check_arrange_tempo_clock.inc','src/arrange_tempo_clock.c','src/arrange_tempo_clock.h','src/arrange_tempo_runtime.c','src/arrange_tempo_runtime.h','src/arrange_tempo_native.S','src/arrange_tempo_map.c','src/arrange_tempo_map.h','src/arrange_meter_map.h','src/arrange_independent.c','src/arrange_independent.h','src/midi_native.c','check_arrange_tempo_native.c','check_arrange_tempo_native.S','check_arrange_independent.c',Path(__file__).name]
before={s:hashlib.sha256((R/s).read_bytes()).hexdigest() for s in tracked};checks=[]
for mode,flags in [('arm',[]),('arm-ubsan',['-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'])]:
 binary=O/mode
 subprocess.run(['aarch64-linux-gnu-gcc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-mbranch-protection=standard',*flags,'check_arrange_tempo_native.c','check_arrange_tempo_native.S','src/arrange_tempo_native.S','src/arrange_tempo_runtime.c','src/arrange_tempo_clock.c','src/arrange_independent.c','src/arrange_tempo_map.c','-ldl','-lm','-o',str(binary)],cwd=R,check=True)
 p=subprocess.run(['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808',str(binary),str(stock)],cwd=R,text=True,capture_output=True,timeout=60);(O/(mode+'.log')).write_text(p.stdout+p.stderr);print(p.stdout+p.stderr,flush=True);p.check_returncode();checks.append(mode)
 binary=O/(mode+'-emission')
 subprocess.run(['aarch64-linux-gnu-gcc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror',*flags,'-Isrc','check_arrange_independent.c','src/arrange_independent.c','-o',str(binary)],cwd=R,check=True)
 p=subprocess.run(['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808',str(binary)],cwd=R,text=True,capture_output=True,timeout=60);(O/(mode+'-emission.log')).write_text(p.stdout+p.stderr);print(p.stdout+p.stderr,flush=True);p.check_returncode();checks.append(mode+'-emission')
assert before=={s:hashlib.sha256((R/s).read_bytes()).hexdigest() for s in tracked}
(O/'verification.json').write_text(json.dumps(dict(passed=True,checks=checks,sources_sha256=before,hardware_tested=False,native_getter_executed=True,native_clock_setter_executed=True,native_clock_adapter_connected=True,native_pulse_phase_verified=True,tempo_control_rate='once_per_live_buffer',intra_pulse_clock_mutation=False,seq128_independent_live=False,emission_engine_boundary='fixture'),indent=2)+'\n')
