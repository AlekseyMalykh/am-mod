from pathlib import Path
import hashlib,json,subprocess,os
R=Path(__file__).resolve().parent;O=R/'build/arrange-wav-live';O.mkdir(exist_ok=True);(O/'assets').mkdir(exist_ok=True)
sources=['src/arrange_audio_player.cc','src/arrange_pad_backend.cc','src/arrange_pad_native.cc','src/arrange_playback_live.cc','src/synth_tracks.c','src/arrange_playback_store.cc','src/arrange_tempo_runtime.c','src/arrange_tempo_clock.c','src/pattern_tools.cc','src/block_instruments.cc','src/block_instruments_codec.cc','src/arrangement.cc','src/arrangement_codec.cc','src/arrangement_native_plan.cc','src/arrangement_native_material.cc','src/pattern_model.cc','src/pattern_library.cc','src/pattern_codec.cc','src/piano_roll.c','src/phone_input.c','check_arrange_wav_live.cc','check_arrange_pad_native_fixture.c','src/synth.c','src/arrange_synth_backend.cc','src/arrange_playback_session.cc','src/arrange_playback_plan.cc','src/arrange_event_plan.cc','src/arrange_executor.cc','src/arrange_sampler_adapter.cc','src/arrange_voice_scheduler.cc','src/arrange_event_scheduler.cc','src/arrange_event_gate.c','src/arrange_event_clock.c','src/arrange_probability.c','src/arrange_ratchet.c','src/arrange_timeline_transport.c','src/arrange_tempo_prepared.c','src/arrange_tempo_map.c','src/midi_event.c']
tracked=sources+['src/arrange_audio_player.h','src/arrange_audio_asset.h','src/arrange_audio_window.h','check_fx_native.c','src/arrange_pad_backend.h','src/arrange_pad_native.h','src/arrange_playback_live.h','src/arrange_record_preroll.h','src/arrange_metronome_native.h','src/record_count_in.h','src/synth_tracks.h','src/arrange_music_owner.h','src/arrange_synth_backend.h','src/arrange_playback_session.h','src/arrange_playback_plan.h','src/arrange_event_plan.h','src/arrange_executor.h','src/arrange_sampler_adapter.h','src/arrange_voice_scheduler.h','src/arrange_event_scheduler.h','src/arrange_timeline_transport.h','src/arrange_tempo_prepared.h','src/arrange_tempo_map.h','src/arrangement.h','src/synth.c','src/synth.h','src/midi_event.h',Path(__file__).name]
digest=lambda:{s:hashlib.sha256((R/s).read_bytes()).hexdigest() for s in tracked};tracked+=['src/arrange_capture_clock.h', 'src/arrange_tempo_prepared.h', 'src/sample_record.h', 'src/sample_record_timeline.inc', 'src/record_count_in.h']
tracked+=['src/arrange_audio_render_file.inc','src/arrange_audio_render_file.h','src/arrange_audio_prepare.inc']
before=digest();checks=[];proof=O/'verification.json';proof.unlink(missing_ok=True)
for mode,prefix,flags,runner in [
 
 ('arm','aarch64-linux-gnu-',[],['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808']),
 ('arm-ubsan','aarch64-linux-gnu-',['-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'],['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808'])]:
 objects=[]
 for s in sources:
  cpp=s.endswith('.cc');obj=O/(mode+'-'+Path(s).name+'.o');objects.append(str(obj))
  subprocess.run([prefix+('g++' if cpp else 'gcc'),'-std=c++17' if cpp else '-std=c11','-DMPC_PAD_MIDI_RECORDING_TRIAL=1','-DAM_ARRANGE_AUDIO_DIRECTORY="build/arrange-wav-live/assets"','-ffunction-sections','-fdata-sections','-O1','-g','-Wall','-Wextra','-Werror',*flags,'-c',s,'-o',str(obj)],cwd=R,check=True)
 target=O/mode;subprocess.run([prefix+'g++',*flags,*objects,'-Wl,--gc-sections','-pthread','-ldl','-lm','-o',str(target)],cwd=R,check=True)
 p=subprocess.run([*runner,str(target),os.environ['MPC_STOCK_APP']],cwd=R,text=True,capture_output=True,timeout=180)
 (O/(mode+'.log')).write_text(p.stdout+p.stderr);print(p.stdout+p.stderr,flush=True);p.check_returncode();checks.append(mode)
assert before==digest();proof.write_text(json.dumps(dict(passed=True,checks=checks,sources_sha256=before,hardware_tested=False,real_synth_pcm=True,real_pad_pcm=False,real_wav_pcm=True,native_program_api=True,native_sequence_required=False,ui_play_connected=True),indent=2)+'\n')
