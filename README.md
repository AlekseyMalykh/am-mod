# Am MOD r32b

**Arrange, a mixer, a built-in synth, illustrated effects, Piano Roll and MIDI tools for Akai MPC Sample.**

**English** · [Русский](README.ru.md) · [Español](README.es.md) · [Download r32b](https://github.com/AlekseyMalykh/am-mod/releases/tag/r32b)

> **r32b — Arrange and recording into Arrange are beta features.** The arrangement is saved inside the project, and stock firmware or older Am MOD versions may drop it when they re-save that project. Back up your projects and card first, and please report problems.

Am MOD starts from an SD card on firmware **1.3.0.12**. The application runs in RAM; the installed firmware is not flashed. Start without the mod card to use stock firmware.

![Arrange r32: recording into Arrange, waveforms, pattern notes, grouped Actions, Mixer during playback](docs/media/r32/arrange-r32.png)


## Changes in r32b

Auto/Button Sample Record with independent pad groups, updated Input/Synth Mixer controls, shared Piano Roll gestures and cursor Write, Arrange Grid/knob panels and mode-transition fixes. [All changes and remaining limits](docs/RELEASE_NOTES-r32b.md).

**Known issue:** leaving a playing Arrange may expose service Seq 128 in Step Edit. Edits there do not update the song and can be overwritten. Stop Arrange before opening a block or choosing an ordinary sequence to edit.

## What is new in r32

- **Several inputs at once** — the Synth and the selected Mic / Rear / USB input are independent sources with their own Mixer pages (level, pan, mute, monitor, meters), FX chain and output (Master or A–H). Rear can be one Stereo pair or two mono inputs. **Sample Record** records several sources in one take (a WAV per pad or one mix), Dry, after Source FX or after Track FX.
- **Record audio into Arrange (beta)** — **Seq Rec** arms, **Play / Shift+Play** start the take, **Stop** or **Seq Rec** end it while the song keeps playing, **Seq Rec** while playing punches in. Takes become audio blocks with a visible **waveform**; trim, Chop and join them. B1 back, B2 settings, B3 minimize.
- **Mixer while the song plays** — Knob FX opens the Mixer during Song or Arrange playback; **B1 (Exit)** returns without stopping.
- **Tidier Arrange** — **B2** Follow, **B3** Actions, **Shift+B1** Export, **Shift+B2** Range, **Shift+B3** New; Actions grouped into folders that open and close; **Mute** mutes the selected blocks; pattern blocks show their notes; a sequence pad adds its block at once; Empty pattern fills the free gap; slim title row with position and tempo.
- **Optional FX add-ons** from `AmMod/Addons/` on the card. **The built-in HS effects are no longer included**; projects that used them still open, those slots pass the sound through.
- **Fixes:** recording in Arrange that could not be stopped, Sample Record + Stop leaving Arrange, Play / double Stop during playback, buttons stuck behind the Mixer, the Add Effect filter reset, 16 Levels on the Synth page, Empty pattern next to a block, a crash after saving a recording into Arrange. [All changes](docs/RELEASE_NOTES-r32.md).
- Carried over from r31a: Arrange with Seq blocks and patterns, Piano Roll inside a block, renaming, `Logs/` folder, power-button menu; Mixer with 8 tracks, Input and Master, five-module synth, Input ROUTE, MIDI tools, PGM/XPM import, Sample Swap, D.S.B, SampleBoot and mpc-boot-thingy support.

[Release notes](docs/RELEASE_NOTES-r32.md) · [Arrange guide](docs/ARRANGE_GUIDE.md) · [Installation](docs/INSTALL.md) · [User guide](docs/USER_GUIDE.md) · [Synth guide](docs/SYNTH_GUIDE.md) · [Boot menus](docs/BOOTLOADERS.md)

## Install and start

1. Back up your projects, samples and card settings.
2. Download `am-mod-r32a.zip` and `MPC-Sample-Mod-Installer.exe` from the release above. On macOS/Linux use the Python installer.
3. Connect the card through a reader or SD Card Access, select the ZIP and the card, then Install. The installer detects the boot layout (plain card, D.S.B, SampleBoot, mpc-boot-thingy); do not replace a boot menu's root `autorun` folder by hand.
4. Safely eject the drive, leave SD Card Access, and power the MPC off and on. On a boot-menu card choose **AM Mod**. The boot screen and **Project → Mod Settings → About** show the version.

Use exFAT and an ASCII volume label such as `MPC` without spaces. FAT32 remains experimental. The installer backs up `autorun/`; it does not back up your projects. [Detailed installation and recovery](docs/INSTALL.md).

## Find your way around

| Start here | Action |
|---|---|
| Song, transport stopped: **Shift+B1** | **Arrange**; B1 back, Shift+B1 export the arrangement |
| Arrange: tap a sequence pad | Add that sequence at the cursor at once |
| Arrange: hold **Note Repeat** + DATA / fader | Move the block or the selection |
| Arrange: **B3** / **B2** / **Mute** | Actions (folders Pattern / Block / Track / Song) / Follow / mute the selected blocks |
| Arrange: **Shift+B2** / **Shift+B3** | Range / New block |
| Arrange: **Seq Rec**, then **Play** | Record audio into the arrangement; Stop or Seq Rec ends the take, Seq Rec while playing punches in |
| Arrange: Play / **Shift+Play** / **Loop** | Play from the start / from the cursor / loop |
| Block Piano Roll: **Shift+pads**, **Shift+Erase** | Select rows / copy and paste |
| Knob FX | Mixer; pads 1–8 = A–H, 13 = Synth, 15 = Input, 16 = Master (also while Song or Arrange plays; **B1 Exit** returns) |
| Mixer pad 13, then Loop + pad / + − / DATA | Synth modules and pages |
| Shift+Sample (any screen) | Input ROUTE list |
| Mixer pads 9–12 | Four serial insert slots |
| FX: Shift+Erase / Shift+B2 / Shift+B3 | Copy / Paste / Chain Bypass |
| Piano Roll: hold DATA + encoder + fader | Select an area |
| Hold Stop, then Chop | Sample tuner |
| Step Edit → Events/Steps → Knob FX | Piano Roll; B1 returns |
| Shift+Pad8 → B2 Map / Log | MIDI Monitor and MIDI maps |
| Browser → Shift+B1 / Shift+B2 | Sample Swap / Programs import |
| Shift+Pad16 → Mod Settings → About | Mode, USB audio, palette, display, **Exit to bootloader** |
| Power button | B1 Cancel / B2 Bootloader / B3 Power off |

## Arrange in five steps

1. Record a few sequences as usual in Seq.
2. Open **Song → Shift+B1**. Choose a row with the fader, place the cursor with DATA, **tap a sequence pad** and confirm with B3. Repeat on other rows.
3. **Play** (or **Shift+Play** from the cursor). Turn on **Loop** to repeat a range, a selection or a block.
4. Open a block (**B3 Open**) to edit it in the Piano Roll. In a Seq block you edit the sequence itself; hold **B2 + pads, then B3** to separate rows into a pattern of their own for variations.
5. **Shift+B1** exports the arrangement through the stock Song Export (mixdown or stems). Save the project.

## Mixer and effects

![Mixer: overview, FX chain, sends, Input ROUTE and illustrated effects](docs/media/r31a/mixer-en.png)

Eight tracks A–H, Master and Input have four serial insert slots. Tracks have sends, the compressor has a sidechain key, and every effect has its own illustration that reacts to the signal. Amp Sim has additional guitar/bass voices; these are stock AIR Amp Sim presets, not measured amplifier captures. [Gallery](docs/FX_GALLERY.md) · [Knob reference](docs/FX_KNOB_LAYOUT.ru.md).

<table><tr><td><img src="docs/media/fx/tape-delay.gif" alt="Tape Delay illustration" width="100%"></td><td><img src="docs/media/fx/amp-models.gif" alt="Amp voices" width="100%"></td></tr><tr><td><img src="docs/media/fx/shimmer-reverb.gif" alt="Shimmer illustration" width="100%"></td><td><img src="docs/media/fx/vinyl.gif" alt="Vinyl illustration" width="100%"></td></tr></table>

The pictures are produced by the production painters with fixture data and a substitute font (`docs/media/r31a/build_images.py`); they are illustrations, not photos of a physical MPC.

USB defaults to Stereo Master. **Mod Settings → Quick → USB audio → Master + A–H**, then restart, enables **18 channels**: Master 1/2, A 3/4 through H 17/18. Disable DAW input monitoring if its playback is returned to the MPC, to avoid feedback. SD Card Access stops playback and audio while the card is shared. [USB guide](docs/USB_GUIDE.md).

## Boot menus

Am MOD can live on a plain card, under **D.S.B Boot** (`autorun/os/AM-Mod/`), **SampleBoot** (`autorun/mods/AM-Mod/`) or **mpc-boot-thingy**. **Exit to bootloader** (Mod Settings → About, or **B2** in the power-button dialog) saves a project copy and returns to the D.S.B or SampleBoot menu; with other loaders it starts stock firmware. [Boot menus and bootloader exit](docs/BOOTLOADERS.md).

## Logs and bug reports

The mod writes its journals to **`Logs/`** in its own folder: `autorun/Logs/` on a plain card, `autorun/mods/AM-Mod/Logs/` under SampleBoot, `autorun/os/AM-Mod/Logs/` under D.S.B. Each start overwrites the previous session. The installer's **Report a bug** collects them (and the older locations) into one ZIP. [Report a bug](docs/FEEDBACK.md).

## Status and plans

r32 was tested in the QEMU MPC Sample lab (ARM, stock 1.3.0.12 application): recording into Arrange, punch-in, the Mixer during playback, the new Arrange buttons, Mute, grouped Actions and the FX add-on loader. The input and recording features were used on a physical MPC in the Input Test builds; **the final r32 package still needs a device check**. Automated host/ARM/QEMU checks do not replace testing on a physical MPC.

Next for Arrange: named song sections, songs longer than 128 bars, MIDI recording into patterns, MIDI file import and cleanup of the prepared `Arrange-…` audio pads. SampQOL, D.S.B, SampleBoot and third-party FX add-ons are separate downloads and are not bundled here.

[Known limitations](docs/KNOWN_ISSUES.md) · [Report a bug](docs/FEEDBACK.md) · [Build](docs/BUILD.md) · [Changelog](CHANGELOG.md) · [Licence](LICENSE)

Unofficial project, unaffiliated with Akai/inMusic. Thanks to Leusha, Henry Skillz (D.S.B), the SampleBoot and Virtual MPC Sample authors and the community. Third-party components retain their own licences; see [NOTICE](NOTICE.md).
