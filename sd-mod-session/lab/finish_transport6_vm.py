"""Resume Transport6 recording checks on the private VM only."""
import sys, time, json, urllib.request, socket, os, base64, struct, array, threading, shlex, io, wave
from pathlib import Path
import record_routing_vm as v

def capture_pcm(label, seconds=12, playback=False, action=None):
    sock = socket.create_connection(('127.0.0.1', 5557), timeout=10)
    key = base64.b64encode(os.urandom(16)).decode()
    sock.sendall(('GET / HTTP/1.1\r\nHost: 127.0.0.1:5557\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Key: '+key+'\r\nSec-WebSocket-Version: 13\r\n\r\n').encode())
    stream = sock.makefile('rb')
    status = stream.readline(); assert b'101' in status, status
    while stream.readline() != b'\r\n': pass
    runner = None
    failures=[]
    if playback or action:
        def run_action():
            try: (action if action else lambda: v.tap('PLAY'))()
            except BaseException as exc: failures.append(exc)
        runner = threading.Thread(target=run_action)
        runner.start()
    end = time.monotonic() + seconds; payload = bytearray()
    def exact(n):
        chunks = bytearray()
        while len(chunks) < n:
            data = stream.read(n-len(chunks))
            if not data: raise EOFError('PCM stream ended')
            chunks.extend(data)
        return chunks
    while time.monotonic() < end:
        first, second = exact(2); length = second & 127
        if length == 126: length = struct.unpack('!H', exact(2))[0]
        if length == 127: length = struct.unpack('!Q', exact(8))[0]
        assert not second & 128
        data = exact(length)
        if first & 15 in (0, 2): payload.extend(data)
    stream.close(); sock.close()
    if runner:
        runner.join(10)
        assert not runner.is_alive(), 'PCM control action did not finish'
    if failures: raise failures[0]
    samples = array.array('h'); samples.frombytes(payload[:len(payload)//4*4])
    peak = max(map(abs, samples), default=0)
    result = dict(bytes=len(payload), peak=peak, nonzero=sum(x!=0 for x in samples))
    (v.O/(label+'.pcm')).write_bytes(payload)
    (v.O/(label+'.json')).write_text(json.dumps(result, indent=2)+'\n')
    print(label, result, flush=True)
    return result

def wav_files():
    return set(v.lab.guest("find /media/MPCSAMPLE/MPC-Sample/Samples -type f -iname '*.wav'", timeout=25).decode().splitlines())

def verify_wavs(label, before):
    added = wav_files() - before
    assert added, 'No recorded WAV was saved'
    report = []
    for index, name in enumerate(sorted(added)):
        data = v.lab.guest('cat '+shlex.quote(name), timeout=30)
        (v.O/(label+'-'+str(index)+'.wav')).write_bytes(data)
        with wave.open(io.BytesIO(data)) as wav:
            assert wav.getsampwidth() == 3 and wav.getnchannels() == 2
            frames, rate = wav.getnframes(), wav.getframerate()
            raw = wav.readframes(frames)
        peak = max(abs(int.from_bytes(raw[i:i+3], 'little', signed=True)) for i in range(0,len(raw),3))
        report.append(dict(path=name,frames=frames,rate=rate,peak=peak,sha256=v.sha(data)))
    assert any(item['peak'] > 10000 and item['frames'] > item['rate'] for item in report), report
    (v.O/(label+'.json')).write_text(json.dumps(report,indent=2)+'\n')
    print(label, report, flush=True)
    return report

def open_synth():
    v.tap('STOP'); v.tap('SAMPLE')
    v.control('PAD FX'); time.sleep(.8); v.control('KNOB FX'); time.sleep(.8)
    v.control('KNOB FX', 'release', 0); v.control('PAD FX', 'release', 0)
    time.sleep(1); v.tap('PAD 9'); time.sleep(1)

if __name__ == '__main__':
    action = sys.argv[1]
    assert v.assert_candidate()
    if action == 'synth':
        open_synth(); v.tap('16 LEVELS'); time.sleep(1)
    elif action == 'record':
        v.tap('SEQ RECORD'); time.sleep(2); v.tap('PLAY'); time.sleep(6)
        v.control('PAD 1', 'press', 62); time.sleep(.8)
        v.control('PAD 3', 'press', 94); time.sleep(.8)
        v.control('PAD 1', 'release', 0); time.sleep(.4)
        v.control('PAD 3', 'release', 0); time.sleep(.8)
        v.tap('STOP'); time.sleep(8)
        j = v.snapshot('finish-midi-recorded')
        notes = v.notes(j)
        assert len(notes) >= 2 and all(n['note']['length'] > 0 for n in notes)
        assert {62, 94} <= {round(n['note']['velocity']*127) for n in notes}
        assert any(n['time'] > 0 for n in notes)
        print('Recorded MIDI:', [(n['time'], round(n['note']['velocity']*127), n['note']['length']) for n in notes], flush=True)
        assert j['data'].get('amSynthV1')
    elif action == 'play':
        v.tap('PLAY'); time.sleep(8)
    elif action == 'stop':
        v.tap('STOP'); time.sleep(3)
    elif action == 'pcm-play':
        result = capture_pcm('finish-midi-playback', 18, True)
        v.tap('STOP'); assert result['peak'] > 100
    elif action == 'pcm-stop':
        v.tap('STOP'); time.sleep(2)
        result = capture_pcm('finish-midi-stopped', 3)
        assert result['peak'] < 10
    elif action == 'clear-confirm':
        native = v.lab.guest('cat /proc/'+str(v.pid())+'/root/data/UserContent/Projects/User/project.xpj', timeout=20)
        (v.O/'finish-native-saved.xpj').write_bytes(native)
        import gzip
        plain = gzip.decompress(native)
        saved = json.loads(plain[plain.index(b'{'):])
        (v.O/'finish-native-saved.json').write_text(json.dumps(saved, indent=2)+'\n')
        expected = json.loads((v.O/'finish-midi-recorded.json').read_text())
        assert v.notes(saved) == v.notes(expected)
        assert saved['data']['amSynthV1'] == expected['data']['amSynthV1']
        v.tap('SCREEN 3'); time.sleep(8)
        cleared = v.snapshot('finish-midi-cleared')
        assert not v.notes(cleared)
        assert not cleared['data'].get('amSynthV1')
        print('Native Save exact notes/binding; New Project cleared notes/binding', flush=True)
    elif action == 'reload-confirm':
        v.tap('SCREEN 3'); time.sleep(8)
        expected = json.loads((v.O/'finish-native-saved.json').read_text())
        end = time.monotonic() + 60
        while True:
            loaded = v.snapshot('finish-midi-reloaded')
            if v.notes(loaded) == v.notes(expected): break
            if time.monotonic() > end: raise AssertionError('Native Load did not restore MIDI')
            time.sleep(2)
        assert loaded['data']['amSynthV1'] == expected['data']['amSynthV1']
        result = capture_pcm('finish-midi-after-reload', 18, True)
        v.tap('STOP'); assert result['peak'] > 100
        print('Native Save -> New -> Load: exact MIDI notes and binding; audible Synth playback', flush=True)
    elif action == 'sample-record':
        v.tap('SAMPLE'); v.tap('SAMPLE RECORD'); time.sleep(2)
    elif action == 'audio-setup':
        open_synth(); v.tap('16 LEVELS'); v.chord('SCREEN 2')
        v.tap('SAMPLE RECORD'); time.sleep(2)
    elif action == 'arrange-open':
        v.tap('STOP'); v.tap('SAMPLE'); v.chord('PAD 12'); time.sleep(2)
    elif action == 'audio-routes':
        # Entered on the observed Synth row in Recording routes.
        v.control('K1', 'set', 20); v.control('K2', 'set', 127); v.control('K3', 'set', 0)
        v.control('DATA','turn',1); v.chord('DATA')  # disable the Mic row
        v.control('DATA','turn',127)
    elif action == 'audio-sample':
        before = wav_files()
        v.tap('SCREEN 1'); v.control('K3','set',127); v.tap('SCREEN 3')
        v.tap('PLAY'); time.sleep(12); v.tap('STOP'); time.sleep(7); v.tap('STOP')
        verify_wavs('final-sample-track-fx',before)
    elif action == 'arrange-play':
        result = capture_pcm('final-arrange-midi-playback', 18, True)
        v.tap('STOP'); assert result['peak'] > 100
    elif action == 'arrange-record-setup':
        v.tap('SAMPLE RECORD'); v.chord('SCREEN 2')
    elif action == 'arrange-record':
        before = wav_files()
        v.tap('SCREEN 1'); v.tap('SEQ RECORD'); v.tap('PLAY'); time.sleep(12)
        (v.O/'final-arrange-recording.png').write_bytes(urllib.request.urlopen('http://127.0.0.1:8765/screen.png',timeout=15).read())
        v.tap('STOP'); time.sleep(7); v.tap('STOP')
        verify_wavs('final-arrange-track-fx',before)
    elif action == 'final-saved':
        import gzip
        expected = json.loads((v.O/'final-recorded-project.json').read_text())
        keys = ('amSynthV1','amSynthRecordV1','amArrangementV1')
        deadline = time.monotonic() + 60
        while True:
            data = v.lab.guest('cat /proc/'+str(v.pid())+'/root/data/UserContent/Projects/User/project.xpj',timeout=20)
            try:
                raw = gzip.decompress(data); saved = json.loads(raw[raw.index(b'{'):])
                if all(saved['data'].get(k)==expected['data'].get(k) for k in keys): break
            except (ValueError,EOFError,OSError): pass
            if time.monotonic()>deadline: raise AssertionError('Native save did not preserve recording state')
            time.sleep(2)
        (v.O/'final-native-saved.xpj').write_bytes(data)
        (v.O/'final-native-saved.json').write_text(json.dumps(saved,indent=2)+'\n')
        assert saved['data']['amSynthRecordV1']=='Audio'
        print('Native Save preserved Synth binding/Audio and complete Arrange',flush=True)
    elif action == 'final-clear':
        v.tap('SCREEN 3'); time.sleep(8)
        cleared = v.snapshot('final-cleared-project')
        assert not v.notes(cleared)
        assert not cleared['data'].get('amArrangementV1')
        assert not cleared['data'].get('amSynthV1')
        assert cleared['data'].get('amSynthRecordV1') in (None,'MIDI')
        print('Native New Project clears all recording state; Synth defaults to MIDI',flush=True)
    elif action == 'final-reload':
        v.tap('DATA'); v.tap('SCREEN 3'); time.sleep(10)
        expected = json.loads((v.O/'final-native-saved.json').read_text())
        keys = ('amSynthV1','amSynthRecordV1','amArrangementV1')
        deadline = time.monotonic() + 60
        while True:
            loaded = v.snapshot('final-reloaded-project')
            if all(loaded['data'].get(k)==expected['data'].get(k) for k in keys): break
            if time.monotonic()>deadline: raise AssertionError('Native Load lost recording state')
            time.sleep(2)
        def first_notes(j):
            sequence=next(s['value'] for s in j['data']['sequences'] if s['key']==0)
            return [e for maps in sequence['trackClipMaps'] for c in maps for e in c['value']['eventList']['events'] if e['type']==3]
        assert first_notes(loaded)==first_notes(expected)
        print('Final package native Save -> New -> Load: MIDI, Synth Audio/binding and Arrange restored exactly',flush=True)
    elif action == 'final-audio-playback':
        v.tap('SAMPLE'); v.chord('PAD 12'); v.chord('SCREEN 1')
        # Fresh Arrange starts at Track 1 / bar 1: mute its MIDI block to isolate the recorded audio on Track 2.
        v.tap('MUTE')
        (v.O/'final-reloaded-audio-isolated.png').write_bytes(urllib.request.urlopen('http://127.0.0.1:8765/screen.png',timeout=15).read())
        result = capture_pcm('final-recorded-audio-after-reload', 18, True)
        v.tap('STOP'); assert result['peak'] > 100
        v.tap('MUTE')
        print('Recorded Arrange WAV plays after native project reload, MIDI block muted',flush=True)
    elif action == 'menu':
        v.tap('STOP'); v.tap('SAMPLE'); v.chord('PAD 16'); time.sleep(2)
    elif action == 'tap':
        v.tap(sys.argv[2]); time.sleep(2)
    elif action == 'chord':
        v.chord(sys.argv[2]); time.sleep(2)
    else:
        raise ValueError(action)
    v.shot('finish-' + action)
    (v.O / ('finish-' + action + '.png')).write_bytes(urllib.request.urlopen('http://127.0.0.1:8765/screen.png', timeout=15).read())
