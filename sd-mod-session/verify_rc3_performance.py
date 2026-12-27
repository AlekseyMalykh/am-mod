from pathlib import Path
import hashlib,json,os,subprocess
R=Path(__file__).resolve().parent;O=R/'build/rc3-performance';O.mkdir(exist_ok=True)
sources=['src/performance_pad_light.inc','check_repeat_latch.c','src/repeat_latch.inc','src/repeat_gesture.h','src/chords_history.inc','check_chords_history.c','check_synth_chord_performance.c','src/synth_chords.inc','src/synth_input_policy.h','src/chords.c','src/chords.h','src/synth.h','src/synth_archive.h','check_resample_queue_lifetime.c','src/resample_queue.cc','src/resample_queue.h','check_fx_native.c',Path(__file__).name]
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest();before={n:sha(R/n) for n in sources};checks=[]
for mode,prefix,flags,runner in [('host','',[],[]),('host-asan','',['-fsanitize=address,undefined','-fno-sanitize-recover=all'],[]),('arm','aarch64-linux-gnu-',[],['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808']),('arm-ubsan','aarch64-linux-gnu-',['-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'],['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808'])]:
 for name,test,extra in [('repeat','check_repeat_latch.c',[]),('history','check_chords_history.c',[]),('chords','check_synth_chord_performance.c',['src/chords.c'])]:
  binary=O/(mode+'-'+name);subprocess.run([prefix+'gcc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror',*flags,test,*extra,'-pthread','-lm','-o',str(binary)],cwd=R,check=True)
  p=subprocess.run([*runner,str(binary)],text=True,capture_output=True,timeout=30);(O/(mode+'-'+name+'.log')).write_text(p.stdout+p.stderr);print(mode,name,p.stdout+p.stderr,flush=True);p.check_returncode();checks.append(mode+'-'+name)
 if not prefix:continue
 stock=Path(os.environ['MPC_STOCK_APP']);assert sha(stock)=='b6584cba76e416e432ad202509099d34373dc2c3d6a8fb625f5678bf0193b508'
 objects=[]
 for source in ['check_resample_queue_lifetime.c','src/resample_queue.cc']:
  obj=O/(mode+'-'+Path(source).name+'.o');objects.append(str(obj));cpp=source.endswith('.cc')
  subprocess.run([prefix+('g++' if cpp else 'gcc'),'-std=c++17' if cpp else '-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-Wno-unused-function','-ffunction-sections','-fdata-sections',*flags,'-c',source,'-o',str(obj)],cwd=R,check=True)
 binary=O/(mode+'-queue');subprocess.run([prefix+'g++',*flags,*objects,'-Wl,--gc-sections','-pthread','-ldl','-lm','-o',str(binary)],cwd=R,check=True)
 p=subprocess.run([*runner,str(binary),str(stock)],text=True,capture_output=True,timeout=30);(O/(mode+'-queue.log')).write_text(p.stdout+p.stderr);print(mode,'queue',p.stdout+p.stderr,flush=True);p.check_returncode();checks.append(mode+'-queue')
assert before=={n:sha(R/n) for n in sources}
(O/'verification.json').write_text(json.dumps(dict(passed=True,checks=checks,sources_sha256=before,hardware_tested=False,native_queue_elf=True),indent=2))
