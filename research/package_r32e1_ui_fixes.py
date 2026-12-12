"""Package a separate UI1 candidate from the pinned CURSOR1 envelope. No SD writes."""
import argparse
import hashlib
import json
import subprocess
import zipfile
from pathlib import Path

sha = lambda b: hashlib.sha256(b).hexdigest()
BASE_SHA = '8afef1b5877db45fad52e4f4bc687ce25221481e950e6b1fd5e66ac49211d08b'
OLD = 'autorun/mods/AM-Mod-r32e1-Legacy14-Cursor1/'
MODULE = 'AM-Mod-r32e1-Legacy14-UI1'
SALT = b'f7bed1c9-7e90-4731-9194-c996666b4331'


def main():
    p = argparse.ArgumentParser(description=__doc__)
    for arg in ('base', 'build', 'checks', 'output'):
        p.add_argument('--' + arg, type=Path, required=True)
    p.add_argument('--variant', choices=['ui1', 'ui2'], default='ui1')
    a = p.parse_args()
    module = 'AM-Mod-r32e1-Legacy14-' + a.variant.upper()
    label = ('FW 1.4 | ' + a.variant.upper() + ' fixes').encode()
    assert sha(a.base.read_bytes()) == BASE_SHA
    proof = json.loads((a.build / 'verification.json').read_text())
    checks = json.loads(a.checks.read_text())
    assert proof['passed'] and proof['full_preload_constructor'] and checks['passed']
    assert proof['version'] == 'r32e1-' + a.variant
    library = (a.build / 'phone-input.so').read_bytes()
    assert sha(library) == proof['library_sha256'] == checks['library_sha256']
    with zipfile.ZipFile(a.base) as z:
        assert z.testzip() is None
        old = {n[len(OLD):]: z.read(n) for n in z.namelist() if n.startswith(OLD) and not n.endswith('/')}
    assert old and old['phone-input.so']
    files = dict(old)
    files['phone-input.so'] = library
    def rep(n, before, after):
        assert before in files[n], n
        files[n] = files[n].replace(before, after)
    for parent in ('legacy14-preflight.sh', 'mod-launcher.sh'):
        rep(parent, sha(old['phone-input.so']).encode(), sha(library).encode())
    for child, parent in [('legacy14-preflight.sh', 'mod-launcher.sh'),
                          ('legacy14-preflight.sh', 'legacy-entry.sh'),
                          ('mod-launcher.sh', 'legacy-entry.sh'),
                          ('legacy-entry.sh', 'autorun.sh')]:
        rep(parent, sha(old[child]).encode(), sha(files[child]).encode())
    meta = json.loads(files['autorun.json'])
    meta['value0']['scripts'][0]['message'] = label.decode()
    files['autorun.json'] = (json.dumps(meta, indent=2) + '\n').encode()
    files['sampleboot.txt'] = label + b'\n'
    files['autorun.check'] = sha(files['autorun.json'] + files['autorun.sh'] + SALT).encode()
    changed = sorted(n for n in files if old[n] != files[n])
    assert changed == sorted(['phone-input.so', 'legacy14-preflight.sh', 'mod-launcher.sh',
                              'legacy-entry.sh', 'autorun.sh', 'autorun.json',
                              'autorun.check', 'sampleboot.txt'])
    for n, data in files.items():
        if n.endswith('.sh'):
            subprocess.run(['sh', '-n'], input=data, check=True)
    a.output.mkdir(parents=True, exist_ok=False)
    target = a.output / ('am-mod-legacy14-' + a.variant + '-private.zip')
    with zipfile.ZipFile(target, 'x', zipfile.ZIP_DEFLATED) as z:
        for n, data in sorted(files.items()):
            z.writestr('autorun/mods/' + module + '/' + n, data)
    with zipfile.ZipFile(target) as z:
        assert z.testzip() is None
        assert all(sha(z.read('autorun/mods/' + module + '/' + n)) == sha(data) for n, data in files.items())
    report = dict(passed=True, module=module, zip_sha256=sha(target.read_bytes()),
                  library_sha256=sha(library), base_sha256=BASE_SHA,
                  changed_payload=changed, payload_sha256={n: sha(b) for n, b in files.items()},
                  usb_adapter_unchanged=True, clone_patches_unchanged=True,
                  hardware_tested=False, installed=False)
    (a.output / 'verification.json').write_text(json.dumps(report, indent=2) + '\n')
    print(target, report['zip_sha256'])


if __name__ == '__main__':
    main()
