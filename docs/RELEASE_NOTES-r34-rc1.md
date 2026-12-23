# Am MOD r34 RC1

A consolidated release candidate based on ArrangeAudio5, with separate packages for firmware **1.3.0.12** and **1.4.0.8 Legacy**. Published as a pre-release. Hardware acceptance is pending, so this is not yet labelled a stable final release.

Includes independent Arrange playback/export without a service Seq128; pad/Synth and batch Freeze; portable ProjectData audio; Start/End, fades, gain, pitch/warp, reverse and normalization; overlap lanes and picker; crossfades; consolidation of different WAVs with gaps and one Undo/Redo; block-to-sample and empty-pad assignment. Existing Mixer/FX, VST2/CLAP hosting, instrument bindings, MPC Mix and Screen Mirror are retained. Installer 1.7.1 preserves separate SampleBoot release folders.

## Installation and launch methods

The universal `am-mod-r34-rc1_1.3.zip` / `am-mod-r34-rc1_1.4.zip`, used with installer 1.7.1, supports **plain SD autorun, SampleBoot, D.S.B Boot and mpc-boot-thingy**. It detects and preserves the existing menu and other modules, backing up replaced files. Destinations are a separate versioned module for SampleBoot, `autorun/os/AM-Mod` for D.S.B, `autorun/apps/am-mod` for boot-thingy, and `autorun/` for plain cards. Do not manually overwrite another loader's root autorun tree with the universal ZIP.

The additional `sampleboot-…zip` is only for SampleBoot. D.S.B and other supported methods use the universal ZIP through the installer. Software install tests cover all four layouts in disposable folders; physical startup acceptance for those menus remains pending.

## External plugins from SampleMods

**Am MOD hosts compatible external effects and instruments from [SampleMods](https://samplemods.com/)**, including its [Knob FX](https://samplemods.com/knob-fx/) and [Plugins](https://samplemods.com/plugin/) sections, through an **ARM64 VST2/CLAP host** on both supported firmware targets. Copy the complete compatible MPC/ARM64 plugin folder, including metadata/resources/libraries, into **`SD:/VST2 Plugins/`**, restart the mod and allow scanning to finish. Effects appear in Mixer FX; instruments are selected through Synth. B3 Params/Skin in FX, or Shift+B3 in Synth, switches supported author UI and full parameters; K1–K3/Shift and parameter banks follow supported metadata. Keep the same compatible plugin files when reopening saved projects.

Current software fixtures cover Minicosm, Rodent Drive, Sinewz, Tape 90 and Cortex Filter; baseline instrument integration also covers MoonBass. This is not a claim of compatibility with the entire SampleMods catalogue, every new version, desktop plugins or MIDI FX. Download separately from the authors. See [Rodent Drive installation](https://samplemods.com/knob-fx/rodentdrive/) and the [mod OS plugin SDK](https://samplemods.com/dev/sample-plugin-sdk/).

## Loop + pads: external-plugin buttons

In an open external effect or instrument editor, **hold Loop** to show a labelled **4×4 action map** with current values. Press a pad while holding Loop; turn **DATA** for additional pages and release Loop to return. Pads 1–4 form the bottom row and 13–16 the top row.

An On/Off action toggles on a pad press. For a choice list, a pad selects the next option and **Shift+pad** the previous one. Trigger actions fire once per press. Hold actions last until the pad or Loop is released; changing pages or closing the editor also ends a held action. Grey actions show why they are currently unavailable.

The verified Minicosm version exposes 25 actions over two pages, including Engage, Hold, Tap, Host Sync and Phrase Looper controls. Enable Phrase Looper before using its commands; Burst recording uses a held pad. MoonBass exposes its declared binary switches. Mapping depends on the plugin's metadata/version; without mapped buttons the editor reports `No mapped plugin buttons`.

This map controls buttons and discrete actions. Continuous parameters remain on **K1–K3 / Shift** and the editor's DATA page/bank controls. Release Loop before playing notes from pads or selecting Mixer tracks.

## Synths and Arrange instruments

The release includes **AM Synth** and compatible external **ARM64 VST2/CLAP instruments** from SampleMods. AM Synth includes two oscillators, Sub/Noise, filter/envelopes, LFO, Unison/Detune/Spread, Glide and velocity settings, with parameter pages and signal visualization.

- On the **Synth** screen, press **Shift+DATA**, select AM Synth or an external instrument, then confirm with **DATA**. This selects the current Arrange instrument, or the input instrument when editing input Synth.
- Play with Keys/pads, Key setup / 16 Levels or supported MIDI input. **B3** on Synth is **Hold note**. For an external instrument, **Shift+B3** switches author UI/full parameters; in the FX editor that switch is **B3 Params/Skin**. Hold **Loop** for mapped instrument buttons.
- Arrange tracks and MIDI blocks can use independent instrument instances with separate sound/state/routing; a block may have its own instrument assignment. Concurrency remains subject to instance, DSP and memory limits.
- Choose **Synth MIDI** to record editable notes or **Synth Audio** to capture audio. **Freeze** turns completed Synth MIDI parts into audio while retaining the original MIDI.
- Supported instrument assignments/states are saved with the project; retain compatible external plugin files. Unused definitions do not instantiate active DSP, and idle-synth sleep reduces background work; audible tails still consume resources. Monitor AUD/RAM/SV and Developer Info → Synth load at the densest passage.

Baseline software integration covers MoonBass and Melodee Sample Engines. This does not establish compatibility with the entire catalogue or later versions; MIDI FX and special SDK drum maps are not claimed complete.

## Monitor DSP load

**Watch DSP load when combining external plugins, multiple synths and long FX tails. Am MOD includes monitoring tools for this purpose.** In **Mod Settings → Diagnostics**, enable **Status bar** and open **Developer Info**. CPU is overall processor use; AUD is measured full audio-render load relative to its buffer budget; RAM is process memory. Low overall CPU does not establish audio-thread headroom. DV shows pad voices/short peak, while SV reflects Synth note/voice snapshots; external-plugin held notes are not its internal DSP polyphony.

Developer Info includes per-core resources, render/late counters, maximum wall/CPU render duration and available USB missing/gap counters. Threads and Synth load pages help locate expensive work; a thread's last observed core is not affinity. If AUD approaches the buffer budget, Late increases or audio breaks up, reduce heavy effects/polyphony, compare plugins with bypass, or Freeze completed parts to audio. Check the densest passage including FX tails. Counters aid diagnosis and do not rule out other causes of dropouts; retain logs and a reference WAV when reporting a problem.

The exact Audio5 functional source is frozen and rebuilt as r34-rc1 from 179 units without reused objects. Commands, dependencies, sources and test evidence are bundled. Read RELEASE_VERIFICATION.json for results and HARDWARE_ACCEPTANCE.md for physical release gates. Software/QEMU tests do not establish physical timing or audio reliability.

Limits: WAVs are decoded entirely within a 256 MiB Arrange budget; streaming is unfinished. Heavy-project OOM and audio interruptions are not globally resolved. Combine requires one row and matching Level/Pan/Out, all overlapping audio in the selected range, and an explicit row output. Common Mixer/master FX are not baked twice. Audio-to-pad only uses an empty pad. Save Project after changes. Physical firmware 1.4 USB channel names, long load, reconnect, cold boot and complete save/load acceptance remain open. Firmware 1.4 runs the compatible 1.3 application; this is not a native 1.4 port.

No Akai firmware/application, factory content, user projects or external plugin collection is distributed. Firmware 1.4 requires the owner's local verified 1.3 application, supplied through the installer. Keep the working module and project backups.

Future plans: XPJ program/bank transfer while retaining Arrange, streaming/memory work, followed by MIDI/remap, Piano Roll, automation and Looper. These are not included in this release.

MPC Mix/bridge: [orrpunk-art](https://github.com/orrpunk-art), [app and instructions](https://github.com/orrpunk-art/altstore). Henry Skillz: [hs-mpc-plugins](https://github.com/Holla-Back-Entertainment/hs-mpc-plugins). Original credits, licences and source notices are retained.


![Am MOD r34 RC1](media/r34-rc1/r34-rc1-cover.png)

Экраны: [Arrange: Chop и блоки](media/r34-rc1/arrange-timeline.png) · [Аудиоредактор](media/r34-rc1/audio-editor.png) · [Фейды](media/r34-rc1/audio-fades.png) · [Выбор наложения](media/r34-rc1/overlap-picker.png) · [Аудиоблок на пэд](media/r34-rc1/audio-to-pad.png) · [Микшер A–H](media/r34-rc1/mixer-overview.png)
