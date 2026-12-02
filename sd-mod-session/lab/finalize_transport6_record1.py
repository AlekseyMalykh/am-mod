"""Summarize measured private-VM evidence; distribute no native projects or PCM."""
from pathlib import Path
import argparse, difflib, hashlib, json, shutil, zipfile

R=Path(__file__).resolve().parents[1]
O=R/'build/record-routing-vm'
sha=lambda b:hashlib.sha256(b).hexdigest()

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--release',type=Path,required=True)
    parser.add_argument('--baseline',type=Path,required=True)
    args=parser.parse_args(); release=args.release
    package=json.loads((release/'package-verification.json').read_text())
    assert package['passed'] and package['revision']=='r32b-transport6-record1'
    compile=json.loads((R/'build/r32b-transport6-record1/compile-verification.json').read_text())
    assert compile['library_sha256']==package['library_sha256']
    for n,h in compile['sources_sha256'].items(): assert sha((R/n).read_bytes())==h,n
    read=lambda n:json.loads((O/(n+'.json')).read_text())
    expected,loaded,cleared=map(read,('final-native-saved','final-reloaded-project','final-cleared-project'))
    for key in ('amSynthV1','amSynthRecordV1','amArrangementV1'):
        assert loaded['data'][key]==expected['data'][key]
        assert not cleared['data'].get(key)
    def notes(j):
        # Native sequence maps are not ordered by index; Seq 128 may serialize first after Arrange playback.
        sequence=next(s['value'] for s in j['data']['sequences'] if s['key']==0)
        return [e for maps in sequence['trackClipMaps'] for c in maps for e in c['value']['eventList']['events'] if e['type']==3]
    assert notes(loaded)==notes(expected) and len(notes(loaded))==6 and not notes(cleared)
    midi=read('finish-midi-playback'); arrange=read('final-arrange-midi-playback'); audio=read('final-recorded-audio-after-reload')
    assert min(x['peak'] for x in (midi,arrange,audio))>100
    sample_wav,arrange_wav=read('final-sample-track-fx'),read('final-arrange-track-fx')
    assert all(x['peak']>10000 and x['frames']>x['rate'] for x in sample_wav+arrange_wav)
    changed=[]; patch=[]; preserved=0
    with zipfile.ZipFile(args.baseline) as z:
        for n in z.namelist():
            if not n.startswith('SOURCE/sd-mod-session/src/') or n.endswith('/'): continue
            local=R.parent/n[len('SOURCE/'):]
            assert local.is_file(),local
            old=z.read(n).replace(b'\r\n',b'\n'); new=local.read_bytes().replace(b'\r\n',b'\n')
            if old==new: preserved+=1; continue
            name=n[len('SOURCE/'):]; changed.append(name)
            patch.extend(difflib.unified_diff(old.decode().splitlines(True),new.decode().splitlines(True),fromfile='a/'+name,tofile='b/'+name))
    (release/'transport6-recording-changes.patch').write_text(''.join(patch),encoding='utf-8')
    evidence_names=['final-start.json','final-native-saved.json','final-reloaded-project.json','final-cleared-project.json',
                    'final-sample-track-fx.json','final-arrange-track-fx.json','finish-midi-playback.json',
                    'final-arrange-midi-playback.json','final-recorded-audio-after-reload.json']
    report=dict(passed=True,revision=package['revision'],tested_library_sha256=package['library_sha256'],
                base_transport6_zip_sha256=sha(args.baseline.read_bytes()),unchanged_transport6_source_files=preserved,
                changed_transport6_sources=changed,hardware_tested=False,physical_card_written=False,
                native_save_new_load=True,synth_default_midi=True,synth_audio_setting_reloaded=True,
                native_synth_binding_reloaded=True,midi_events_exact_after_load=True,
                notes=[dict(tick=e['time'],pitch=60+round((e['note']['modifierValue0']-.5)*240),
                            velocity=round(e['note']['velocity']*127),duration=e['note']['length']) for e in notes(loaded)],
                sequence_midi_playback=midi,arrange_midi_playback=arrange,
                recorded_arrange_audio_playback_with_midi_muted=audio,
                synth_mixer_a_track_fx_to_sample=sample_wav,synth_mixer_a_track_fx_to_arrange=arrange_wav,
                evidence_sha256={n:sha((O/n).read_bytes()) for n in evidence_names},
                limitation='Live MIDI is recorded into a normal sequence, then placed as a block in Arrange.')
    (release/'recording-verification.json').write_text(json.dumps(report,indent=2,ensure_ascii=False)+'\n',encoding='utf-8')
    for n in ('final-reloaded-audio-isolated.png','finish-arrange-record.png','finish-audio-routes.png'):
        shutil.copy2(O/n,release/n)
    print('PASS final library: MIDI/Synth and Mixer recording, native Save/New/Load, independent audio playback; Transport6 preserved')

if __name__=='__main__':main()
