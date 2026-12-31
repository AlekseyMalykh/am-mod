"""Build the r35c-fix3 library and splash helpers from the bundled build plan."""

import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
from pathlib import Path
import subprocess
import tempfile


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source', type=Path, help='Bundled sd-mod-session directory')
    parser.add_argument('plan', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    source, output = args.source.resolve(), args.output.resolve()
    plan = json.loads(args.plan.read_text(encoding='utf-8'))
    inputs = plan['inputs_sha256']

    def verify_inputs():
        present = {p.relative_to(source).as_posix() for p in (source / 'src').rglob('*') if p.is_file()}
        assert present == {n for n in inputs if n.startswith('src/')}
        for name, digest in inputs.items():
            assert sha(source / name) == digest, name

    verify_inputs()
    output.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='r35c-fix3-objects-') as scratch:
        objects = [str(Path(scratch) / f'{i:03}.o') for i in range(len(plan['compile']))]
        prefix_map = f'-ffile-prefix-map={source}=.'

        def compile_one(job):
            command, obj = job
            subprocess.run([*command, prefix_map, '-o', obj], cwd=source, check=True)

        with ThreadPoolExecutor(max_workers=7) as pool:
            for count, _ in enumerate(pool.map(compile_one, zip(plan['compile'], objects)), 1):
                if count % 30 == 0 or count == len(objects):
                    print(f'Compiled {count}/{len(objects)}', flush=True)
        library = output / 'phone-input.so'
        subprocess.run([*plan['link'], *objects, '-ldl', '-pthread', '-lm', '-o', str(library)], check=True)

    helpers = {}
    for firmware in ('1.3', '1.4'):
        splash = output / f'boot-splash-{firmware}'
        version = f'r35c-fix3_{firmware}'
        subprocess.run(['aarch64-linux-gnu-gcc', '-O2', '-static', '-Wall', '-Wextra', '-Werror',
                        f'-DAM_MOD_VERSION="{version}"', 'src/early_drm_splash.c', '-o', str(splash)],
                       cwd=source, check=True)
        assert f'Version {version}'.encode() in splash.read_bytes()
        helpers[firmware] = sha(splash)
    assert b'Version r35c-fix3\0' in library.read_bytes()
    verify_inputs()
    report = dict(passed=True, revision='r35c-fix3', fresh_translation_units=len(objects),
                  library_sha256=sha(library), splash_sha256=helpers, build_plan_sha256=sha(args.plan),
                  compiler=subprocess.check_output(['aarch64-linux-gnu-gcc', '--version'], text=True).splitlines()[0])
    (output / 'build-verification.json').write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')
    print('Built r35c-fix3', report['library_sha256'], flush=True)


if __name__ == '__main__':
    main()
