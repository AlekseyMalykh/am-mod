"""Build the complete pinned r32e1 library with an explicit UI fix source set.

No device writes or restarts. Release sources/flags/bridges remain the baseline.
"""
import argparse
import hashlib
import json
import struct
import subprocess
import sys
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
CHANGED = ['src/arrangement_ui.inc', 'src/music_ui.c', 'src/pattern_roll.inc',
           'src/pattern_tools.cc', 'src/phone_native.c', 'src/piano_roll.c',
           'src/piano_roll.h', 'src/piano_roll_native.inc']
sha = lambda b: hashlib.sha256(b).hexdigest()


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--release', type=Path, required=True)
    p.add_argument('--stock', type=Path, required=True)
    p.add_argument('--output', type=Path, required=True)
    p.add_argument('--version', choices=['r32e1-ui1', 'r32e1-ui2', 'r32e1-start1', 'r32e1-block1', 'r32e1-mix1', 'r32e1-mix2'], default='r32e1-ui1')
    a = p.parse_args()
    changed = CHANGED + (['src/arrange_midi_ui.inc', 'src/arrange_track_record.inc',
                          'src/pattern_tools.h', 'src/sample_record_ui.c',
                          'src/sample_record_ui.h'] if a.version in ('r32e1-ui2', 'r32e1-start1', 'r32e1-block1', 'r32e1-mix1', 'r32e1-mix2') else [])
    if a.version in ('r32e1-start1', 'r32e1-block1', 'r32e1-mix1', 'r32e1-mix2'):
        changed += ['src/mixer_live_native.c', 'src/startup_project.cc',
                    'src/startup_metrics.c', 'src/startup_metrics.h']
    if a.version in ('r32e1-block1','r32e1-mix1', 'r32e1-mix2'):
        changed.append('src/arrange_join_patterns.inc')
        changed += ['src/pattern_clip_window.inc','src/pattern_host.inc']
    if a.version in ('r32e1-mix1','r32e1-mix2'):
        changed += ['src/mpc_mix.c','src/mpc_mix.h','src/mixer_live_native.c',
                    'src/music_settings.c','src/music_settings.h','src/usb_audio_alsa.c']
    changed=list(dict.fromkeys(changed))
    assert sha(a.release.read_bytes()) == '584a7e84726e43fd81a616544726af1773bc395f28a89758bfd7e1a0b9d80f48'
    stock = a.stock.read_bytes()
    assert sha(stock) == 'b6584cba76e416e432ad202509099d34373dc2c3d6a8fb625f5678bf0193b508'
    out = a.output.resolve()
    out.mkdir(parents=True, exist_ok=False)
    source = out / 'source/sd-mod-session'
    source.mkdir(parents=True)
    with zipfile.ZipFile(a.release) as z:
        assert z.testzip() is None
        for n in z.namelist():
            if not n.startswith('SOURCE/sd-mod-session/') or n.endswith('/'):
                continue
            rel = Path(n.removeprefix('SOURCE/sd-mod-session/'))
            assert not rel.is_absolute() and '..' not in rel.parts
            dest = source / rel
            dest.parent.mkdir(parents=True, exist_ok=True)
            dest.write_bytes(z.read(n))
        envelope = json.loads(z.read('SOURCE/verification/compile.json'))
        for n, digest in envelope['sources_sha256'].items():
            if (source / n).exists():
                assert sha((source / n).read_bytes()) == digest, n
        manifest = json.loads(z.read('SOURCE/sd-mod-session/build-info.json'))
        prefix = 'autorun/mods/AM-Mod-r32e1/'
        bundle = out / 'bootstrap-patches.bin'
        with bundle.open('wb') as f:
            for entry in manifest['patches']:
                data = z.read(prefix + entry['file'])
                f.write(struct.pack('<QQ', int(entry['offset'], 16), len(data)) + data)
        bridges = z.read(prefix + 'phone-code.bin')
    changes = {}
    for n in changed:
        before = (source / n).read_bytes() if (source / n).exists() else b''
        after = (ROOT / 'sd-mod-session' / n).read_bytes()
        assert before != after, n
        changes[n] = dict(before=sha(before), after=sha(after))
        (source / n).write_bytes(after)
    commands = []

    def run(*cmd):
        commands.append(list(map(str, cmd)))
        subprocess.run(cmd, cwd=source, check=True)

    (source / 'build').mkdir(exist_ok=True)
    sys.path.insert(0, str(source))
    import phone_build
    class HeadersReady(Exception):
        pass
    def headers(*cmd):
        if cmd[0] == 'aarch64-linux-gnu-g++':
            raise HeadersReady()
        run(*cmd)
    try:
        phone_build.build(stock, headers, None)
    except HeadersReady:
        pass
    assert (source / 'build/phone_bridges.bin').read_bytes() == bridges
    run('python3', 'build_pad_lighting_menu.py')
    flags = list(envelope['compiler_flags'])
    flags[flags.index('-DAM_MOD_VERSION="r32e1"')] = '-DAM_MOD_VERSION="' + a.version + '"'
    linked = envelope['linked_sources']
    if a.version in ('r32e1-start1', 'r32e1-block1', 'r32e1-mix1', 'r32e1-mix2'):
        flags.append('-DMPC_STARTUP_METRICS=1')
        linked.append('src/startup_metrics.c')
    if a.version in ('r32e1-mix1','r32e1-mix2'):
        linked.append('src/mpc_mix.c')
    digests = {n: sha((source / n).read_bytes()) for n in linked + changed}
    objects = []
    for i, n in enumerate(linked):
        cpp = n.endswith('.cc')
        obj = out / f'object-{i:03}.o'
        objects.append(str(obj))
        run('aarch64-linux-gnu-g++' if cpp else 'aarch64-linux-gnu-gcc',
            '-std=c++11' if cpp else '-std=c11', *flags, '-c', n, '-o', str(obj))
    library = out / 'phone-input.so'
    run('aarch64-linux-gnu-g++', '-shared', '-Wl,-z,noexecstack,-z,relro,-z,now',
        '-Wl,--no-undefined', *objects, '-ldl', '-pthread', '-lm', '-o', str(library))
    bootstrap = out / 'bootstrap'
    run('aarch64-linux-gnu-gcc', '-O1', '-g', '-Wall', '-Wextra', '-Werror',
        '-mbranch-protection=standard', '-rdynamic', 'check_resample_bootstrap.c',
        '-ldl', '-lm', '-o', str(bootstrap))
    proc = subprocess.run(['qemu-aarch64', '-L', '/home/user/mpc-rootfs-user-20260808',
                           str(bootstrap), str(a.stock.resolve()), str(library), str(bundle)],
                          cwd=source, capture_output=True, text=True, timeout=60)
    (out / 'bootstrap.log').write_text(proc.stdout + proc.stderr)
    proc.check_returncode()
    assert 'PASS real full preload constructor' in proc.stdout and 'SONG_UI INSTALLED' in proc.stderr
    assert digests == {n: sha((source / n).read_bytes()) for n in digests}
    assert all(sha((ROOT / 'sd-mod-session' / n).read_bytes()) == changes[n]['after'] for n in changed)
    report = dict(passed=True, version=a.version, library_sha256=sha(library.read_bytes()),
                  changed_release_sources=changes, sources_sha256=digests,
                  compiler_flags=flags, commands=commands, full_preload_constructor=True,
                  hardware_tested=False, installed=False, release_source_count=len(linked))
    (out / 'verification.json').write_text(json.dumps(report, indent=2) + '\n')
    print('PASS complete', a.version, 'preload', report['library_sha256'], flush=True)


if __name__ == '__main__':
    main()
