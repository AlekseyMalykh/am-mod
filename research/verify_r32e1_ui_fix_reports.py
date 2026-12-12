"""Validate completed UI candidate checks against current sources and library."""
import argparse
import hashlib
import json
from pathlib import Path

root = Path(__file__).resolve().parents[1]
src = root / 'sd-mod-session'
p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--build', type=Path, default=root / 'out/r32e1-ui1')
p.add_argument('--output', type=Path, default=root / 'out/starting-stepedit-diagnostics')
p.add_argument('--naming-log', type=Path)
p.add_argument('--pattern-log', type=Path)
p.add_argument('--step-log', type=Path)
a = p.parse_args()
out = a.output
out.mkdir(parents=True, exist_ok=True)
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
build = a.build
full = json.loads((build / 'verification.json').read_text())
assert full['passed'] and full['full_preload_constructor']
assert sha(build / 'phone-input.so') == full['library_sha256']
newline_differences = {}
# Included headers and .inc files matter just as much as linked translation units.
production_sources = {}
for compiled in sorted((build / 'source/sd-mod-session/src').rglob('*')):
    if not compiled.is_file():
        continue
    n = compiled.relative_to(build / 'source/sd-mod-session').as_posix()
    current = src / n
    assert current.is_file(), n
    assert current.read_bytes().replace(b'\r\n', b'\n') == compiled.read_bytes().replace(b'\r\n', b'\n'), n
    production_sources[n] = sha(current)
for n, h in full['sources_sha256'].items():
    compiled = build / 'source/sd-mod-session' / n
    assert sha(compiled) == h, n
    if sha(src / n) != h:
        # The public archive retains CRLF in some files, while this Git
        # checkout uses LF. Require exact text equality after only CRLF->LF.
        assert (src / n).read_bytes().replace(b'\r\n', b'\n') == compiled.read_bytes().replace(b'\r\n', b'\n'), n
        newline_differences[n] = dict(compiled_sha256=h, checked_sha256=sha(src / n))
checks = {}
for suite in ('arrange-record-ui', 'mixer-fx-policy', 'transport-strip', 'piano-roll', 'pattern-tools'):
    report = src / 'build' / suite / 'verification.json'
    data = json.loads(report.read_text())
    assert data['passed'] and data['checks'], suite
    if suite == 'pattern-tools':
        assert {'host', 'host-asan', 'arm', 'arm-ubsan', 'ui', 'ui-ubsan',
                'pattern-rgb', 'pattern-rgb-ubsan'} <= set(data['checks'])
    for n, h in data['sources_sha256'].items():
        assert sha(src / n) == h, (suite, n)
    checks[suite] = dict(passed=True, checks=data['checks'], report_sha256=sha(report))
naming = a.naming_log or out / 'naming-final.log'
assert 'PASS production naming Shift down/up' in naming.read_text()
assert 'PASS short-pattern paste UI:' in (a.pattern_log or out / 'pattern-final.log').read_text()
assert 'PASS Events Erase+pad QuestionScreen:' in (a.step_log or out / 'step-final.log').read_text()
if full['version'] == 'r32e1-ui2':
    for mode in ('arm', 'arm-ubsan'):
        log = (src / 'build/arrange-record-ui' / (mode + '.log')).read_text()
        assert 'PASS parallel per-track sources:' in log, mode
    for mode in ('host', 'host-asan', 'arm', 'arm-ubsan'):
        log = (src / 'build/pattern-tools' / (mode + '.log')).read_text()
        assert 'PASS Pads+two-input bundle Store:' in log, mode
checks['naming-arm-ubsan'] = dict(passed=True, log_sha256=sha(naming),
    sources_sha256={n: sha(src / n) for n in ('check_naming_shift.c', 'src/phone_native.c', 'src/phone_input.c')})
result = dict(passed=True, version=full['version'], library_sha256=full['library_sha256'], checks=checks,
              production_sources_sha256=production_sources,
              release_archive_crlf_differences=newline_differences,
              full_preload_constructor=True, hardware_tested=False, installed=False,
              count_in_cause='User confirmed USB source selected while playing Synth; selecting Synth starts recording')
(out / 'verification.json').write_text(json.dumps(result, indent=2) + '\n')
print('PASS current sources, five suites + ARM UBSan naming + full release preload')
