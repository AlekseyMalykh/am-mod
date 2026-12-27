"""Package r34c from verified RC3 firmware layouts and the fresh r34c build."""

import hashlib
import json
from pathlib import Path
import shutil
import sys
import zipfile

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'out/r34c'
PACKAGES = OUT / 'packages'
RC3 = ROOT.parent / 'r34-rc3-device-fixes/out/r34-rc3/packages-final'
sys.path.insert(0, str(ROOT / 'installer'))
import mpc_mod_installer as installer


def sha(data):
    return hashlib.sha256(data).hexdigest()


def read_json(path):
    return json.loads(path.read_text(encoding='utf-8'))


def encode_json(value):
    return (json.dumps(value, indent=2) + '\n').encode()


def archive(path, files):
    with zipfile.ZipFile(path, 'w', compression=zipfile.ZIP_DEFLATED) as z:
        for name, data in sorted(files.items()):
            z.writestr(zipfile.ZipInfo(name, date_time=(2020, 1, 1, 0, 0, 0)), data, zipfile.ZIP_DEFLATED)
    with zipfile.ZipFile(path) as z:
        assert z.testzip() is None


def runtime_for(original, firmware, library, splash):
    runtime = dict(original, **{'phone-input.so': library, 'boot-splash': splash})
    version = f'r34c_{firmware}'
    for name in runtime:
        if name.endswith('.sh'):
            runtime[name] = (runtime[name].replace(f'r34-rc3_{firmware}'.encode(), version.encode())
                             .replace(sha(original['phone-input.so']).encode(), sha(library).encode())
                             .replace(sha(original['boot-splash']).encode(), sha(splash).encode()))
    label = f'Am MOD r34c FW {firmware}'
    manifest = json.loads(runtime['autorun.json'])
    manifest['value0']['scripts'][0]['message'] = label
    runtime['autorun.json'] = encode_json(manifest)
    runtime['sampleboot.txt'] = (label + '\n').encode()
    runtime['dsb-record.txt'] = f'Am MOD r34c\nFW {firmware}\n'.encode()
    chain = [('mod-launcher.sh', 'legacy14-preflight.sh'),
             ('legacy-entry.sh', 'mod-launcher.sh'), ('autorun.sh', 'legacy-entry.sh')]
    for parent, child in chain:
        if sha(original[child]).encode() in original[parent]:
            runtime[parent] = runtime[parent].replace(sha(original[child]).encode(), sha(runtime[child]).encode())
    runtime['autorun.check'] = sha(runtime['autorun.json'] + runtime['autorun.sh'] + installer.AUTORUN_CHECK_SALT).encode()
    for name, data in runtime.items():
        if name.endswith('.sh') or name in ('autorun.json', 'sampleboot.txt', 'dsb-record.txt'):
            assert b'r34-rc3' not in data and b'Host OPT2' not in data, name
    return runtime


def main():
    PACKAGES.mkdir(parents=True, exist_ok=True)
    build = read_json(OUT / 'build/build-verification.json')
    rebuild = read_json(OUT / 'rebuild/build-verification.json')
    ui = read_json(OUT / 'build/verification.json')
    library = (OUT / 'build/phone-input.so').read_bytes()
    assert build == rebuild and build['fresh_translation_units'] == 179 and build['passed']
    assert sha(library) == build['library_sha256'] == ui['library_sha256']
    assert ui['passed'] and ui['full_ui_firmware'] == ['1.3', '1.4']
    assert ui['build_report_sha256'] == sha((OUT / 'build/build-verification.json').read_bytes())
    proof = dict(revision='r34c', build_verified=True, byte_identical_rebuild=True, build=build,
                 full_ui_firmware=ui['full_ui_firmware'], source_test_reports_sha256=ui['reports_sha256'],
                 physical_boot_tested=False, physical_core4_comparison=False, full_device_import_tested=False)
    common = {'README.md': (ROOT / 'docs/RELEASE_NOTES-r34c.md').read_bytes(),
              'README.ru.md': (ROOT / 'docs/RELEASE_NOTES-r34c.ru.md').read_bytes(),
              'INSTALL.ru.md': (ROOT / 'docs/INSTALL-r34c.ru.md').read_bytes(),
              'BUILD.md': (ROOT / 'docs/BUILD-r34c.md').read_bytes(),
              'RELEASE_VERIFICATION.json': encode_json(proof),
              'media/chords-live.png': (ROOT / 'out/chords-live/ui-live-preview.png').read_bytes()}
    for path in (OUT / 'source').rglob('*'):
        if path.is_file():
            common['SOURCE/exact-library/' + path.relative_to(OUT / 'source').as_posix()] = path.read_bytes()
    tests = ROOT / 'sd-mod-session/build'
    for name, digest in ui['reports_sha256'].items():
        data = (tests / name).read_bytes()
        assert sha(data) == digest, name
        common['CHECKS/' + name] = data
    previous = {record['file']: record for record in read_json(RC3 / 'verification.json')['packages']}
    records = []
    for firmware in ('1.3', '1.4'):
        prior = RC3 / f'am-mod-r34-rc3_{firmware}.zip'
        assert sha(prior.read_bytes()) == previous[prior.name]['sha256']
        with zipfile.ZipFile(prior) as z:
            original = {n.removeprefix('autorun/'): z.read(n) for n in z.namelist() if n.startswith('autorun/') and not n.endswith('/')}
            support = {n: z.read(n) for n in z.namelist() if not n.endswith('/') and
                       (n in ('LICENSE', 'NOTICE.md') or n.startswith(('licenses/', 'INSTALLER/', 'SOURCE/usb-audio-names', 'SOURCE/repository/', 'SOURCE/installer/')))}
        assert {n: sha(v) for n, v in original.items()} == previous[prior.name]['payload_sha256']
        splash = (OUT / f'build/boot-splash-{firmware}').read_bytes()
        assert sha(splash) == build['splash_sha256'][firmware]
        runtime = runtime_for(original, firmware, library, splash)
        assert installer.LEGACY_APP_NAME not in runtime
        assert runtime['usb-mode.sh'] == original['usb-mode.sh']
        for layout in ('am-mod', 'sampleboot'):
            name = f'{layout}-r34c_{firmware}.zip'
            module = f'AM-Mod-r34c_{firmware}' if layout == 'sampleboot' else None
            prefix = f'autorun/mods/{module}/' if module else 'autorun/'
            path = PACKAGES / name
            archive(path, {**common, **support, **{prefix + n: v for n, v in runtime.items()}})
            pkg = installer.Package.from_file(path)
            assert pkg.revision == f'r34c_{firmware}' and pkg.message == f'Am MOD r34c FW {firmware}'
            assert pkg.sampleboot_module == module and bool(pkg.legacy_app_sha256) == (firmware == '1.4')
            assert pkg.host_firmware == {'1.3': '1.3.0.12', '1.4': '1.4.0.8'}[firmware]
            assert pkg.files == runtime
            records.append(dict(file=name, firmware=firmware, version=pkg.revision, layout=layout,
                                sha256=pkg.sha256, payload_sha256={n: sha(v) for n, v in runtime.items()}))
            print('PASS package', name, flush=True)
    for name in ('MPC-Sample-Mod-Installer.exe', 'mpc_mod_installer.py'):
        shutil.copyfile(RC3 / name, PACKAGES / name)
    for name in ('README.md', 'README.ru.md', 'INSTALL.ru.md', 'BUILD.md', 'RELEASE_VERIFICATION.json'):
        (PACKAGES / name).write_bytes(common[name])
    (PACKAGES / 'media').mkdir(exist_ok=True)
    (PACKAGES / 'media/chords-live.png').write_bytes(common['media/chords-live.png'])
    (PACKAGES / 'verification.json').write_bytes(encode_json(dict(passed=True, packages=records)))


if __name__ == '__main__':
    main()
