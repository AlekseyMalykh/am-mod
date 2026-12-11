from pathlib import Path
import hashlib,json,os,subprocess
R=Path(__file__).resolve().parent;O=R/'build/sample-record-timeline';O.mkdir(exist_ok=True,parents=True)
tracked=['src/sample_record.h','src/sample_record.cc','src/sample_record_loop.inc','src/sample_record_timeline.inc','src/arrange_capture_clock.h','src/arrange_tempo_prepared.h','src/arrange_tempo_map.h','src/record_count_in.h','check_sample_record_timeline.cc',Path(__file__).name]
before={n:hashlib.sha256((R/n).read_bytes()).hexdigest() for n in tracked};checks=[]
for name,cc,flags,runner in [('host','g++',[],[]),('host-asan','g++',['-fsanitize=address,undefined','-fno-sanitize-recover=all'],[]),('arm','aarch64-linux-gnu-g++',[],['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808']),('arm-ubsan','aarch64-linux-gnu-g++',['-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'],['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808'])]:
 target=O/name;directory=O/(name+'-takes');directory.mkdir(exist_ok=True)
 subprocess.run([cc,'-std=c++17','-O1','-g','-Wall','-Wextra','-Werror',*flags,'check_sample_record_timeline.cc','src/sample_record.cc','-Wl,--wrap=write,--wrap=fsync','-pthread','-lm','-o',str(target)],cwd=R,check=True)
 result=subprocess.run([*runner,str(target),str(directory)],cwd=R,text=True,capture_output=True,timeout=60);(O/(name+'.log')).write_text(result.stdout+result.stderr);print(result.stdout+result.stderr,flush=True);result.check_returncode();checks.append(name)
assert before=={n:hashlib.sha256((R/n).read_bytes()).hexdigest() for n in tracked}
(O/'verification.json').write_text(json.dumps(dict(passed=True,checks=checks,sources_sha256=before,hardware_tested=False,real_wav_io=True),indent=2)+'\n')
