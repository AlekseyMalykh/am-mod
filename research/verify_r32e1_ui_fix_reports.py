"""Validate completed UI1 checks against current sources and the full library."""
import hashlib
import json
from pathlib import Path

root = Path(__file__).resolve().parents[1]
src = root / 'sd-mod-session'
out = root / 'out/starting-stepedit-diagnostics'
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
build = root / 'out/r32e1-ui1'
full = json.loads((build / 'verification.json').read_text())
assert full['passed'] and full['full_preload_constructor']
assert sha(build / 'phone-input.so') == full['library_sha256']
newline_differences = {}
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
    for n, h in data['sources_sha256'].items():
        assert sha(src / n) == h, (suite, n)
    checks[suite] = dict(passed=True, checks=data['checks'], report_sha256=sha(report))
naming = out / 'naming-final.log'
assert 'PASS production naming Shift down/up' in naming.read_text()
assert 'PASS short-pattern paste UI:' in (out / 'pattern-final.log').read_text()
assert 'PASS Events Erase+pad QuestionScreen:' in (out / 'step-final.log').read_text()
checks['naming-arm-ubsan'] = dict(passed=True, log_sha256=sha(naming),
    sources_sha256={n: sha(src / n) for n in ('check_naming_shift.c', 'src/phone_native.c', 'src/phone_input.c')})
result = dict(passed=True, library_sha256=full['library_sha256'], checks=checks,
              release_archive_crlf_differences=newline_differences,
              full_preload_constructor=True, hardware_tested=False, installed=False,
              count_in_cause='User confirmed USB source selected while playing Synth; selecting Synth starts recording')
(out / 'verification.json').write_text(json.dumps(result, indent=2) + '\n')
print('PASS current sources, five suites + ARM UBSan naming + full release preload')
