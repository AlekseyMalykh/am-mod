# Am MOD r35b · Step Edit, Arrange and mixer performance

Changes since r35a for MPC Sample running **FW 1.4.0.8 Legacy**. Supply your own MPC Sample 1.3.0.12 application. The installed OS stays on 1.4.

## Installation

Back up your SD card and projects. In the [Windows installer](https://github.com/AlekseyMalykh/am-mod/releases/download/r35b/MPC-Sample-Mod-Installer.exe), select the card root and the unopened ZIP. Check the installation mode, wait for Done, safely eject the card and restart the MPC.

| Boot method | Package | After restart |
|---|---|---|
| D.S.B Boot | [Universal ZIP](https://github.com/AlekseyMalykh/am-mod/releases/download/r35b/am-mod-r35b_1.4.zip) | Select AM Mod in the system list |
| mpc-boot-thingy | [Universal ZIP](https://github.com/AlekseyMalykh/am-mod/releases/download/r35b/am-mod-r35b_1.4.zip) | Open AM Mod in the app list |
| SampleBoot | [SampleBoot ZIP](https://github.com/AlekseyMalykh/am-mod/releases/download/r35b/sampleboot-r35b_1.4.zip) | Select Am MOD in the module list |
| SD without a menu | [Universal ZIP](https://github.com/AlekseyMalykh/am-mod/releases/download/r35b/am-mod-r35b_1.4.zip) | The mod starts automatically |

## AM Grain 0.1.2

Merge **VST2 Plugins** from the [granulator ZIP](https://github.com/AlekseyMalykh/am-mod/releases/download/r35b/AM-Grain-0.1.2-mpc-arm64.zip) into the SD root, keeping other plugins. Restart and choose **Mixer → FX → empty slot → AM Grain**. B3 switches views. Adjust Mix with K3 on bank 1, then turn DATA to bank 2 and use K1 for Freeze.

[AM Grain setup](https://github.com/AlekseyMalykh/am-mod/releases/download/r35b/AM-Grain-INSTALL.md) · [Build guide](https://github.com/AlekseyMalykh/am-mod/releases/download/r35b/BUILD.md)

Build, emulated UI and all four installer modes passed. Hardware boot and sustained load testing on MPC are pending.

## Saving projects

**Project → Save Project** keeps B2 Erase for name editing, K3 for Internal or External storage and B3 Save. Exiting the mod still updates Mod-Exit-Last on the SD card.

Save a separately named copy before working in stock firmware. Saving again in stock firmware may discard mod-specific data. Keep the original for plugins and Arrange.

## Step Edit and Piano Roll

- Step Edit follows the selected sample’s 16 Levels layout and transpose. Edit an ordinary hit while preserving timing, length and velocity.
- On sliced samples, 16 Levels opens Tune and Chop opens slice selection. DATA crosses bank boundaries. Use − and + to change banks.
- The extra preview hint under B2 is gone. Hold Shift to check Preview on B1 in Steps and Events.
- In Piano Roll, Sample Record toggles Write. Add chord notes at the same cursor position. Seq Record retains transport recording. Tune also opens for loaded samples without an Orig Note.

## Arrange, instruments and FX

- Fixed Flex Beat position on loops with tempo changes. DATA moves beyond the automation curve on the grid. Reopen saved Flex Beat lanes with B2 in Blocks.
- Synth MIDI and Clip Inst distinguish tracks and clip instruments from Synth slots 1–3. Seq shows the Synth MIDI recording target pad.
- Fixed Shift+B1/B2/B3 triplet selection for Note Repeat and Arp in Chords, and K2 output selection in Mixer → Synth.
- Multiband Compressor uses the full panel for the spectrum, thresholds and gain reduction meters. B2 switches between Note and Key in the tuner.
- **Erase removes built-in and external slot effects immediately.** The EQ editor retains its separate point deletion action.

### Tuner and Multiband Compressor

In Sample or the synth editor, hold **Stop** and press **Chop**. Play one note to check tuning in cents. Press **B2 Key** and play a phrase to estimate its key. **B3 Reset** clears the estimate in Key mode.

| Note · pitch | Key · estimated key |
|---|---|
| ![A4 at 440 Hz](media/r35b/note.png) | ![C major estimate](media/r35b/key.png) |

In **Multiband Compressor**, turn DATA to change pages. On the first page, K1 sets the low band threshold, K2 the ratio and K3 the makeup gain.

![Spectrum, thresholds and gain reduction across three bands](media/r35b/multiband.png)

## Performance and storage

Improved mixer summing and peak detection, plugin list scrolling, idle processing after Freeze and PCM24 writes. Three rapid Stop presses trigger one FX reset. Startup stages missing WAVs in temporary files and allocates a copy buffer only when needed.
