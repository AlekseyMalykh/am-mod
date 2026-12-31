# Am MOD r35c · Steps and 16 Levels

In **Steps**, hold B1 Sound and tap a pad to select a sound. Release B1 and press **16 Levels**. The screen keeps its 4×4 grid while the pads become a keyboard. Turn DATA to move the blinking edit cursor independently of playback. Tap a pad to write its pitch to the selected step. Press **16 Levels** again to exit.

### Changes since r35b

- The pad determines pitch and the cursor determines timing. Select step 5 and tap pad 9, then tap another pad to replace the pitch on step 5. No Seq Rec or Apply is required.
- When the edit cursor and playhead share a pad, their colors alternate. An outline marks the edit position on screen.
- Use −/+ for pages in the regular Steps grid, octaves in 16 Levels and slice banks in Chop. Press both together to reset the octave.
- In the Steps keyboard, Shift + K1 selects the layout, Shift with −/+ shifts it by one semitone and K3 sets velocity for new notes. Existing notes keep their pitch. Use Piano Roll to edit chords.
- Octave controls also work in Chords and on the sample and synth keyboards, including Sample Record and Arrange.

**MPC Sample FW 1.4.0.8 Legacy** requires your own MPC Sample 1.3.0.12 application. The installed OS stays on 1.4.

## Installation

Back up your SD card and projects. In the [Windows installer](https://github.com/AlekseyMalykh/am-mod/releases/download/r35c/MPC-Sample-Mod-Installer.exe), select the card root and the unopened ZIP. Check the installation mode, wait for Done, safely eject the card and restart the MPC.

| Boot method | Package | After restart |
|---|---|---|
| D.S.B Boot | [Universal ZIP](https://github.com/AlekseyMalykh/am-mod/releases/download/r35c/am-mod-r35c_1.4.zip) | Select AM Mod in the system list |
| mpc-boot-thingy | [Universal ZIP](https://github.com/AlekseyMalykh/am-mod/releases/download/r35c/am-mod-r35c_1.4.zip) | Open AM Mod in the app list |
| SampleBoot | [SampleBoot ZIP](https://github.com/AlekseyMalykh/am-mod/releases/download/r35c/sampleboot-r35c_1.4.zip) | Select Am MOD in the module list |
| SD without a menu | [Universal ZIP](https://github.com/AlekseyMalykh/am-mod/releases/download/r35c/am-mod-r35c_1.4.zip) | The mod starts automatically |

## AM Grain 0.1.2

Merge **VST2 Plugins** from the [granulator ZIP](https://github.com/AlekseyMalykh/am-mod/releases/download/r35c/AM-Grain-0.1.2-mpc-arm64.zip) into the SD root, keeping other plugins. Restart and choose **Mixer → FX → empty slot → AM Grain**. B3 switches views. Adjust Mix with K3 on bank 1, then turn DATA to bank 2 and use K1 for Freeze.

[AM Grain setup](https://github.com/AlekseyMalykh/am-mod/releases/download/r35c/AM-Grain-INSTALL.md) · [Build guide](https://github.com/AlekseyMalykh/am-mod/releases/download/r35c/BUILD.md)

Build, emulated UI and all four installer modes passed. Hardware boot and sustained load testing on MPC are pending.
