# Am MOD r34c — plugin parameter readouts and live Chords

r34c brings together Mixer Synth Fix 2, Chords Live and Host OPT2 for Akai MPC Sample **1.3.0.12** and **1.4.0.8**. Firmware 1.4 uses a local copy of the 1.3.0.12 application in Legacy mode.

## Plugin parameter readouts

- External effects and synths show the requested value immediately while a knob turns, including when a processor is idle or busy. Pending VST2 values use a normalized numerical readout (0.000–1.000); recognized switches show On/Off. Once the DSP adopts the edit, the author's label, preset name and units appear. CLAP numeric fallback uses the actual parameter range. Formatting is read-only.
- Compatible ARM64 VST2/CLAP instruments and effects from [SampleMods](https://samplemods.com/) remain supported. Copy their complete folders into `SD:/VST2 Plugins/` and restart. In Mixer FX, B3 switches skin/parameters; in Synth use Shift+B3. The native Sample Screen SDK renders animated plugin pages such as AM Grain (separate experimental plugin).

## Chords and arpeggiator

- In **Arrange → Pads**, **Chop** opens the saved slices of the last selected Sample pad, including with the recorder minimized. For Chords, enable **16 Levels Tune** first, then press **Chop**.
- **Mixer → Synth → 16 Levels → Chop** opens Chords and keeps the selected instrument on screen. Chord quality, extensions, inversion and octave update held notes immediately for synths and samples. Shared pitches continue to sound.
- The header shows all held chord names and the combined pitches. **C + Em** shows **C4, E4, G4, B4**. Octaves remain distinct, and the current arpeggio note or group is highlighted through each step.
- **K3** selects the pattern. **Shift+K3** in Chords adjusts **Gate from 5% to 95%**, with a 50% default. **Shift+K2** toggles Arp and **Shift+K1** selects the range. B1–B3 select divisions in the Note Repeat toolbar. K1–K3 remain available during Note Repeat in Arrange, including with the recorder minimized.

![Chords Live test preview with C and Em held](media/chords-live.png)

## Audio and workflow

- Arrange clears normalization buffers to the current audio block size. The overlapping clip test produced bit-identical PCM before and after the change.
- The VST2 and CLAP host reuses stable prepared parameters. Snapshot changes and button commands retain their order. VST2 in-place processing skips clearing an unused output buffer.
- External synths can sleep after 30 seconds of silence while Keys is enabled and wake in the audio block that receives the first accepted note. The common Arrange instrument syncs changed parameters from knobs and MIDI CC. Live and Arrange use separate DSP instances through one shared Source Synth FX chain.
- Sample avoids publishing duplicate voice and pad snapshots while retaining peak tracking. Mixer Stop reaches Arrange, and the external instrument editor prefers the live instance when the Arrange preset matches.
- The Sample browser’s Programs view supports **PGM, XPM and XPJ** with a bank review step. The import path binds layers to the loaded sample identity. Full import of the previously failing project still needs device verification.

## USB and validation

In **Master + A–H** mode, USB channels **1–2** carry Master and **3–4** through **17–18** carry A through H. Firmware 1.4 uses the stock UAC2 function. Individual DAW labels on 1.4 remain open. External FX Bypass keeps DSP running to preserve tails and editor commands. Core4 improvement still needs a same-project comparison on the MPC.

The previous Mixer Synth Fix 2 passed user testing on the device. See `RELEASE_VERIFICATION.json` for r34c build, library and installer checks. Physical boot, Core4 comparison, full on-device import and USB recording in a DAW are pending.

Choose the ZIP matching the installed firmware. Use the `sampleboot-` ZIP for an existing SampleBoot card and the `am-mod-` ZIP for a standard installation or another supported boot menu. Firmware 1.4 needs a locally supplied Akai 1.3.0.12 application. The release includes the mod, source and notices. Akai firmware, projects, samples and external plugin collections are supplied separately.

[Installation, update and rollback in Russian](INSTALL-r34c.ru.md)
