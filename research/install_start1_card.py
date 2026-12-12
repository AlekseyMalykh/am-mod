"""Install the verified Start1 as a new SampleBoot entry on the inspected D: card.

No device execution. Existing payloads and preferences are verified unchanged;
only SampleBoot's last selection is updated, after the new payload readback.
"""
import hashlib
import json
import os
import shutil
import zipfile
from datetime import datetime, timedelta, timezone
from pathlib import Path, PurePosixPath

ROOT = Path(__file__).resolve().parents[1]
CARD = Path('D:/')
MODULE = 'AM-Mod-r32e1-Legacy14-Start1'
OLD = 'AM-Mod-r32e1-Legacy14-UI2'
OUT = ROOT / 'out/physical-start1-card-install'
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()


def files_below(root):
    result = {}
    for p in root.rglob('*'):
        assert not p.is_symlink(), p
        if p.is_file():
            result[p.relative_to(CARD).as_posix()] = sha(p)
    return result


def main():
    assert os.name == 'nt' and CARD.resolve() == Path('D:/').resolve()
    assert (CARD / 'MPC-Sample/Projects').is_dir()
    assert (CARD / 'autorun/sampleboot/sampleboot.sh').is_file()
    conf = CARD / 'autorun/sampleboot/sampleboot.conf'
    assert any(s.startswith('TIMEOUT=0 ') for s in conf.read_text().splitlines())
    last = CARD / 'autorun/sampleboot/last'
    assert last.read_text().strip() == OLD
    old_module = CARD / 'autorun/mods' / OLD
    assert sha(old_module / 'phone-input.so') == '0eab4fbd38f9bffca0c4b81f020f56cc0a04c782fba2b3070d370f6b6510f29d'
    proof = json.loads((ROOT / 'out/startup1-candidate/package-verification.json').read_text())
    checks = json.loads((ROOT / 'out/r32e1-start1/verification.json').read_text())
    archive = ROOT / 'out/startup1-candidate/am-mod-legacy14-start1-private.zip'
    assert proof['passed'] and checks['passed'] and proof['module'] == MODULE
    assert sha(archive) == proof['zip_sha256'] == 'e5eaa78aefc1a01d284a2306f8291af0aae0d39ecbbe90ae3d530dceb0056722'
    assert proof['library_sha256'] == checks['library_sha256']
    dest = CARD / 'autorun/mods' / MODULE
    staging = dest.with_name('_' + MODULE + '-staging')
    assert not dest.exists() and not staging.exists() and not OUT.exists()
    assert dest.resolve().is_relative_to((CARD / 'autorun/mods').resolve())
    # The current module must match the pinned UI2 envelope in every
    # file that Start1 does not intentionally replace.
    for n, digest in proof['payload_sha256'].items():
        if n not in proof['changed_payload']:
            assert sha(old_module / n) == digest, n
    stamp = datetime.now(timezone(timedelta(hours=3))).strftime('%Y%m%d-%H%M%S')
    backup = Path.home() / 'AM-Mod-Backups' / (stamp + '-start1')
    assert shutil.disk_usage(CARD).free > archive.stat().st_size * 3
    backup.mkdir(parents=True, exist_ok=False)
    OUT.mkdir(parents=True, exist_ok=False)
    protected = files_below(CARD / 'autorun')
    for rel in ['autorun.sh', 'ChopFX/active-release', 'mpcqol.conf',
                'MPC-Sample/Projects/.am-mod-usb-audio']:
        p = CARD / rel
        if p.is_file():
            protected[rel] = sha(p)
    for p in CARD.rglob('*.xpj'):
        assert not p.is_symlink(), p
        protected[p.relative_to(CARD).as_posix()] = sha(p)
    shutil.copytree(old_module, backup / 'autorun/mods' / OLD)
    for rel in ['autorun.sh', 'autorun/autorun.sh', 'autorun/autorun.json',
                'autorun/autorun.check', 'autorun/sampleboot/sampleboot.conf',
                'autorun/sampleboot/last', 'MPC-Sample/Projects/.am-mod-usb-audio']:
        p = CARD / rel
        if p.is_file():
            b = backup / rel
            b.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(p, b)
    for p in backup.rglob('*'):
        if p.is_file():
            assert sha(p) == sha(CARD / p.relative_to(backup)), p
    (backup / 'protected-before.json').write_text(json.dumps(protected, indent=2) + '\n')
    staging.mkdir()
    with zipfile.ZipFile(archive) as z:
        assert z.testzip() is None
        prefix = 'autorun/mods/' + MODULE + '/'
        assert {n[len(prefix):] for n in z.namelist() if not n.endswith('/')} == set(proof['payload_sha256'])
        for n, digest in proof['payload_sha256'].items():
            rel = PurePosixPath(n)
            assert not rel.is_absolute() and '..' not in rel.parts and '\\' not in n and ':' not in n
            data = z.read(prefix + n)
            assert hashlib.sha256(data).hexdigest() == digest
            target = staging / n
            assert target.resolve().is_relative_to(staging.resolve())
            target.parent.mkdir(parents=True, exist_ok=True)
            with target.open('xb') as f:
                f.write(data)
                f.flush()
                os.fsync(f.fileno())
            assert sha(target) == digest, n
    for rel, digest in protected.items():
        assert sha(CARD / rel) == digest, rel
    staging.rename(dest)
    for n, digest in proof['payload_sha256'].items():
        assert sha(dest / n) == digest, n
    with last.open('wb') as f:
        f.write((MODULE + '\n').encode())
        f.flush()
        os.fsync(f.fileno())
    assert last.read_text().strip() == MODULE
    for rel, digest in protected.items():
        if rel != 'autorun/sampleboot/last':
            assert sha(CARD / rel) == digest, rel
    result = dict(status='INSTALLED_NOT_EXECUTED', module=MODULE, card=str(CARD),
                  backup=str(backup), payload_files=len(proof['payload_sha256']),
                  protected_existing_files=len(protected) - 1,
                  zip_sha256=proof['zip_sha256'], library_sha256=proof['library_sha256'],
                  last_selection=MODULE, manual_menu_timeout=0,
                  usb18_preference_unchanged=True, old_modules_unchanged=True,
                  hardware_tested=False, payload_sha256=proof['payload_sha256'])
    (OUT / 'verification.json').write_text(json.dumps(result, indent=2) + '\n')
    print(json.dumps({k: v for k, v in result.items() if k != 'payload_sha256'}, indent=2))


if __name__ == '__main__':
    main()
