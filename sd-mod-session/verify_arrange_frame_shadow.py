"""Shadow frame transport module tests; no stock ELF, SD card or device."""
from pathlib import Path
import hashlib, json, subprocess

R = Path(__file__).resolve().parent
O = R / 'build/arrange-frame-shadow'
O.mkdir(parents=True, exist_ok=True)
sources = ['check_arrange_frame_shadow.c', 'src/arrange_frame_shadow.c',
           'src/arrange_frame_bridge.c', 'src/arrange_frame_transport.c']
tracked = sources + ['src/arrange_frame_shadow.h', 'src/arrange_frame_bridge.h',
                     'src/arrange_frame_transport.h', Path(__file__).name]
sha = lambda p: hashlib.sha256((R / p).read_bytes()).hexdigest()
before = {p: sha(p) for p in tracked}
(O / 'verification.json').unlink(missing_ok=True)
checks = []
for name, cc, flags, runner in [
    ('host', 'gcc', [], []),
    ('host-sanitize', 'gcc', ['-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-no-pie'], []),
    ('arm', 'aarch64-linux-gnu-gcc', ['-march=armv8-a', '-static'], ['qemu-aarch64']),
    ('arm-ubsan', 'aarch64-linux-gnu-gcc', ['-march=armv8-a', '-fsanitize=undefined', '-fno-sanitize-recover=all'],
     ['qemu-aarch64', '-L', '/usr/aarch64-linux-gnu']),
]:
    binary = O / name
    subprocess.run([cc, '-std=c11', '-O1', '-g', '-Wall', '-Wextra', '-Werror', '-Isrc',
                    *flags, *sources, '-lm', '-o', str(binary)], cwd=R, check=True)
    result = subprocess.run([*runner, str(binary)], cwd=R, text=True, capture_output=True, timeout=60)
    log = result.stdout + result.stderr
    (O / (name + '.log')).write_text(log)
    print(name, log, flush=True)
    result.check_returncode()
    assert 'PASS shadow transport:' in result.stdout
    checks.append(name)
assert before == {p: sha(p) for p in tracked}
(O / 'verification.json').write_text(json.dumps(dict(passed=True, checks=checks,
    sources_sha256=before, hardware_tested=False, integration_tested=False), indent=2) + '\n')
