from pathlib import Path
import subprocess,concurrent.futures,json
R=Path(__file__).resolve().parents[1];S=R/'sd-mod-session';O=R/'out/rc3-device-review/shared-units';O.mkdir(exist_ok=True)
v=json.loads((R.parent/'r34-rc2-memory-splash/out/r34-rc2/build.json').read_text());names={'pattern_tools.cc','block_instruments.cc','block_instruments_codec.cc','mixer_control.c','synth_tracks.c','step_native.c','phone_native.c','source_mixer.c','synth_mixer.c','mixer_live.c','workflow_ui.c','chords.c','chords_ui.c','poly_record.c','music_ui.c','arrange_playback_live.cc','arrange_playback_session.cc','arrange_executor.cc','arrange_timeline_transport.c','arrange_synth_backend.cc','rear_native.cc','resample_queue.cc'}
commands=[]
for c in v['commands']:
 c=list(c);name=Path(c[c.index('-c')+1]).name
 if name in names:c[-1]=str(O/(name+'.o'));commands.append(c)
def build(c):
 p=subprocess.run(c,cwd=S,text=True,capture_output=True);return Path(c[c.index('-c')+1]).name,p.returncode,p.stderr
with concurrent.futures.ThreadPoolExecutor(max_workers=3) as pool:
 results=list(pool.map(build,commands))
for name,code,error in results:print(name,code,error,flush=True)
assert all(not code for name,code,error in results)
