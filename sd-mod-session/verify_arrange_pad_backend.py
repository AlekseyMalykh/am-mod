from pathlib import Path
import hashlib,json,subprocess,os
R=Path(__file__).resolve().parent;O=R/'build/arrange-pad-backend';O.mkdir(exist_ok=True)
sources=['check_arrange_pad_backend.cc', 'check_arrange_pad_native_fixture.c', 'src/arrange_pad_backend.cc', 'src/arrange_pad_native.cc', 'src/arrange_playback_session.cc', 'src/arrange_playback_plan.cc', 'src/arrange_event_plan.cc', 'src/arrange_executor.cc', 'src/arrange_sampler_adapter.cc', 'src/arrange_voice_scheduler.cc', 'src/arrange_event_scheduler.cc', 'src/arrange_event_gate.c', 'src/arrange_event_clock.c', 'src/arrange_probability.c', 'src/arrange_ratchet.c', 'src/arrange_timeline_transport.c', 'src/arrange_tempo_prepared.c', 'src/arrange_tempo_map.c', 'src/midi_event.c']
tracked=sources+['src/arrange_pad_backend.h','src/arrange_pad_native.h','check_fx_native.c',Path(__file__).name]
digest=lambda:{s:hashlib.sha256((R/s).read_bytes()).hexdigest() for s in tracked}
before=digest();checks=[];proof=O/'verification.json';proof.unlink(missing_ok=True)
stock=Path(os.environ['MPC_STOCK_APP']);assert hashlib.sha256(stock.read_bytes()).hexdigest()=='b6584cba76e416e432ad202509099d34373dc2c3d6a8fb625f5678bf0193b508'
for mode,flags in [('arm',[]),('arm-ubsan',['-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'])]:
 objects=[]
 for s in sources:
  cpp=s.endswith('.cc');o=O/(mode+'-'+Path(s).name+'.o');objects.append(str(o))
  subprocess.run(['aarch64-linux-gnu-'+('g++' if cpp else 'gcc'),'-std=c++11' if cpp else '-std=c11','-DMPC_PAD_MIDI_RECORDING_TRIAL=1','-ffunction-sections','-fdata-sections','-O1','-g','-Wall','-Wextra','-Werror',*flags,'-c',s,'-o',str(o)],cwd=R,check=True)
 target=O/mode;subprocess.run(['aarch64-linux-gnu-g++',*flags,*objects,'-Wl,--gc-sections','-pthread','-ldl','-lm','-o',str(target)],cwd=R,check=True)
 p=subprocess.run(['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808',str(target),str(stock)],cwd=R,text=True,capture_output=True,timeout=60)
 (O/(mode+'.log')).write_text(p.stdout+p.stderr);print(p.stdout+p.stderr,flush=True);p.check_returncode();checks.append(mode)
assert before==digest();proof.write_text(json.dumps(dict(passed=True,checks=checks,sources_sha256=before,hardware_tested=False,native_program_api=True,native_voice_release=True,real_pad_pcm=False),indent=2)+'\n')
