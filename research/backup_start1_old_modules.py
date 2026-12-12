"""Back up old AM Mod entries before the user's requested card cleanup.

Produces a verified ZIP and an explicit deletion plan; does not delete files.
"""
import hashlib
import json
import os
import re
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
CARD = Path('D:/')
KEEP = 'AM-Mod-r32e1-Legacy14-Start1'
OUT = ROOT / 'out/physical-start1-card-install'


def main():
    assert os.name == 'nt'
    install = json.loads((OUT / 'verification.json').read_text())
    assert install['status'] == 'INSTALLED_NOT_EXECUTED'
    backup = Path(install['backup'])
    protected = json.loads((backup / 'protected-before.json').read_text())
    mods = CARD / 'autorun/mods'
    targets = sorted(p for p in mods.iterdir() if p.is_dir() and
                     re.fullmatch(r'_?AM-Mod-.+', p.name) and p.name != KEEP)
    assert {p.name for p in targets} == {'AM-Mod-r32e1-Legacy14-UI1', 'AM-Mod-r32e1-Legacy14-UI2'}
    assert (CARD / 'autorun/sampleboot/last').read_text().strip() == KEEP
    archive = backup / 'old-am-modules.zip'
    manifest = {}
    with zipfile.ZipFile(archive, 'x', zipfile.ZIP_DEFLATED, compresslevel=1) as z:
        for directory in targets:
            resolved = directory.resolve()
            assert resolved.parent == mods.resolve() and resolved.name != KEEP
            print('Backing up', directory.name, flush=True)
            for p in sorted(directory.rglob('*')):
                assert not p.is_symlink() and p.resolve().is_relative_to(resolved)
                rel = p.relative_to(CARD).as_posix()
                if p.is_dir():
                    z.writestr(rel + '/', b'')
                    continue
                before = p.stat()
                digest = hashlib.sha256()
                with p.open('rb') as f, z.open(rel, 'w', force_zip64=True) as dest:
                    while chunk := f.read(1024 * 1024):
                        digest.update(chunk)
                        dest.write(chunk)
                after = p.stat()
                assert (before.st_size, before.st_mtime_ns) == (after.st_size, after.st_mtime_ns), rel
                assert digest.hexdigest() == protected[rel], rel
                manifest[rel] = dict(sha256=digest.hexdigest(), size=after.st_size,
                                     mtime_ns=after.st_mtime_ns)
    with zipfile.ZipFile(archive) as z:
        assert z.testzip() is None
        for rel, data in manifest.items():
            h = hashlib.sha256()
            with z.open(rel) as f:
                while chunk := f.read(1024 * 1024):
                    h.update(chunk)
            assert h.hexdigest() == data['sha256'], rel
    for rel, data in manifest.items():
        st = (CARD / rel).stat()
        assert (st.st_size, st.st_mtime_ns) == (data['size'], data['mtime_ns']), rel
    plan = dict(status='BACKUP_VERIFIED_READY_FOR_ARCHIVE', card=str(CARD),
                keep=KEEP, backup=str(archive),
                backup_sha256=hashlib.sha256(archive.read_bytes()).hexdigest(),
                targets=[str(p.resolve()) for p in targets], files=manifest,
                remaining_other_mods=sorted(p.name for p in mods.iterdir()
                                           if p.is_dir() and p not in targets))
    (OUT / 'old-am-cleanup-plan.json').write_text(json.dumps(plan, indent=2) + '\n')
    print('BACKUP VERIFIED', len(targets), 'modules', len(manifest), 'files', archive, flush=True)


if __name__ == '__main__':
    main()
