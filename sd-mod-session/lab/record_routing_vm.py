"""Guarded recording/save checks on the existing private lab VM, never a physical MPC."""
from pathlib import Path
import argparse, gzip, hashlib, io, json, sys, tarfile, time, urllib.request, zipfile, os

R = Path(__file__).resolve().parent.parent
O = R / 'build/record-routing-vm'
O.mkdir(exist_ok=True)
sys.path.insert(0, '/opt/mpc-sample-lab')
import lab

UNIT = 'mpc-clone-trial-v1-clone.service'
RUN = '/run/mpc-clone-trial-v1'
CANDIDATE = os.environ.get('AM_RECORD_CANDIDATE', 'r32b-routing1')
assert CANDIDATE in ('r32b-routing1', 'r32b-transport6-record1', 'r32b-transport6-record2', 'r32b-transport6-record3', 'r32b-transport6-record4', 'r32b-transport6-record5')
assert 'autorun-card.img' in str(lab.qmp('query-block')), 'Private VM image required'
sha = lambda b: hashlib.sha256(b).hexdigest()


def pid():
    n = int(lab.guest('systemctl show ' + UNIT + ' -p MainPID --value', timeout=20))
    assert n > 1
    return n


def snapshot(label):
    assert label.replace('-', '').isalnum()
    deadline = time.monotonic() + 45
    while True:
        data = lab.guest(f'cat /proc/{pid()}/root/data/TempProjects/Temp-Project.xpj', timeout=30)
        try:
            plain = gzip.decompress(data)
            project = json.loads(plain[plain.index(b'{'):])
            break
        except (ValueError, EOFError, OSError):
            if time.monotonic() >= deadline: raise
            time.sleep(.5)
    (O / (label + '.xpj')).write_bytes(data)
    (O / (label + '.json')).write_text(json.dumps(project, indent=2) + '\n')
    return project


def post(path, value):
    data = json.dumps(value).encode()
    return json.loads(urllib.request.urlopen(urllib.request.Request(
        'http://127.0.0.1:8765/' + path, data, {'Content-Type': 'application/json'}), timeout=10).read())


def control(name, action='press', value=100):
    return post('control', dict(name=name, action=action, value=value))


def tap(name):
    control(name); time.sleep(.15); control(name, 'release', 0); time.sleep(.4)


def chord(name):
    control('SHIFT')
    try:
        time.sleep(.8); tap(name); time.sleep(.8)
    finally:
        control('SHIFT', 'release', 0)
    time.sleep(.4)


def shot(label):
    target = '/opt/mpc-sample-lab/out/run/routing-' + label + '.ppm'
    lab.qmp('screendump', filename=target)
    (O / (label + '.ppm')).write_bytes(Path(target).read_bytes())


def notes(project):
    return [event for seq in project['data']['sequences'] for maps in seq['value']['trackClipMaps']
            for clip in maps for event in clip['value']['eventList']['events'] if event['type'] == 3]


def assert_candidate():
    release = Path('/mnt/c/Users/Алексей/Desktop/akai mpc sample/releases') / CANDIDATE
    proof = json.loads((release / 'package-verification.json').read_text())
    actual = lab.guest('sha256sum ' + RUN + '/phone-input.so', timeout=20).split()[0].decode()
    assert actual == proof['library_sha256'], (actual, proof['library_sha256'])
    assert pid() > 1
    # An active process and an old autosave do not mean the startup load has finished.
    deadline = time.monotonic() + 60
    while not lab.guest("grep -a 'STARTUP_PROJECT NATIVE_LOAD_FINISHED' " + RUN + "/app/clone.txt | tail -n 1", timeout=20).strip():
        if time.monotonic() > deadline: raise AssertionError('Native startup project is not ready')
        time.sleep(2)
    return actual


def stage():
    build = R / 'build' / CANDIDATE
    proof = json.loads((build / 'compile-verification.json').read_text())
    assert proof['passed']
    for path, digest in proof['sources_sha256'].items():
        assert sha((R / path).read_bytes()) == digest, path
    binary = (build / 'phone-input.so').read_bytes()
    assert sha(binary) == proof['library_sha256']
    snapshot('before-candidate-restart')
    old_launcher = lab.guest('cat ' + RUN + '/launcher.sh', timeout=20)
    old_binary = lab.guest('cat ' + RUN + '/phone-input.so', timeout=45)
    for name, data in [('original-launcher.sh', old_launcher), ('original-phone-input.so', old_binary)]:
        if not (O / name).exists():
            (O / name).write_bytes(data)
    old_line = b'SAVE_IO_SHA=' + sha(old_binary).encode()
    assert old_launcher.count(old_line) == 1
    launcher = old_launcher.replace(old_line, b'SAVE_IO_SHA=' + sha(binary).encode())
    lab.guest('systemctl stop ' + UNIT, timeout=20)
    lab.guest('cat > ' + RUN + '/phone-input.routing.tmp && chmod 500 ' + RUN + '/phone-input.routing.tmp && mv ' + RUN + '/phone-input.routing.tmp ' + RUN + '/phone-input.so', data=binary, timeout=45)
    lab.guest('cat > ' + RUN + '/launcher.routing.tmp && chmod 700 ' + RUN + '/launcher.routing.tmp && mv ' + RUN + '/launcher.routing.tmp ' + RUN + '/launcher.sh', data=launcher, timeout=20)
    actual = lab.guest('sha256sum ' + RUN + '/phone-input.so', timeout=20).split()[0].decode()
    assert actual == sha(binary)
    lab.guest('systemctl start ' + UNIT, timeout=20)
    (O / 'staged.json').write_text(json.dumps(dict(library_sha256=actual, private_vm=True, hardware_tested=False), indent=2) + '\n')
    print('Staged recording candidate in private VM:', actual, flush=True)


def boot_package():
    # A full loader start is required: the supervisor tears down RAM mounts on Stop.
    release = Path('/mnt/c/Users/Алексей/Desktop/akai mpc sample/releases') / CANDIDATE
    proof = json.loads((release / 'package-verification.json').read_text())
    assert proof['passed'] and proof['module'] in ('AM-Mod-Routing-Test1', 'AM-Mod-Transport-Test6-Record1', 'AM-Mod-Transport-Test6-Record2', 'AM-Mod-Transport-Test6-Record3', 'AM-Mod-Transport-Test6-Record4', 'AM-Mod-Transport-Test6-Record5')
    files = {}
    with zipfile.ZipFile(release / ('am-mod-' + CANDIDATE + '.zip')) as archive:
        for name in archive.namelist():
            if name.startswith('autorun/') and not name.endswith('/'):
                relative = name[len('autorun/'):]
                assert '/' not in relative and '\\' not in relative and relative not in ('.', '..')
                files[relative] = archive.read(name)
    assert {name: sha(data) for name, data in files.items()} == proof['payload_sha256']
    buffer = io.BytesIO()
    with tarfile.open(fileobj=buffer, mode='w') as archive:
        for name, data in files.items():
            member = tarfile.TarInfo('autorun/' + name)
            member.size = len(data); member.mode = 0o755
            archive.addfile(member, io.BytesIO(data))
    running = int(lab.guest('systemctl show ' + UNIT + ' -p MainPID --value', timeout=20))
    if running > 1:
        lab.guest('systemctl start mpc-clone-trial-v1-recover.service', timeout=45)
    old_sha = lab.guest('sha256sum /media/MPCSAMPLE/autorun/phone-input.so', timeout=20).split()[0].decode()
    assert len(old_sha) == 64 and all(c in '0123456789abcdef' for c in old_sha)
    backup = '/media/MPCSAMPLE/autorun-before-record-' + old_sha[:12] + '-' + str(time.time_ns())
    lab.guest('test -d /media/MPCSAMPLE/autorun && test ! -e ' + backup + ' && mv /media/MPCSAMPLE/autorun ' + backup, timeout=20)
    lab.guest('tar xf - -C /media/MPCSAMPLE && sync', data=buffer.getvalue(), timeout=120)
    actual = lab.guest('sha256sum /media/MPCSAMPLE/autorun/phone-input.so', timeout=20).split()[0].decode()
    assert actual == proof['library_sha256']
    (O / 'private-card-stage.json').write_text(json.dumps(dict(library_sha256=actual, payload_files=len(files), private_vm=True), indent=2)+'\n')
    lab.guest('systemctl poweroff --no-block', timeout=10)
    deadline=time.monotonic()+90
    while lab.qmp('query-status')['return']['status']!='shutdown':
        if time.monotonic()>deadline:raise AssertionError('Private VM did not shut down cleanly')
        time.sleep(2)
    lab.card_swap(lab.AUTORUN_IMG)
    lab.qmp('system_reset');lab.qmp('cont')
    print('Booting complete candidate package on private virtual card:', actual, flush=True)


if __name__ == '__main__':
    p = argparse.ArgumentParser()
    p.add_argument('action', choices=['status', 'stage', 'boot', 'shot', 'snapshot'])
    p.add_argument('label', nargs='?', default='screen')
    a = p.parse_args()
    if a.action == 'stage': stage()
    elif a.action == 'boot': boot_package()
    elif a.action == 'shot': shot(a.label)
    elif a.action == 'snapshot': print(snapshot(a.label)['data'].keys())
    else: print(lab.guest('systemctl show ' + UNIT + ' -p MainPID -p ActiveState; du -sk /media/MPCSAMPLE/MPC-Sample/Projects /media/MPCSAMPLE/MPC-Sample/Samples/.am-mod-workspace/temp-projects-v1', timeout=20).decode())
