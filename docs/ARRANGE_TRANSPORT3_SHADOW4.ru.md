# Am MOD r32d-transport3-shadow4

Experimental diagnostic release. Not for publication.

## Changes

- Project Recovery: avoid repeated unknown-origin processing.
- Synth OPT5: skip redundant idle voice DSP setup.
- Synth OPT6: reduce Scope publication frequency.
- Space Verb: static configuration cache.
- Space Verb: zero-modulation fast path.
- Space Verb: bounded ring-buffer increments.
- Multiband: optimized gain reduction metering.
- Multiband: static coefficient cache.

## Verification

- Project Recovery regression passed.
- Advanced FX host, ASan, ARM64 and UBSan passed.
- Synth Scope host, ASan, ARM64 and UBSan passed.
- Synth Hold, Tracks, Mixer and Channels regressions passed.
- Eight Synth PCM comparisons with Shadow3 passed.
- Two Advanced FX PCM and meter comparisons passed.
- Full preload constructor verification passed.

Historical verification reports are explicitly identified
in check-freshness.json.

## Limitations

Native Arrange playback remains authoritative.
Independent Arrange transport remains in shadow mode.
Hardware DSP performance and dropout elimination are
not yet verified.

DSP profiling remains enabled.
Previous USB multichannel routing fix is retained.
