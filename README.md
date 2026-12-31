# Am MOD r35c-fix3

Akai MPC Sample · [English](README.md) · [Русский](README.ru.md) · [Español](README.es.md)

[Download r35c-fix3 for FW 1.4.0.8 Legacy](https://github.com/AlekseyMalykh/am-mod/releases/download/r35c-fix3/am-mod-r35c-fix3_1.4.zip) · [SampleBoot ZIP](https://github.com/AlekseyMalykh/am-mod/releases/download/r35c-fix3/sampleboot-r35c-fix3_1.4.zip) · [Windows installer](https://github.com/AlekseyMalykh/am-mod/releases/download/r35c-fix3/MPC-Sample-Mod-Installer.exe) · [Release notes](https://github.com/AlekseyMalykh/am-mod/releases/tag/r35c-fix3)

Use your own local Akai 1.3.0.12 application for Legacy mode. Back up your projects first. Software tests passed. Physical boot and sustained load on MPC are pending. For firmware 1.3.0.12 use [r34c](https://github.com/AlekseyMalykh/am-mod/releases/tag/r34c).

[AM Grain 0.4.0](https://github.com/AlekseyMalykh/am-mod/releases/download/r35c-fix3/AM-Grain-0.4.0-mpc-arm64.zip) · [AM Grain RU / EN](docs/AM-Grain-INSTALL.md) · [Практикум r35c-fix3](docs/PRACTICE.ru.md) · [PDF r35a](https://github.com/AlekseyMalykh/am-mod/releases/tag/r35a)

In **Steps and Events**, press **Shift + Knob FX** for Am MOD quick controls. B1 closes the panel. Knob FX alone opens Piano Roll.

- **Note Length** uses a 4×4 grid with one cell per Grid step. Select a note, press B3 in Steps or Shift+B3 in Events, then open Note Length. Turn K3 or DATA. Partial steps and pages up to 64 steps are visible.
- **Steps → 16 Levels** retains Write status. Audition with Write off, press Seq Rec to write or Sample Record to toggle. Erase removes one note at the cursor. Hold Erase and tap a pitch for chords. The grid shows tuned note names when Orig Note is known.
- **AM Grain 0.4.0** installs separately. Keep older folders for existing projects. Hold Loop in the plugin editor for five pad switches.

## Effects and screens

Software renders of the r35b effects and tuner.

Graphic EQ | Tape Delay | Amp Sim
:---:|:---:|:---:
![Graphic EQ](docs/media/r35b/eq.png) | ![Tape Delay](docs/media/r35b/tape-delay.png) | ![Amp Sim](docs/media/r35b/amp.png)

OptoCat Comp | Radio | Drum Color
:---:|:---:|:---:
![OptoCat Comp](docs/media/r35b/opto.png) | ![Radio](docs/media/r35b/radio.png) | ![Drum Color](docs/media/r35b/drum.png)

Arrange | WAV | Mixer
:---:|:---:|:---:
![Arrange](docs/media/r34-rc1/arrange-timeline.png) | ![WAV](docs/media/r34-rc1/audio-editor.png) | ![Mixer](docs/media/r34-rc1/mixer-overview.png)

Synth | Note | Key
:---:|:---:|:---:
![Synth](docs/media/r34b/synth-k-panel.png) | ![Note](docs/media/r35b/note.png) | ![Key](docs/media/r35b/key.png)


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

Play through Keys/16 Levels or MIDI. **B3 is Hold note**; **Shift+B3 switches external-instrument UI/parameters**. Record **Synth MIDI** or **Synth Audio**, or Freeze a completed MIDI part while retaining its source. Supported instrument assignments/states are saved with the project. [Synth controls](docs/RELEASE_NOTES-r34-rc3.md#synths-and-arrange-instruments)

## External plugins from SampleMods

Compatible **ARM64 VST2/CLAP effects and instruments** from **[SampleMods](https://samplemods.com/)** are supported: [Knob FX](https://samplemods.com/knob-fx/) and [Plugins](https://samplemods.com/plugin/). Copy complete MPC/ARM64 plugin folders with resources into **`SD:/VST2 Plugins/`**, restart and allow scanning. Effects appear in Mixer FX; instruments in Synth. **B3 Params/Skin** switches views in FX, **Shift+B3** in Synth.

**Hold Loop** in the external-plugin editor to reveal a labelled **4×4 action map**. Press a pad while holding Loop; **DATA** changes pages, **Shift+pad** chooses the previous option. Release Loop to return and end held commands. Continuous controls stay on **K1–K3/Shift**. Release Loop before playing notes from pads.

Verified versions include Minicosm, Rodent Drive, Sinewz, Tape 90 and Cortex Filter; baseline instrument integration covers MoonBass and Melodee Sample Engines. Minicosm exposes 25 actions across two pages, including Hold/Tap/Phrase Looper. Mapping depends on plugin metadata/version. This does not promise the whole catalogue, future versions, desktop VST/VST3 or MIDI FX. Download plugins separately from their authors. [Plugin controls](docs/RELEASE_NOTES-r34-rc3.md#loop--pads-external-plugin-buttons)

## Monitor DSP and memory

Watch load with multiple synths/heavy FX. **Mod Settings в†’ Diagnostics в†’ Status bar / Developer Info** provides **CPU/AUD/RAM**, **DV/SV** voices, **Full render/Full late**, max wall/CPU render timing, **Threads** and **Synth load**. Overall CPU does not establish audio-thread headroom; external-plugin SV is not its internal polyphony.

If AUD approaches the buffer budget, Late increases or audio breaks up, reduce workload, compare FX with bypass or Freeze completed parts. Check the densest passage including FX tails. Monitoring aids diagnosis; all historical OOM/dropout causes are not declared resolved.

## Mixer, effects and MPC Mix

A–H/Master, routing, sends, four FX slots, built-in effects and permitted Henry Skillz effects. Open the mixer with **Knob FX**.

![Current Mixer painter, synthetic signal](docs/media/r34-rc1/mixer-overview.png)

**Special thanks to [orrpunk-art](https://github.com/orrpunk-art) for MPC Mix, the bridge and permission to include them. [MPC Mix app, AltStore and guide](https://github.com/orrpunk-art/altstore).** Select USB Stereo and enable MPC Mix in Mod Settings в†’ Quick, then restart. USB18 and MPC Mix are separate, mutually exclusive profiles. Credits and the author's link remain in Settings в†’ About. Thanks to [Henry Skillz](https://github.com/Holla-Back-Entertainment/hs-mpc-plugins) for the effects and permission to bundle them.

## Boot menus and installation

Installer 1.7.2 with the universal ZIP supports **plain SD autorun, SampleBoot, D.S.B Boot and mpc-boot-thingy**, preserving the menu and other modules and backing up replaced files. SampleBoot gets a separate release folder. The additional SampleBoot ZIP is only for that menu. Do not manually overwrite another loader's root with the universal ZIP. [Installation](docs/INSTALL.ru.md)

## Verification, limits and plans

[r35c-fix3 · QEMU / ARM](docs/RELEASE_NOTES-r35c-fix3.md) · [Build](docs/release/r35c-fix3/BUILD.md)

Audio is decoded entirely within a 256 MiB Arrange budget; streaming is unfinished. Firmware 1.4 runs the compatible 1.3 application, not a native 1.4 port. Physical firmware 1.4 USB channel names remain open.

Future work: streaming/memory, full on-device XPJ import validation, MIDI/remap, Piano Roll, automation and Looper.

The cover is an image_gen illustration. UI images are current-code renders with synthetic fixtures and substitute fonts, not device photos. [Gallery](#effects-and-screens) · [Licences and credits](NOTICE.md)


**Installer 1.7.2:** immediate started/current-stage 1–5 status, backup/verification byte progress, current written file, elapsed time and activity indicator. Mutating controls are disabled while busy; successful installation ends with an explicit completion dialog. ZIP checking is asynchronous and does not itself install the mod.
