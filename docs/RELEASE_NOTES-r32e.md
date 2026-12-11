# Am MOD r32e

For Akai MPC Sample firmware **1.3.0.12**. Changes since public r32c: Arrange tempo maps, independent playback, six guitar pedals and step-editor fixes. [User guide](USER_GUIDE-r32e.md) · [Подробно по-русски](RELEASE_NOTES-r32e.ru.md).

## Arrange

- Saved tempo maps with Step and Linear transitions, point editing and Undo/Redo. Hold Tempo to edit; a short press retains Tap Tempo. The first sequence initializes an empty map; later insertions do not overwrite it.
- Supported current-kit Pads/sequence notes, Synth and WAV use independent playback without service Seq128. Recording/count-in and export retain their legacy backend.
- Fixed repeat Play, position reporting, Stop and transport handoffs between screens. Arrange can continue through the Mixer; Seq/Sample Play hands transport to the selected normal sequence.
- Shift+Play inside Loop starts a partial first pass at the cursor, followed by full loop passes. A cursor outside the window falls back to its left edge. Ordinary Play starts at the left edge.
- WAV keeps source speed and pitch when BPM changes. Musical block bounds can cut its tail or leave silence.
- Song-length, recording-source/indicator and mixed-material improvements. Loop Overdub, Replace, One pass and Cycle are implemented; their full device matrix still needs separate validation.

## Steps, Events and shortcuts

- Selected Steps retain their content colour with a steady white frame instead of a periodically white fill; physical-pad cursor pulsing remains.
- Circular Steps time navigation in both directions. Stop+DATA jumps left to the start or right to the final step in Steps and Events.
- Steps K1 selects 1/2/4/8/16/32/64/128 bars; Shift+K1 selects exact lengths 1…128 in increments of one. Releasing Shift preserves odd lengths; native length commands retain Undo.
- To insert a chop: select an empty step of a sliced sound → Chop or 16 Levels → choose/audition a slice on a pad → B3 Apply. Write may be Off. Cancel creates no event; actual slice counts up to 128 are respected. Levels can reopen a Chop event when no Levels event occupies that step.
- Stop+Play auditions the position without starting playback in both editors. Optional automatic stopped-cursor preview: Project → Mod Settings → Step Edit → Step preview, default Off. The green strip follows explicit stopped cursor movement independently of preview.
- Seq Shift+K1 restores native fine Bars, Shift+K2 retains time signature, Shift+K3 selects sequence colour with Am MOD lighting, and K3 remains Swing.
- Metronome volume moves to Project → Mod Settings → Quick, 0…100%, via K1 or DATA edit. Fixed the live-engine binding behind “Unavailable”.
- Stop finishes recording and stops transport. Seq Rec finishes the take while playback continues.
- FX Chain: Shift+B2 = chain bypass, Shift+Erase = copy effect, Shift+B3 = paste.

## Effects and Mixer

Six original **Guitar** pedals: **AM Hush** gate, **Squeeze** compressor, **Lift** boost, **Copper** overdrive, **Gravel** distortion and **Wool** fuzz. Each has six parameters on K1–K3 and Shift+K1–K3, with Illustrated pedal displays.

Retained from r32c: Dynamic EQ, Multiband Compressor, Space Verb, De-esser and all 16 permitted Henry Skillz effects. Thank you Henry Skillz! [Author's project](https://github.com/Holla-Back-Entertainment/hs-mpc-plugins). Author DSP is unchanged; private sources are not published. [NOTICE](../NOTICE.md).

Mixer physical pads: 1–8 = A–H, 9 = Synth, 10/11 = L/R, 12 = Master, 13–16 = FX 1–4. Keyboard and sound-assignment modes have their own pad actions.

## Limits and status

The author tested the latest fixes on the MPC and approved publication on 11 December 2026. The release is based on r32e14. Full ARM compilation/preload and 24 mandatory current software check sets passed. Historical reports are labelled separately, not presented as newly rerun tests.

Arrange and its recorder remain beta. Recent acceptance does not close every older scenario:

- Variable-tempo export is blocked; use constant BPM for export. Full recording/count-in/export independence from Seq128 is unfinished.
- Stop is required for tempo edits and opening clips. Material/map changes may require Stop and a new Play; seamless republishing of all edits is not promised.
- Linear-transition crackle and the historical Save/USB EIO scenario remain separate validation items, not claimed fixed.
- Limits: 32 tracks, 32 library entries, 512 clips; native sequence length 1…128 bars. Decoded WAV total up to 256 MiB, no streaming/time-stretch or automatic WAV block-length adjustment to BPM.
- Multi-Synth runtime exists, but complete instance creation/selection UI is unfinished. Freeze/Bounce, a Sample-like audio-block editor, full automation, direct Browser MIDI/WAV import and VST hosting are not implemented.

Save projects with their WAVs and keep a copy before opening in stock firmware or older mods, which may discard new fields on save.

Next: independent recording/export, audio-block editing, multi-Synth controls, then automation.
