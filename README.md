# Am MOD r34 RC1

Mixer, effects, synths, recording and an independent Arrange timeline for **Akai MPC Sample**. Starts from SD and runs the application in RAM without flashing the MPC. Separate packages for **1.3.0.12** and **1.4.0.8 Legacy**.

[English](README.md) · [Русский](README.ru.md) · [Español](README.es.md)

## Download

**[Windows installer 1.7.2](https://github.com/AlekseyMalykh/am-mod/releases/download/installer-1.7.2/MPC-Sample-Mod-Installer.exe)** · **[Release and all downloads](https://github.com/AlekseyMalykh/am-mod/releases/tag/r34-rc1)**

| Your MPC firmware | Universal ZIP for the installer | Optional SampleBoot-only ZIP |
|---|---|---|
| **1.3.0.12** | **[Download for 1.3](https://github.com/AlekseyMalykh/am-mod/releases/download/r34-rc1/am-mod-r34-rc1_1.3.zip)** | [SampleBoot 1.3](https://github.com/AlekseyMalykh/am-mod/releases/download/r34-rc1/sampleboot-r34-rc1_1.3.zip) |
| **1.4.0.8 Legacy** | **[Download for 1.4](https://github.com/AlekseyMalykh/am-mod/releases/download/r34-rc1/am-mod-r34-rc1_1.4.zip)** | [SampleBoot 1.4](https://github.com/AlekseyMalykh/am-mod/releases/download/r34-rc1/sampleboot-r34-rc1_1.4.zip) |

[Python installer](https://github.com/AlekseyMalykh/am-mod/releases/download/installer-1.7.2/mpc_mod_installer.py) · [Complete kit, about 103 MiB](https://github.com/AlekseyMalykh/am-mod/releases/download/r34-rc1/r34-rc1-release-kit.zip) · [SHA-256](https://github.com/AlekseyMalykh/am-mod/releases/download/r34-rc1/SHA256SUMS)

Download the installer and the ZIP matching your firmware, then select that local ZIP. Automatic `latest` selects the stable release and skips this RC. Firmware 1.4 requires your own verified local Akai 1.3.0.12 application, supplied through the installer. No Akai application/firmware, factory content or external plugin collection is distributed.

**RC1 is a pre-release.** Software checks passed; complete physical acceptance, five cold boots and sustained-load testing remain pending. Keep the working module and project backups. [Release notes](docs/RELEASE_NOTES-r34-rc1.md) · [Русский](docs/RELEASE_NOTES-r34-rc1.ru.md) · [Hardware checklist](docs/HARDWARE_ACCEPTANCE-r34-rc1.ru.md)

![Am MOD r34 RC1](docs/media/r34-rc1/r34-rc1-cover.png)

**[Windows installation: EXE, local Akai 1.3 file, completion and backups](docs/INSTALL-r34-rc1.md)**

## Arrange and audio

- Independent playback/export without using the user's Seq128 as a service sequence.
- Start/End, gain, pitch/warp, reverse, normalization and fades, with audition, auto-save, Chop and Undo/Redo.
- Overlap lanes, block-at-cursor picker and crossfade curves.
- Consolidate different WAVs on one row into a new WAV, keeping positions, gaps and overlaps without overwriting sources.
- Save a block as an Internal/SD sample or assign it to an empty pad.
- Pad/Synth and batch Freeze retains the source MIDI; new audio is copied into ProjectData on Save/Save As.

![Overlapping block picker](docs/media/r34-rc1/overlap-picker.png)

## Built-in Synth and external instruments

**AM Synth** includes two oscillators, Sub/Noise, filter/envelopes, LFO, Unison/Detune/Spread, Glide and velocity settings. On **Synth**, press **Shift+DATA**, choose AM Synth or an external instrument, then confirm with **DATA**. Arrange tracks and MIDI blocks can use independent instances and states.

Play through Keys/16 Levels or MIDI. **B3 is Hold note**; **Shift+B3 switches external-instrument UI/parameters**. Record **Synth MIDI** or **Synth Audio**, or Freeze a completed MIDI part while retaining its source. Supported instrument assignments/states are saved with the project. [Synth controls](docs/RELEASE_NOTES-r34-rc1.md#synths-and-arrange-instruments)

## External plugins from SampleMods

Compatible **ARM64 VST2/CLAP effects and instruments** from **[SampleMods](https://samplemods.com/)** are supported: [Knob FX](https://samplemods.com/knob-fx/) and [Plugins](https://samplemods.com/plugin/). Copy complete MPC/ARM64 plugin folders with resources into **`SD:/VST2 Plugins/`**, restart and allow scanning. Effects appear in Mixer FX; instruments in Synth. **B3 Params/Skin** switches views in FX, **Shift+B3** in Synth.

**Hold Loop** in the external-plugin editor to reveal a labelled **4×4 action map**. Press a pad while holding Loop; **DATA** changes pages, **Shift+pad** chooses the previous option. Release Loop to return and end held commands. Continuous controls stay on **K1–K3/Shift**. Release Loop before playing notes from pads.

Verified versions include Minicosm, Rodent Drive, Sinewz, Tape 90 and Cortex Filter; baseline instrument integration covers MoonBass and Melodee Sample Engines. Minicosm exposes 25 actions across two pages, including Hold/Tap/Phrase Looper. Mapping depends on plugin metadata/version. This does not promise the whole catalogue, future versions, desktop VST/VST3 or MIDI FX. Download plugins separately from their authors. [Plugin controls](docs/RELEASE_NOTES-r34-rc1.md#loop--pads-external-plugin-buttons)

## Monitor DSP and memory

Watch load with multiple synths/heavy FX. **Mod Settings → Diagnostics → Status bar / Developer Info** provides **CPU/AUD/RAM**, **DV/SV** voices, **Full render/Full late**, max wall/CPU render timing, **Threads** and **Synth load**. Overall CPU does not establish audio-thread headroom; external-plugin SV is not its internal polyphony.

If AUD approaches the buffer budget, Late increases or audio breaks up, reduce workload, compare FX with bypass or Freeze completed parts. Check the densest passage including FX tails. Monitoring aids diagnosis; all historical OOM/dropout causes are not declared resolved.

## Mixer, effects and MPC Mix

A–H/Master, routing, sends, four FX slots, built-in effects and permitted Henry Skillz effects. Open the mixer with **Knob FX**.

![Current Mixer painter, synthetic signal](docs/media/r34-rc1/mixer-overview.png)

**Special thanks to [orrpunk-art](https://github.com/orrpunk-art) for MPC Mix, the bridge and permission to include them. [MPC Mix app, AltStore and guide](https://github.com/orrpunk-art/altstore).** Select USB Stereo and enable MPC Mix in Mod Settings → Quick, then restart. USB18 and MPC Mix are separate, mutually exclusive profiles. Credits and the author's link remain in Settings → About. Thanks to [Henry Skillz](https://github.com/Holla-Back-Entertainment/hs-mpc-plugins) for the effects and permission to bundle them.

## Boot menus and installation

Installer 1.7.2 with the universal ZIP supports **plain SD autorun, SampleBoot, D.S.B Boot and mpc-boot-thingy**, preserving the menu and other modules and backing up replaced files. SampleBoot gets a separate release folder. The additional SampleBoot ZIP is only for that menu. Do not manually overwrite another loader's root with the universal ZIP. [Installation](docs/INSTALL-r34-rc1.ru.md)

## Verification, limits and plans

Two complete 179-unit builds are byte-identical. Twenty-one regression groups, both firmware UI runtimes, Windows/WSL installer checks and actual-package installations into four disposable menu layouts passed. These do not replace physical audio/timing/USB acceptance. [Evidence](docs/RELEASE_VERIFICATION-r34-rc1.json) · [Exact source manifest](docs/release/r34-rc1/source-manifest.json) · [Build guide](docs/BUILD-r34-rc1.md)

Audio is decoded entirely within a 256 MiB Arrange budget; streaming is unfinished. Firmware 1.4 runs the compatible 1.3 application, not a native 1.4 port. Physical firmware 1.4 USB channel names remain open.

Future work: XPJ program/bank transfer retaining Arrange, streaming/memory, then MIDI/remap, Piano Roll, automation and Looper. These are plans, not r34 RC1 features.

The cover is an image_gen illustration. UI images are current-code renders with synthetic fixtures and substitute fonts, not device photos. [Gallery](docs/GALLERY-r34-rc1.md) · [Licences and credits](NOTICE.md)


**Installer 1.7.2:** immediate started/current-stage 1–5 status, backup/verification byte progress, current written file, elapsed time and activity indicator. Mutating controls are disabled while busy; successful installation ends with an explicit completion dialog. ZIP checking is asynchronous and does not itself install the mod.
