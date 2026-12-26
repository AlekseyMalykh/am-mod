from pathlib import Path
import os,subprocess,hashlib,json
R=Path(__file__).resolve().parent;O=R/'build/rc3-record-ui';O.mkdir(parents=True,exist_ok=True)
(O/'verification.json').unlink(missing_ok=True)
stock=Path(os.environ['MPC_STOCK_APP']);assert hashlib.sha256(stock.read_bytes()).hexdigest()=='b6584cba76e416e432ad202509099d34373dc2c3d6a8fb625f5678bf0193b508'
core=['src/pattern_tools.cc','src/block_instruments.cc','src/block_instruments_codec.cc','src/arrangement.cc','src/arrangement_codec.cc','src/arrangement_native_plan.cc','src/pattern_model.cc','src/pattern_library.cc','src/pattern_codec.cc','src/piano_roll.c','src/midi_event.c','src/phone_input.c']
core+=['src/arrangement_native_material.cc']
core+=['src/record_count_in.c','src/sample_record_ui.c','src/sample_record.cc','src/mixer_model.c','src/fx_chain.c','src/fx_own.c','src/compressor_dsp.c','src/fx_eq.c','check_arrange_record_ui.c','check_arrange_record_colours.c']
tracked=core+['src/song_ui.c','src/song_ui.h','src/arrangement_ui.inc','src/arrangement.h','src/block_instruments.h','src/pattern_instruments.inc','src/pattern_tools.h','src/sample_record.h','src/sample_record_ui.h','src/sample_record_native.h','check_song_ui.c','check_fx_native.c',Path(__file__).name]
tracked+=['src/arrange_midi_take.h','src/arrange_midi_ui.inc','src/synth_archive.h']
tracked+=['src/record_count_in.h','check_joint_record.inc','check_recorder_track_delete.inc','src/arrange_preview.inc','src/phone_input.h']
tracked+=['src/record_count_in.h','src/native_meter.h']
tracked+=['check_record_capacity.inc','check_pads_record.inc']
tracked+=['src/arrange_record_into.inc']
tracked+=['check_overdub_record.inc','check_parallel_tracks.inc']
tracked+=['src/arrange_join_patterns.inc']
tracked+=['check_block_edit_ui.inc']
tracked+=['src/pattern_clip_window.inc']
tracked+=['check_loop_record.inc','src/arrange_loop_clock.h','src/arrange_loop_record.inc']
tracked+=['check_song_loop_range.inc','src/sample_record_loop.inc','check_arrange_mixer_transport.inc']
tracked+=['src/arrange_transport.h','src/arrange_transport_native.inc']
tracked+=['src/arrange_audio_asset.h', 'src/ui_choice_arrows.h']
tracked+=['check_record_auto.inc']
tracked+=['src/pattern_manager.inc','src/arrange_library_ui.inc','src/pattern_library.h']
tracked+=['src/arrange_track_record.inc','check_track_record.inc','check_record_levels.inc','check_audio_over_midi.inc']
tracked+=['check_own_record.inc','check_own_audio_loop.inc','src/arrange_capture_clock.h','src/sample_record_timeline.inc','src/arrange_playback_live.h','src/arrange_record_preroll.h']
tracked+=['src/synth_channel.h','src/arrange_tempo_ui.inc','src/arrange_tempo_map.h','check_tempo_ui.inc'];tracked+=['src/arrange_capture_clock.h', 'src/arrange_tempo_prepared.h', 'src/sample_record.h', 'src/sample_record_timeline.inc', 'src/record_count_in.h']
tracked += ["check_rc3_record_ui.inc"]
before={s:hashlib.sha256((R/s).read_bytes()).hexdigest() for s in tracked};checks=[]
for mode,flags in [('arm',[]),('arm-ubsan',['-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'])]:
 objects=[]
 for source in core:
  cpp=source.endswith('.cc');obj=O/(mode+'-'+Path(source).name+'.o');objects.append(str(obj))
  subprocess.run(['aarch64-linux-gnu-g++' if cpp else 'aarch64-linux-gnu-gcc','-std=c++17' if cpp else '-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-Wno-unused-function','-DAM_RC3_RECORD_UI=1','-Ibuild',*flags,'-c',source,'-o',str(obj)],cwd=R,check=True)
 target=O/mode;subprocess.run(['aarch64-linux-gnu-g++',*flags,*objects,'-pthread','-ldl','-lm','-o',str(target)],cwd=R,check=True)
 directory=O/(mode+'-takes');directory.mkdir(exist_ok=True)
 p=subprocess.run(['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808',str(target),str(stock),str(directory)],cwd=R,text=True,capture_output=True,timeout=60);(O/(mode+'.log')).write_text(p.stdout+p.stderr);print(p.stdout+p.stderr,flush=True);p.check_returncode();checks.append(mode)
assert before=={s:hashlib.sha256((R/s).read_bytes()).hexdigest() for s in tracked}
(O/'verification.json').write_text(json.dumps(dict(passed=True,checks=checks,sources_sha256=before,hardware_tested=False,real_store=True,native_elf_fixture=True,independent_audio_boundary_fixture=True),indent=2)+'\n')
