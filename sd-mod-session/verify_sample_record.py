from pathlib import Path
import hashlib,json,os,subprocess
R=Path(__file__).resolve().parent;O=R/'build/sample-record';O.mkdir(parents=True,exist_ok=True)
sources=['check_sample_record.cc','src/sample_record.cc'];tracked=sources+['src/sample_record.h',Path(__file__).name];sha=lambda f:hashlib.sha256((R/f).read_bytes()).hexdigest();tracked+=['src/sample_record_loop.inc'];tracked+=['src/arrange_capture_clock.h', 'src/arrange_tempo_prepared.h', 'src/sample_record.h', 'src/sample_record_timeline.inc', 'src/record_count_in.h']
before={f:sha(f) for f in tracked};checks=[]
for mode,cc,flags,run in [('host','g++',[],[]),('host-asan','g++',['-fsanitize=address,undefined','-fno-sanitize-recover=all'],[]),('arm','aarch64-linux-gnu-g++',['-mbranch-protection=standard'],['qemu-aarch64','-L',os.environ.get('MPC_QEMU_SYSROOT','/home/user/mpc-rootfs-user-20260808')]),('arm-ubsan','aarch64-linux-gnu-g++',['-mbranch-protection=standard','-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'],['qemu-aarch64','-L',os.environ.get('MPC_QEMU_SYSROOT','/home/user/mpc-rootfs-user-20260808')])]:
 binary=O/mode;directory=O/(mode+'-takes');directory.mkdir(exist_ok=True)
 subprocess.run([cc,'-std=c++17','-O1','-g','-Wall','-Wextra','-Werror',*flags,*sources,'-Wl,--wrap=write','-Wl,--wrap=fsync','-Wl,--wrap=calloc','-Wl,--wrap=free','-lm','-pthread','-o',str(binary)],cwd=R,check=True)
 p=subprocess.run([*run,str(binary),str(directory)],cwd=R,text=True,capture_output=True,timeout=45);(O/(mode+'.log')).write_text(p.stdout+p.stderr);print(mode+': '+p.stdout+p.stderr,flush=True);p.check_returncode();checks.append(mode)
assert before=={f:sha(f) for f in tracked};(O/'verification.json').write_text(json.dumps(dict(passed=True,checks=checks,sources_sha256=before,hardware_tested=False,real_wav_io=True),indent=2)+'\n')
