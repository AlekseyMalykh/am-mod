# Am MOD r32b — recording, Mixer and Piano Roll

December 1, 2026. Consolidates Piano Tests 1–5 on r32a for MPC Sample 1.3.0.12. Feature code is identical to Piano Test 5; the library, splash and About are rebuilt as r32b.

- **Sample Record:** K3 Auto/Button (Auto by default), K1/fader Level, K2 Balance/Pan. Choose targets for every enabled source before recording. Auto waits for Threshold (−60 dB when disabled); Button starts immediately, including silence. Recording pads blink red. Press a recording pad to save only its group; other groups continue. Several sources assigned to one pad become one WAV. A free pad starts the selected group's next take, waiting again in Auto. Stop, Sample Record and closing save started takes; an empty wait creates no sample. Fixed stale targets and deferred pad changes across projects. Saving may pause the same group between takes.
- **Input/Synth Mixer:** existing FX Chain left panel and fader, large L/R meters on the right; K1 Balance/Pan, K2 Output (Master/A–H), K3 Monitor. Erase + pads 13–16 confirms removal of that FX slot. Pad Bank + knob/fader resets the corresponding parameter.
- **Piano Roll:** Seq Record toggles cursor Write with pad velocity and Grid duration. Shared Step Edit/pattern/Arrange gestures: Note Repeat + DATA/fader moves on release; Shift+Erase copies/pastes, Erase deletes; consistent rectangle selection, Tune/Chop and Undo/Redo. Shift+pad selects the nearest note on a row; B2 + pads selects whole rows.
- **Arrange/transitions:** K1–K3 panel, Grid-aligned drawing, return from Sample to retained Arrange without Stop. Mixer restores its pad layout and releases the synth keyboard; Sample releases Synth Record input. The hidden Arrange Recorder yields controls to the visible screen. After Stop, the previous ordinary sequence is restored unless the user selected another. Ordinary Seq Record outside Arrange is blocked while its service sequence is occupied.

## Known limitations

**Leaving a playing Arrange may leave Step Edit on service Seq 128. Edits there do not update the song's blocks and may be lost when Arrange is rendered again. Do not edit Seq 128.** Stop Arrange, wait for the ordinary sequence to return, then open the intended Arrange block or explicitly choose an ordinary sequence. Opening a block's Piano Roll during playback remains unavailable.

Separate playback/edit selections, the shared coloured transport bar and independent sequence recording over Arrange playback are **not included**. Count In, manual destination pads for Arrange takes, independent Arrange-to-Mixer track routing, Piano Roll settings menu, section-name presets, existing-pattern Length/Bars and automatic extension on paste remain open. Arrange recording ends at the song end; songs are limited to 128 bars. Prepared audio fragments are not cleaned up automatically; deleted source sounds are not restored automatically from WAV. No separately confirmed Screen Mirror fix.

## Validation and downloads

All 16 Test 5 verification reports match the current source hashes, including ARM/QEMU and UBSan checks. r32b has a fresh full build, real stock ARM ELF bootstrap/hook checks and production input-route checks. ZIP integrity, loader signatures and payload hashes are verified. Final r32b hardware validation is pending.

Use `am-mod-r32b.zip` with the installer. `am-mod-r32b-sampleboot.zip` provides the `autorun/mods/AM-Mod/` layout for SampleBoot. Both contain the same library; install one layout. Installer unchanged from r32a. Source and reports are included under `SOURCE/`.

[Installation](INSTALL.md) · [Full Russian notes](RELEASE_NOTES-r32b.ru.md) · [Arrange guide](ARRANGE_GUIDE.md)
