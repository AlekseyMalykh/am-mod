"""Build firmware-free r33a release assets from hash-verified private candidates.

Run under WSL. This never publishes, flashes firmware, or accesses a card.
"""
from pathlib import Path
import hashlib, json, subprocess, zipfile

R = Path(__file__).resolve().parents[1]
O = R / 'out/r33a-public'
O.mkdir(exist_ok=True)
sha = lambda b: hashlib.sha256(b).hexdigest()
BASE = 'b6584cba76e416e432ad202509099d34373dc2c3d6a8fb625f5678bf0193b508'
old = Path('/mnt/c/Users/Алексей/Desktop/akai mpc sample/releases/r32e1/sampleboot-r32e1.zip')
assert sha(old.read_bytes()) == 'f851d7dd2a1ef0c7e5994a6a77823ae8083d73db295f9bbab3820e579cfcc526'
with zipfile.ZipFile(old) as z:
    entry_name = next(n for n in z.namelist() if n.startswith('autorun/') and n.endswith('/autorun.sh'))
    old_entry = z.read(entry_name).decode()
    start = old_entry.index('if ! systemctl is-active --quiet ac50.service')
    end = old_entry.index(': # SD startup logs', start)
    fallback = old_entry[start:end]
with zipfile.ZipFile(O/'am-mod-r30b.zip') as z:
    legal = {n:z.read(n) for n in z.namelist() if n.startswith('SOURCE/usb-audio-names/') and not n.endswith('/')}
    expected_module = z.read('autorun/am_usb_names.ko')
vendor = Path('/mnt/c/Users/Алексей/Desktop/akai mpc sample/sd-clone-trial/vendor/xdg-dbus-proxy')
proxy = (vendor/'arm64/xdg-dbus-proxy').read_bytes()
for p in [vendor/'COPYRIGHT', vendor/'provenance.json', *(vendor/'source').glob('*')]:
    if p.is_file(): legal['licenses/xdg-dbus-proxy/'+p.relative_to(vendor).as_posix()] = p.read_bytes()
assert legal and any(n.startswith('SOURCE/usb-audio-names/') for n in legal)
assert any(n.startswith('licenses/') for n in legal)

manifest = O/'tracked-source-files.json'
tracked = (json.loads(manifest.read_text()) if manifest.exists() else
           subprocess.check_output(['git', 'ls-files', '-z'], cwd=R).decode().split('\0'))
source = {}
for n in tracked:
    p = R / n
    if p.is_file():
        assert p.suffix.lower() not in ('.elf', '.exe', '.img', '.ext4', '.so', '.bin', '.key', '.pem'), n
        source['SOURCE/repository/' + n] = p.read_bytes()
# Newly added release tooling and translations are also part of the source bundle.
for p in (R/'research').glob('*r33a*.py'):
    source['SOURCE/repository/'+p.relative_to(R).as_posix()] = p.read_bytes()
for p in (R/'docs').glob('*r33a*'):
    if p.is_file(): source['SOURCE/repository/'+p.relative_to(R).as_posix()] = p.read_bytes()
for n in ('README.md','README.es.md','README.ru.md','docs/USB_GUIDE.es.md','mpc-mix-bridge/NOTICE.md'):
    source['SOURCE/repository/'+n] = (R/n).read_bytes()

proofs = []
for osver in ('1.3', '1.4'):
    version = 'r33a_' + osver
    P = R/'out'/('ready-'+version)
    proof = json.loads((P/'verification.json').read_text())
    files = {n: (P/n).read_bytes() for n in proof['payload_sha256']}
    for n,h in proof['payload_sha256'].items(): assert sha(files[n]) == h, n
    originals = dict(files)
    assert files['am_usb_names.ko'] == expected_module
    assert files['xdg-dbus-proxy'] == proxy
    del files['MPC-Sample-1.3.0.12']
    label = 'Am MOD r33a · FW ' + osver
    meta = json.loads(files['autorun.json'])
    meta['value0']['scripts'][0]['message'] = label
    files['autorun.json'] = (json.dumps(meta, ensure_ascii=False, indent=2)+'\n').encode()
    files['sampleboot.txt'] = (label+'\n').encode()
    files['dsb-record.txt'] = ('Am MOD r33a\nFW '+osver+'\n').encode()
    if osver == '1.3':
        pre = files['legacy14-preflight.sh'].decode()
        pre = '\n'.join(line for line in pre.split('\n') if '$D/MPC-Sample-1.3.0.12' not in line)
        files['legacy14-preflight.sh'] = pre.encode()
        launcher = files['mod-launcher.sh'].decode()
        assert launcher.count('"$DIR/MPC-Sample-1.3.0.12"') == 2
        files['mod-launcher.sh'] = launcher.replace('"$DIR/MPC-Sample-1.3.0.12"', '"$STOCK"').encode()
    else:
        files['autorun.sh'] = files['autorun.sh'].replace(b'# host-firmware=', ('# legacy-app-sha256='+BASE+'\n# host-firmware=').encode())
    # Preserve the accepted SampleBoot fast handoff; other loaders use the
    # previously published guarded clean-stock handoff before the controller.
    host = BASE if osver == '1.3' else '473fb7260e597e61cc55d9d30595eb9d9aa1304ff1b88960e633ad19457dc91a'
    guarded = fallback.replace(BASE, host)
    entry = files['legacy-entry.sh'].decode()
    marker = '# Controller accepts the verified SampleBoot stopped-stock handoff.\n'
    assert entry.count(marker) == 1
    entry = entry.replace(marker, marker + 'if [ ! -x /run/sampleboot/sampleboot-ui ] || [ -L /run/sampleboot/sampleboot-ui ]; then\n' + guarded + 'fi\n')
    files['legacy-entry.sh'] = entry.encode()
    for parent, child in (('mod-launcher.sh','legacy14-preflight.sh'), ('legacy-entry.sh','mod-launcher.sh'), ('autorun.sh','legacy-entry.sh')):
        before = sha(originals[child]).encode()
        assert before in files[parent], (parent,child)
        files[parent] = files[parent].replace(before, sha(files[child]).encode())
    files['MPC-MIX-CREDITS.txt'] = (R/'mpc-mix-bridge/NOTICE.md').read_bytes()
    files['MPC-MIX-README.ru.txt'] = (R/'docs/USB_GUIDE.ru.md').read_bytes()
    files['autorun.check'] = sha(files['autorun.json']+files['autorun.sh']+b'f7bed1c9-7e90-4731-9194-c996666b4331').encode()
    for n,b in files.items():
        if n.endswith('.sh'): subprocess.run(['sh','-n'], input=b, check=True)
    exact = {}
    frozen = R/'out'/version/'source/sd-mod-session'
    build = json.loads((R/'out'/version/'verification.json').read_text())
    for n,h in build['sources_sha256'].items(): assert sha((frozen/n).read_bytes()) == h,n
    for p in frozen.rglob('*'):
        if p.is_file() and p.suffix in ('.c','.cc','.cpp','.h','.S','.py','.sh') and not any(x in p.parts for x in ('vendor','backups')):
            exact['SOURCE/exact-library/sd-mod-session/'+p.relative_to(frozen).as_posix()] = p.read_bytes()
    exact['SOURCE/exact-library/build-verification.json'] = (R/'out'/version/'verification.json').read_bytes()
    for layout in ('am-mod','sampleboot'):
        target = O/(layout+'-'+version+'.zip')
        prefix = 'autorun/' if layout == 'am-mod' else 'autorun/mods/AM-Mod-'+version+'/'
        with zipfile.ZipFile(target,'w',zipfile.ZIP_DEFLATED) as z:
            for n,b in files.items(): z.writestr(prefix+n,b)
            for n,b in {**legal,**source,**exact}.items(): z.writestr(n,b)
            for n in ('README.md','README.es.md','README.ru.md','LICENSE','NOTICE.md'):
                z.writestr(n,(R/n).read_bytes())
            for p in (R/'docs').glob('*.md'): z.writestr('docs/'+p.name,p.read_bytes())
            for p in (R/'docs/media').rglob('*'):
                if p.is_file(): z.writestr(p.relative_to(R).as_posix(),p.read_bytes())
            z.writestr('INSTALLER/mpc_mod_installer.py',(R/'installer/mpc_mod_installer.py').read_bytes())
        with zipfile.ZipFile(target) as z:
            assert z.testzip() is None
            assert not any(n.endswith('/MPC-Sample-1.3.0.12') for n in z.namelist())
            assert all(i.file_size < 60<<20 for i in z.infolist()), 'Unexpected large payload'
        proofs.append(dict(version=version,layout=layout,file=target.name,sha256=sha(target.read_bytes()),payload_sha256={n:sha(b) for n,b in files.items()},firmware_free=True,library_sha256=sha(files['phone-input.so'])))
        print('PASS',target.name,target.stat().st_size,flush=True)
(O/'verification.json').write_text(json.dumps(dict(passed=True,packages=proofs,physical_r33a_acceptance_pending=True),indent=2)+'\n')
