"""Record 2/3: physical pad protocol -> live Synth -> MIDI Pattern; private VM only."""
from pathlib import Path
import gzip,json,struct,sys,time,urllib.request
import record_routing_vm as v
import finish_transport6_vm as audio
assert v.CANDIDATE in ('r32b-transport6-record2','r32b-transport6-record3','r32b-transport6-record4','r32b-transport6-record5')
O=v.R/('build/arrange-midi-record5-vm' if v.CANDIDATE=='r32b-transport6-record5' else 'build/arrange-midi-record4-final-vm' if v.CANDIDATE=='r32b-transport6-record4' else 'build/arrange-midi-vm');O.mkdir(exist_ok=True,parents=True);v.O=O

def shot(name):
    (O/(name+'.png')).write_bytes(urllib.request.urlopen('http://127.0.0.1:8765/screen.png',timeout=15).read())

def pad_notes():
    v.control('PAD 1','press',62);time.sleep(.8)
    v.control('PAD 3','press',94);time.sleep(.8)
    if v.CANDIDATE in ('r32b-transport6-record4','r32b-transport6-record5'):shot('two-notes-held')
    v.control('PAD 1','release',0);time.sleep(.4);v.control('PAD 3','release',0)

class Reader:
    def __init__(self,text):
        self.tag=text[:4];self.data=bytes.fromhex(text[5:].strip());self.at=0
        checksum=2166136261
        for b in self.data[:-4]:checksum=((checksum^b)*16777619)&0xffffffff
        assert checksum==int.from_bytes(self.data[-4:],'little')
    def n(self,count):
        value=int.from_bytes(self.data[self.at:self.at+count],'little');self.at+=count;return value
    def raw(self,count):
        value=self.data[self.at:self.at+count];self.at+=count;return value
    def text(self):return self.raw(self.n(1)).decode()

def patterns(project):
    r=Reader(project['data']['amPatternsV1']);assert r.tag in ('AMP1','AMS1')
    r.n(8);r.n(8);entries=[]
    for _ in range(r.n(1)):
        entry=dict(id=r.n(8),parent=r.n(8),revision=r.n(8),length=r.n(8),part=r.n(1),name=r.text())
        if r.tag=='AMS1':entry['link']=r.n(1)-1;r.raw(16)
        entry['routes']=[dict(program=r.text(),pad=r.n(1),note=r.n(1),bus=r.n(1)-2) for _ in range(r.n(2))]
        notes=[]
        for _ in range(r.n(4)):
            r.raw(24);route=r.n(2);tick=r.n(8);kind=r.n(4);data=r.raw(37)
            notes.append(dict(route=route,tick=tick,kind=kind,velocity=round(struct.unpack('<f',data[:4])[0]*127),
                              duration=int.from_bytes(data[24:32],'little'),source_note=data[32],choices=data[4:22].hex()))
        entry['notes']=notes;entries.append(entry)
    assert r.at==len(r.data)-4
    return entries

def normal_notes(project):
    return [e for s in project['data']['sequences'] if s['key']==0 for maps in s['value']['trackClipMaps'] for c in maps for e in c['value']['eventList']['events'] if e['type']==3]

def native_saved(label):
    data=v.lab.guest('cat /proc/'+str(v.pid())+'/root/data/UserContent/Projects/User/project.xpj',timeout=30)
    raw=gzip.decompress(data);project=json.loads(raw[raw.index(b'{'):]);(O/(label+'.xpj')).write_bytes(data)
    (O/(label+'.json')).write_text(json.dumps(project,indent=2)+'\n');return project

def main():
    v.assert_candidate();action=sys.argv[1]
    if action=='new':
        backup=O/('before-'+v.CANDIDATE+'-user-projects.tar')
        if not backup.exists():backup.write_bytes(v.lab.guest('tar cf - -C /proc/'+str(v.pid())+'/root/data/UserContent/Projects/User .',timeout=90))
        v.tap('STOP');v.tap('SAMPLE');v.chord('PAD 16');v.control('DATA','turn',2);v.tap('DATA');shot('new-confirm');v.tap('SCREEN 3');time.sleep(8)
        j=v.snapshot('empty-project');assert not v.notes(j) and not j['data'].get('amPatternsV1')
    elif action=='routes':
        v.tap('SAMPLE');v.chord('PAD 12');v.chord('SCREEN 1');v.tap('SAMPLE RECORD');v.chord('SCREEN 2')
        shot('routes-before')
    elif action=='mode-ui':
        audio.open_synth();v.tap('16 LEVELS');shot('synth-default-midi')
        v.control('SHIFT');time.sleep(.5);shot('shift-action-use-audio');v.tap('SCREEN 2');shot('synth-now-audio-use-midi')
        v.tap('SCREEN 2');v.control('SHIFT','release',0);shot('synth-current-midi');v.tap('SAMPLE')
    elif action=='enable-midi':
        v.chord('DATA');v.control('DATA','turn',1);v.chord('DATA');v.control('DATA','turn',127)

        if v.CANDIDATE in ('r32b-transport6-record4','r32b-transport6-record5'):v.control('K2','set',64)
        shot('routes-midi-only');v.tap('SCREEN 1');v.tap('16 LEVELS');shot('midi-keyboard')
    elif action=='monitor':
        result=audio.capture_pcm('live-monitor-no-recording',8,action=pad_notes);assert result['peak']>100
    elif action=='arm':
        (O/'wav-before.json').write_text(json.dumps(sorted(audio.wav_files())))
        v.tap('SEQ RECORD');time.sleep(2);v.tap('PLAY');time.sleep(6);shot('armed-before-notes')
    elif action=='record':
        result=audio.capture_pcm('live-monitor-during-midi-take',8,action=pad_notes);assert result['peak']>100
        shot('notes-held-take');v.tap('STOP');time.sleep(2);v.tap('STOP');time.sleep(4)
        before=set(json.loads((O/'wav-before.json').read_text()));assert not audio.wav_files()-before,'MIDI take created a WAV'
        v.tap('SCREEN 1');shot('midi-block')
    elif action=='save':
        v.tap('SAMPLE');v.chord('PAD 16');v.control('DATA','turn',127);v.tap('DATA');shot('save-name');v.tap('SCREEN 3');time.sleep(10)
        j=native_saved('midi-saved');entries=patterns(j);assert entries and entries[0]['name']=='Synth MIDI'
        notes=entries[0]['notes'];
        if v.CANDIDATE in ('r32b-transport6-record4','r32b-transport6-record5'):assert all(n['tick']%240==0 for n in notes)
        assert len(notes)==2 and {n['velocity'] for n in notes}=={62,94}
        assert all(n['kind']&255==3 and n['duration']>0 for n in notes) and notes[1]['tick']>notes[0]['tick']
        assert len({n['choices'] for n in notes})==2 and j['data']['amArrangementV1'].startswith('AAR1 ')
        assert not normal_notes(j) and j['data'].get('amSynthRecordV1') in (None,'MIDI') and j['data'].get('amSynthV1')
        (O/'decoded-notes.json').write_text(json.dumps(entries,indent=2)+'\n');print('PASS native saved MIDI Pattern:',notes,flush=True)
    elif action=='clear':
        v.chord('PAD 16');v.control('DATA','turn',1);v.tap('DATA');v.tap('SCREEN 3');time.sleep(8)
        j=v.snapshot('cleared-project');assert not v.notes(j) and not j['data'].get('amPatternsV1') and not j['data'].get('amSynthV1')
    elif action=='load':
        v.chord('PAD 16');v.control('DATA','turn',127);v.control('DATA','turn',127);v.tap('DATA');v.tap('DATA');shot('load-browser')
    elif action=='load-confirm':
        v.tap('DATA');v.tap('SCREEN 3');time.sleep(10);shot('after-load')
    elif action=='play-reloaded':
        v.tap('SAMPLE');v.chord('PAD 12');v.chord('SCREEN 1');shot('reloaded-midi-block')
        silence=audio.capture_pcm('midi-pattern-stopped-after-load',3);assert silence['peak']<10
        result=audio.capture_pcm('midi-pattern-playback-after-load',18,True);v.tap('STOP');assert result['peak']>100
        j=v.snapshot('reloaded-project');saved=json.loads((O/'midi-saved.json').read_text())
        for key in ('amPatternsV1','amArrangementV1','amSynthV1'):assert j['data'][key]==saved['data'][key],key
        assert not normal_notes(j);assert patterns(j)==patterns(saved)
        proof=dict(passed=True,revision=v.CANDIDATE,library_sha256=v.assert_candidate(),native_pad_input=True,
                   live_synth_monitor=True,stopped_silence=True,playback_after_load=True,normal_sequence_unchanged=True,native_save_new_load=True,
                   no_wav_created=True,midi_clip=True,record_quantize_1_16=v.CANDIDATE in ('r32b-transport6-record4','r32b-transport6-record5'),notes=patterns(j)[0]['notes'],hardware_tested=False,physical_card_written=False)
        (O/'verification.json').write_text(json.dumps(proof,indent=2)+'\n');print('PASS full VM: live Synth -> Arrange MIDI notes -> Save/New/Load -> Synth playback, zero WAV',flush=True)
    else:raise ValueError(action)
    shot('last-'+action)

if __name__=='__main__':main()
