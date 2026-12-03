from pathlib import Path
import hashlib,json,subprocess
R=Path(__file__).resolve().parent;O=R/'build/arrange-midi-take';O.mkdir(exist_ok=True,parents=True)
tracked=['check_arrange_midi_take.c','src/arrange_midi_take.h','src/step_native.h','check_arrange_pad_capture.c','src/arrange_pad_capture.h',Path(__file__).name]
tracked+=['check_arrange_loop_clock.c','src/arrange_loop_clock.h']
before={n:hashlib.sha256((R/n).read_bytes()).hexdigest() for n in tracked};checks=[]
for name,cc,flags,runner in [('host','gcc',[],[]),('host-asan','gcc',['-fsanitize=address,undefined','-fno-sanitize-recover=all'],[]),('arm','aarch64-linux-gnu-gcc',[],['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808']),('arm-ubsan','aarch64-linux-gnu-gcc',['-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'],['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808'])]:
 binary=O/name;subprocess.run([cc,'-std=c11','-O1','-g','-Wall','-Wextra','-Werror',*flags,'check_arrange_midi_take.c','-o',str(binary)],cwd=R,check=True)
 result=subprocess.run([*runner,str(binary)],capture_output=True,text=True,timeout=30);print(name,result.stdout+result.stderr,flush=True);result.check_returncode();checks.append(name)
 binary=O/(name+'-pads');subprocess.run([cc,'-std=c11','-O1','-g','-Wall','-Wextra','-Werror',*flags,'check_arrange_pad_capture.c','-o',str(binary)],cwd=R,check=True)
 result=subprocess.run([*runner,str(binary)],capture_output=True,text=True,timeout=30);print(name,result.stdout+result.stderr,flush=True);result.check_returncode();checks.append(name+'-pads')
 binary=O/(name+'-loop');subprocess.run([cc,'-std=c11','-O1','-g','-Wall','-Wextra','-Werror',*flags,'check_arrange_loop_clock.c','-o',str(binary)],cwd=R,check=True)
 result=subprocess.run([*runner,str(binary)],capture_output=True,text=True,timeout=30);print(name,result.stdout+result.stderr,flush=True);result.check_returncode();checks.append(name+'-loop')
assert before=={n:hashlib.sha256((R/n).read_bytes()).hexdigest() for n in tracked}
(O/'verification.json').write_text(json.dumps(dict(passed=True,checks=checks,sources_sha256=before,hardware_tested=False),indent=2)+'\n')
