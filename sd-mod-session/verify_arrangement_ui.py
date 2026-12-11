"""Production SongScreen Arrange overlay under ARM QEMU; no app/package build."""
from pathlib import Path
import argparse,ast,hashlib,json,os,subprocess
p=argparse.ArgumentParser();p.add_argument('--stock',required=True);a=p.parse_args()
R=Path(__file__).resolve().parent;O=R/'build/arrangement-ui';O.mkdir(parents=True,exist_ok=True)
stock=Path(a.stock);sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
assert sha(stock)=='b6584cba76e416e432ad202509099d34373dc2c3d6a8fb625f5678bf0193b508'
core=['src/pattern_tools.cc','src/block_instruments.cc','src/block_instruments_codec.cc','src/arrangement.cc','src/arrangement_codec.cc','src/arrangement_native_plan.cc','src/pattern_model.cc','src/pattern_library.cc','src/pattern_codec.cc','src/piano_roll.c','src/midi_event.c','src/phone_input.c']
core+=['src/arrangement_native_material.cc']
tracked=core+['src/song_ui.c','src/song_ui.h','src/arrangement_ui.inc','src/pattern_tools.h','src/arrangement.h','src/block_instruments.h','src/pattern_instruments.inc','src/arrangement_native_plan.h','src/pattern_model.h','src/pattern_library.h','src/piano_roll.h','src/step_native.h','src/midi_event.h','src/phone_events.h','src/music_settings.h','src/startup_project.h','src/mixer_stems.h','src/phone_native.c','build_mixer_r27r.py','build/phone_hooks.h','check_arrangement_ui.c','check_song_ui.c','check_fx_native.c','verify_arrangement_ui.py']
tracked+=['src/ui_list_geometry.h','src/arrange_preview.inc','src/synth_archive.h','src/synth_binding.h','check_arrange_pitch_preview.inc','check_arrange_track_focus.inc']
tracked+=['src/song_repeats.inc']
tracked+=['src/arrangement_native_material.h']
tracked+=['src/arrange_midi_take.h','src/arrange_midi_ui.inc']
tracked+=['src/pattern_library.h']
tracked+=['src/arrange_record_into.inc']
tracked+=['src/arrange_loop_clock.h','src/arrange_loop_record.inc']

tracked+=['src/synth_values.h','src/synth_tracks.h','check_arrange_selection.inc']

tracked+=['src/arrange_playback_live.h','src/arrange_transport.h','src/arrange_transport_native.inc']
tracked+=['src/arrange_audio_asset.h']
tracked+=['src/pattern_manager.inc', 'src/arrange_library_ui.inc', 'check_arrange_library.inc']
tracked+=['src/arrange_track_record.inc','check_block_titles.inc','check_block_instrument_ui.inc','check_arrange_zoom.inc']
digest=lambda:{s:sha(R/s) for s in tracked};tracked+=['src/synth_channel.h','src/arrange_tempo_ui.inc','src/arrange_tempo_map.h','check_tempo_ui.inc'];tracked+=['src/arrange_capture_clock.h', 'src/arrange_tempo_prepared.h', 'src/sample_record.h', 'src/sample_record_timeline.inc', 'src/record_count_in.h']
before=digest();proof=O/'verification.json';proof.unlink(missing_ok=True)
sysroot=os.environ.get('MPC_QEMU_SYSROOT','/home/user/mpc-rootfs-user-20260808');checks=[]
def run(args):subprocess.run(args,cwd=R,check=True)
for name,flags in [('normal',[]),('ubsan',['-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'])]:
    objects=[]
    for source in core+['check_arrangement_ui.c']:
        cpp=source.endswith('.cc');obj=O/(name+'-'+Path(source).name+'.o');objects.append(str(obj))
        run(['aarch64-linux-gnu-g++' if cpp else 'aarch64-linux-gnu-gcc','-std=c++11' if cpp else '-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-mbranch-protection=standard',*flags,'-c',source,'-o',str(obj)])
    target=O/name;run(['aarch64-linux-gnu-g++',*flags,*objects,'-pthread','-ldl','-lm','-o',str(target)])
    result=subprocess.run(['qemu-aarch64','-L',sysroot,str(target),str(stock),str(O/(name+'-draw.txt'))],cwd=R,capture_output=True,text=True,timeout=90)
    (O/(name+'.log')).write_text(result.stdout+result.stderr);print(result.stdout+result.stderr,flush=True);result.check_returncode();assert 'PASS Arrange UI:' in result.stdout and 'PASS Arrange direct workflow:' in result.stdout;checks.append(name)
# Baseline Song hooks retain the existing suite with the trial flag absent.
for name,flags in [('baseline',[]),('baseline-ubsan',['-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'])]:
    target=O/name;run(['aarch64-linux-gnu-gcc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror',*flags,'check_song_ui.c','src/phone_input.c','-pthread','-ldl','-lm','-o',str(target)])
    result=subprocess.run(['qemu-aarch64','-L',sysroot,str(target),str(stock)],cwd=R,capture_output=True,text=True,timeout=90)
    (O/(name+'.log')).write_text(result.stdout+result.stderr);result.check_returncode();assert 'PASS Song UI:' in result.stdout;checks.append(name)
tree=ast.parse((R/'build_mixer_r27r.py').read_text());common=next(ast.literal_eval(n.value) for n in tree.body if isinstance(n,ast.Assign) and any(isinstance(t,ast.Name) and t.id=='common' for t in n.targets))
for flags in [[],['-DMPC_PATTERN_TOOLS_TRIAL=1'],['-DMPC_PATTERN_TOOLS_TRIAL=1','-DMPC_MIDI_TOOLS=1']]:
    run(['aarch64-linux-gnu-gcc','-std=c11',*common,*flags,'-Ibuild','-fsyntax-only','src/song_ui.c'])
assert before==digest()
proof.write_text(json.dumps(dict(passed=True,checks=checks,sources_sha256=before,application_built=False,hardware_tested=False,arrangement_playback_connected='independent C facade; Synth/Pads render separate',pattern_drill_down_connected=True,direct_new_pattern=True,song_length_editor=True,selection_via_data=True,block_edit_preview=True,range_length=True,variation_one_clip=True,separated_part_focus=True,editor_handoff='Song fixture here; real editor with poisoned Events pointers in verify_pattern_tools.py',graphics='production layout; recorded native graphics fixtures, substituted font'),indent=2)+'\n')
