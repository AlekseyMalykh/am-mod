from pathlib import Path
import hashlib,json,subprocess
R=Path(__file__).resolve().parent;O=R/'build/arrange-playback-session';O.mkdir(exist_ok=True)
sources=['check_arrange_playback_session.cc','src/arrange_playback_session.cc','src/arrange_playback_plan.cc','src/arrange_event_plan.cc','src/arrange_executor.cc','src/arrange_sampler_adapter.cc','src/arrange_voice_scheduler.cc','src/arrange_event_scheduler.cc','src/arrange_event_gate.c','src/arrange_event_clock.c','src/arrange_probability.c','src/arrange_ratchet.c','src/arrange_timeline_transport.c','src/arrange_tempo_prepared.c','src/arrange_tempo_map.c']
tracked=sources+['src/arrange_playback_session.h','src/arrange_playback_plan.h','src/arrange_event_plan.h','src/arrange_executor.h','src/arrange_sampler_adapter.h','src/arrange_voice_scheduler.h','src/arrange_event_scheduler.h','src/arrange_timeline_transport.h','src/arrange_tempo_prepared.h','src/arrange_tempo_map.h','src/arrangement.h',Path(__file__).name]
digest=lambda:{s:hashlib.sha256((R/s).read_bytes()).hexdigest() for s in tracked}
before=digest();checks=[];proof=O/'verification.json';proof.unlink(missing_ok=True)
for mode,prefix,flags,runner in [
 ('host-ubsan','',['-fsanitize=undefined','-fno-sanitize-recover=all'],[]),
 ('arm','aarch64-linux-gnu-',[],['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808']),
 ('arm-ubsan','aarch64-linux-gnu-',['-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'],['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808'])]:
 objects=[]
 for s in sources:
  cpp=s.endswith('.cc');obj=O/(mode+'-'+Path(s).name+'.o');objects.append(str(obj))
  subprocess.run([prefix+('g++' if cpp else 'gcc'),'-std=c++17' if cpp else '-std=c11','-O1','-g','-Wall','-Wextra','-Werror',*flags,'-c',s,'-o',str(obj)],cwd=R,check=True)
 target=O/mode;subprocess.run([prefix+'g++',*flags,*objects,'-pthread','-lm','-o',str(target)],cwd=R,check=True)
 p=subprocess.run([*runner,str(target)],cwd=R,text=True,capture_output=True,timeout=60)
 (O/(mode+'.log')).write_text(p.stdout+p.stderr);print(p.stdout+p.stderr,flush=True);p.check_returncode();checks.append(mode)
assert before==digest()
proof.write_text(json.dumps(dict(passed=True,checks=checks,sources_sha256=before,hardware_tested=False,native_dispatch_enabled=False),indent=2)+'\n')
