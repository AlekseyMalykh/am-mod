# Am MOD r33a

**Firmware 1.4 support and MPC Mix integration — with firmware 1.3 support retained.**

Mixer, effects, Synth, recording tools and an arranger for **Akai MPC Sample**. Am MOD starts from the SD card and runs the application in RAM; it does not flash your MPC.

[English](README.md) · [Español](README.es.md) · [Русский](README.ru.md)

| Your MPC firmware | Choose this release | Boot-menu title |
|---|---|---|
| 1.3.0.12 | [r33a_1.3](https://github.com/AlekseyMalykh/am-mod/releases/tag/r33a_1.3) | Am MOD r33a · FW 1.3 |
| 1.4.0.8 | [r33a_1.4](https://github.com/AlekseyMalykh/am-mod/releases/tag/r33a_1.4) | Am MOD r33a · FW 1.4 |

**r33a is a pre-release.** The new builds have automated checks; the 1.3 build also boots the real MPC application in a full OS 1.3 virtual machine. MPC Mix connection, audio and control were confirmed on physical OS 1.4 with the FIX3 integration. The latest r33a naming changes still need physical-device confirmation. [Release notes and verification](docs/RELEASE_NOTES-r33a.md).

## What's new

- **OS 1.4 compatibility:** a dedicated startup and USB profile, while keeping a separate build for OS 1.3. OS 1.4 currently uses the compatible 1.3 application in a Legacy environment.
- **MPC Mix on iPhone/iPad:** the integrated bridge connects the MPC to the author's mixer and effects app. Choose USB Stereo and enable MPC Mix in Mod Settings, then restart the MPC.
- **Arrange block editing:** preview MIDI block length on the visible grid, join adjacent MIDI patterns, extend the current block when pasting, and edit its trim/repeat/offset window in Piano Roll.
- **Recording:** independent source assignments for prepared tracks and supported simultaneous Pads MIDI + physical audio recording, including separate Rear L/R.
- **Export and naming:** a scrolling export menu, a visible **Input (K1)** label for **DATA / Pads**, improved DATA ownership in name dialogs, and full-field caret rendering for Pads input.
- **Startup:** earlier handoff, splash handling and fewer repeated checks of unchanged files during the same startup.

## MPC Mix — special thanks to orrpunk-art

**A huge thank-you to [orrpunk-art](https://github.com/orrpunk-art) for MPC Mix, the bridge, and permission to integrate and publish this work with Am MOD. This integration would not exist without the author's work and generosity. Please support the original project and follow its updates.**

**[MPC Mix app, AltStore downloads and installation guide](https://github.com/orrpunk-art/altstore)**

1. Install MPC Mix using the author's instructions.
2. In Am MOD open **Project → Mod Settings → Quick**, select **USB Stereo**, and turn **MPC Mix** on.
3. Restart the MPC, connect the iPhone/iPad using a data-capable USB cable, and allow local-network access in the app.
4. Open **Sample** on the MPC and move **MAIN VOLUME** once to initialise the bridge's observed level.

USB18 and MPC Mix are separate profiles: enabling USB18 disables the bridge. Changes apply after restarting the application. The iOS app is distributed by its author and is not included in Am MOD.

[![Watch the video](https://img.youtube.com/vi/jNHb4EHNuc0/hqdefault.jpg)](https://www.youtube.com/shorts/jNHb4EHNuc0)

[Watch on YouTube](https://www.youtube.com/shorts/jNHb4EHNuc0)

## Mixer and original effects

A–H and Master, Synth/input channels, routing, sends, meters and up to four effects per chain. Open the mixer with **Knob FX** and follow the labels for the selected channel and effect.

![Am MOD mixer](docs/media/r32e/mixer-r32e.png)

**Dynamic EQ · Multiband Compressor · Space Verb · De-esser**

![Original Am MOD effects](docs/media/r32e/own-fx-r32e.png)

**Guitar:** AM Hush · Squeeze · Lift · Copper · Gravel · Wool · Tide · Orbit · Echo · Coil. Amp and cabinet processing are also available.

![Tide, Orbit, Echo and Coil](docs/media/r32e1/pedals-r32e1.png)

**Radio:** Telephone / Walkie / Radio voices.

![Radio effect](docs/media/r32e1/radio-r32e1.png)

## Henry Skillz effects

**A huge thank-you to [Henry Skillz](https://github.com/Holla-Back-Entertainment/hs-mpc-plugins) for permission to include all 16 effects.** The author's DSP is unchanged; third-party credits are retained and private author sources are not published. [Third-party notices](NOTICE.md).

![16 Henry Skillz effects](docs/media/r32c/henry-skillz-fx.png)

## Arrange, Synth and sampling tools

Build arrangements from MIDI patterns and WAV blocks, use independent Synth instruments, edit blocks in Piano Roll, and work with Loop, Continue and a Step/Linear tempo map. Pads, Synth and audio recording use the supported Arrange workflows; new recorded loop passes become audible after Stop and a new Play.

The mod also retains Step Edit/Events tools, chords and scale layouts, Browser search/preview, pad EQ, resampling, input monitoring, USB SD Card Access and Screen Mirror.

![Arrange](docs/media/r32/arrange-r32.png)

Gallery images come from earlier versions and production UI renderers with test data; they are not photographs of every r33a workflow.

## Installation

1. Back up your projects and card. Use the package matching **the OS already installed on the MPC**.
2. Recommended: use the updated installer and a local r33a ZIP. Keep your bootloader and other mods; do not overwrite a bootloader's root autorun manually.
3. For **OS 1.4**, supply your own local **1.3.0.12 firmware/application file** when requested. The installer checks and prepares the compatible application locally. Public ZIPs contain no Akai firmware or application.
4. Safely eject the card and restart the MPC. Select **Am MOD r33a · FW 1.3** or **Am MOD r33a · FW 1.4** and verify the version in **Mod Settings → About**.

[Full installation instructions](docs/INSTALL.md) · [USB audio and MPC Mix](docs/USB_GUIDE.md) · [User guide](docs/USER_GUIDE-r33a.md)

## Fixes and current limits

The release includes the Step Edit B3 confirmation fix, block/paste and Piano Roll window fixes, USB-network recovery for the MPC Mix bridge, and naming/input-routing corrections. The physical report also identified why the K1 footer was missing; the export screen is now recognised as its owner.

Mixdown and both Stems modes remain the active export choices. **Sequence, MIDI song and MIDI sequence are at the bottom, disabled and marked “Available in future releases”.**

Arrange and recording remain beta. Variable-tempo audio export, seamless playback of newly recorded passes, full native application-1.4 porting, project-store/8789 and remote Chop navigation are not included. USB18 channel-name improvements and the full physical regression matrix remain open. Keep a working previous version and separate project backups.

[CHANGELOG](CHANGELOG.md) · [Release notes](docs/RELEASE_NOTES-r33a.md) · [Build](docs/BUILD.md) · [LICENSE](LICENSE) · [NOTICE](NOTICE.md)

Unofficial community project, not affiliated with Akai/inMusic. Thank you to orrpunk-art, Henry Skillz, Leusha, the SDK and bootloader authors, Virtual MPC Sample and everyone who tests Am MOD.
