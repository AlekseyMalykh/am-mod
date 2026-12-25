# Am MOD r34 RC2

- Boot splash and About now show r34 RC2; each firmware gets a newly built boot helper.
- Service memory limit increased from 800 MiB to 1024 MiB. At 128 MiB remaining, an early UI guard performs normal Sequence/Arrange Stop and shows LOW MEMORY over every screen. The project remains open; B3 closes the warning for saving/editing. Play/Rec stay blocked until 192 MiB reserve returns. No automatic restart and no process termination by this guard. This does not fix a memory leak or guarantee protection against a single large allocation/system OOM.
- K parameter readouts raised 3 pixels in FX, AM Synth and external plugin editors, including Shift pages.
- Synth screen: Knob FX opens the full Mixer; Shift+Knob FX opens the Synth channel FX chain. Instrument bindings are retained.

Software checks: two byte-identical clean builds of 179 units; host ASan/UBSan and ARM UBSan memory policy/UI; Synth navigation and painter regressions; DRM ownership/error checks; actual full-library external FX/instrument UI on firmware 1.3/1.4 with footer bounds assertions. Physical hardware acceptance remains pending. RC1 remains available for rollback.

Install the ZIP matching firmware 1.3.0.12 or 1.4.0.8 Legacy using installer 1.7.2. No firmware or external plugin collection is included. Firmware 1.4 needs your own verified local Akai 1.3 application.
