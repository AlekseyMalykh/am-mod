# Am MOD r32c

**Arranger, joint MIDI/audio recording, Mixer, Synth and effects for Akai MPC Sample.**

[English](README.md) · [Русский](README.ru.md) · [Español](README.es.md) · [r32c](https://github.com/AlekseyMalykh/am-mod/releases/tag/r32c)

Firmware **1.3.0.12**. SD-card application, running in RAM; no firmware flashing. Boot without the mod card to return to stock firmware.

## Changes in r32c

Independent MIDI patterns, yellow-cursor playback, Add track, colour swatches, live mute and direct WAV regions without helper pads. Recorder transitions, Mic monitoring after Synth and 16 Levels K controls are fixed. Four Am MOD DSP effects and 16 Henry Skillz FX are included.

[Full release notes](docs/RELEASE_NOTES-r32c.md) · [Arrange](docs/ARRANGE_GUIDE.md) · [Roadmap](docs/ROADMAP.md)

![Arrange](docs/media/r32/arrange-r32.png)

## Henry Skillz FX

**Thank you Henry Skillz for permission to include your effects in Am MOD!** [Henry Skillz / hs-mpc-plugins](https://github.com/Holla-Back-Entertainment/hs-mpc-plugins).

![16 Henry Skillz FX](docs/media/r32c/henry-skillz-fx.png)

Production renderers, test PCM and replacement fonts; not a device photograph. All 16 effects are bundled. Author DSP is unchanged; private author sources are not published. [NOTICE](NOTICE.md).

## Installation

Back up projects and the card. Download `am-mod-r32c.zip` and the installer from the release; macOS/Linux can use the Python installer. Select ZIP and card: the installer detects regular SD, SampleBoot, D.S.B or mpc-boot-thingy. Keep the boot menu root autorun intact. Safely eject and reboot. Use exFAT with an ASCII volume label such as MPC. Installer backups cover autorun, not projects.

[Install and recovery](docs/INSTALL.md) · [Bootloaders](docs/BOOTLOADERS.md)

## Arrange in six steps

1. Stop in Song, then **Shift+B1**.
2. DATA selects time, fader selects row; a sequence pad inserts an independent clip immediately.
3. **Play** starts from the beginning; **Shift+Play** uses the yellow cursor. Loop starts at its window boundary.
4. **Shift+Note Repeat** selects Tracks; click DATA on **+ Add track** to create a track. Erase deletes it immediately; Shift− undoes.
5. **Seq Rec** → sources/destinations → Play records Synth MIDI and audio together. Stop/Seq Rec ends the take; B3 minimizes.
6. Stop to open a clip. **Shift+B1** exports Arrange. Save the project with its WAVs.

## Guides

| Topic | Documentation |
|---|---|
| Arrange | [Controls, recording, colours, Loop](docs/ARRANGE_GUIDE.md) |
| Piano Roll | [Write, notes, K, selection](docs/PIANO_ROLL_CONTROLS.ru.md) |
| Sample/Seq recording | [Auto / Button, pads, Routing](docs/SAMPLE_RECORD_START.ru.md) |
| Synth | [Synth guide](docs/SYNTH_GUIDE.ru.md) |
| Mixer / FX | [Gallery](docs/FX_GALLERY.md), [K controls](docs/FX_KNOB_LAYOUT.ru.md), [new DSP](docs/ADVANCED_FX.ru.md), [HS](docs/HENRY_SKILLZ_BUNDLE.ru.md) |
| USB | [USB guide](docs/USB_GUIDE.ru.md) |
| Troubleshooting | [Feedback](docs/FEEDBACK.ru.md), [known limits](docs/KNOWN_ISSUES.ru.md) |

Knob FX opens Mixer during Song/Arrange playback; B1 Exit returns. USB defaults to Stereo Master; Mod Settings → Quick → USB audio → Master + A–H plus restart enables 18 channels. SD Card Access stops sound while sharing the card. Logs are in `Logs/` inside the mod directory; the installer can collect a bug report.

## Status and roadmap

Arrange and Arrange recording are beta. Host/ARM/QEMU/UBSan checks pass; final r32c hardware validation is pending. Older versions can discard new project fields when saving. Limits: 32 tracks/library patterns, 512 clips, 128 bars, 256 MiB decoded audio without streaming. Overdub, multiple Synth instances, automation and VST are future work.

[Roadmap](docs/ROADMAP.md) · [CHANGELOG](CHANGELOG.md) · [Build](docs/BUILD.md) · [LICENSE](LICENSE)

Unofficial project, not affiliated with Akai/inMusic. Thanks to Leusha, Henry Skillz, D.S.B, SampleBoot, Virtual MPC Sample and the community. Third-party components retain their own terms: [NOTICE](NOTICE.md).
