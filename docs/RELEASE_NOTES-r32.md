# Am MOD r32 — release notes

**English** · [Русский](RELEASE_NOTES-r32.ru.md) · [Español](RELEASE_NOTES-r32.es.md)

For **Akai MPC Sample stock firmware 1.3.0.12**. Continues r31a; the installed firmware is never rewritten. **Arrange and recording into Arrange are beta features**: back up your projects before you arrange or record into them.

![Arrange in r32](media/r32/arrange-r32.png)

## r32a — fix for the pattern library limit

- **Fixed:** adding a sequence to Arrange could fail with *Pattern library limit* in projects that had been used for a while. Every tap of a sequence pad took a new slot of the 32-pattern library, and deleting the block did not free it. Now all blocks of one sequence share one library entry, and entries that no block uses (and unused empty patterns) are removed automatically when room is needed. Existing projects are repaired the next time you add a block.
- Clearer messages when Arrange is really full: *Pattern library full (32)*, *Arrange: 32 rows max*, *Arrange: 512 blocks max*.
- Boot screen and About show r32a.

## In short

- **Several inputs at once.** The Synth and the external inputs (Mic, Rear, USB) are now separate sources with their own level, pan, monitor, effects and output. Sample Record can record them together.
- **Record audio straight into Arrange.** Takes become audio blocks on the timeline, with a waveform you can see. Arm with Seq Rec, start with Play, punch in and out while the song keeps playing.
- **Mixer while the song plays.** Open the Mixer from a playing Song or Arrange and go back with B1 without stopping.
- **A tidier Arrange:** pattern blocks show their notes, the Actions menu is grouped into folders, new button layout, Mute for blocks, a slim title row with the playhead position and the tempo.
- **Optional FX add-ons** can be loaded from the card (`AmMod/Addons/`). The built-in HS effects are no longer part of Am MOD.

## Inputs and the Mixer

- **Independent sources.** The Synth and the selected external input (Mic, Rear or USB) each have their own page in the Mixer: level, pan or balance, mute, monitor and input meters. Rear can run as one **Stereo** pair or as two separate mono inputs (**Split**).
- **Source effects and routing.** Every source has its own FX chain and its own output: Master or one of the tracks A–H. Several sources can share a track. The settings are saved with the project.
- **16 Levels on the Synth page** opens the synth with its keyboard on the pads.
- **Mixer during playback.** Knob FX opens the Mixer while Song or Arrange plays, and **B1 (now labelled Exit)** returns to the Song / Arrange screen without stopping the music.
- **Add Effect list:** the K3 filter stays where you left it when you reopen the list or press the slot pad again.

## Sample Record with several sources

- One Start / Stop records all armed sources at once: either a separate WAV per pad, or one mix into a single pad.
- Each source can be recorded **Dry**, after its own **Source FX**, or after the full **Track FX**.
- **B2 To Seq** still places the take into the sequence.
- Settings: click DATA to edit a row, turn to change, click again to save.

## Recording into Arrange (beta)

Open the recorder in Arrange with **Seq Rec** (armed, ready to record) or **Sample Record** (not armed). The window shows the sources and target tracks.

| Control | Result |
|---|---|
| **Seq Rec** | Arm / disarm. The Seq Rec light blinks while armed |
| **Play** / **Shift+Play** | Start playback and recording from the start / from the cursor |
| **Stop** or **Seq Rec** during a take | End the take; playback goes on |
| **Seq Rec** while playing | Punch in: record a new piece from the current position |
| **Stop**, **Stop** | Stop playback; the second Stop silences everything |
| **B1** | Back to the Arrange timeline (playback continues) |
| **B2** | Recorder settings |
| **B3** | Minimize: keep recording with the normal Arrange view, meters on the recorded rows and a growing clip |

- Takes become **audio blocks** at the position where they were recorded. If a take would overlap a block on its row, it goes to a new row.
- Audio blocks show their **waveform**. You can trim them (In point and length), cut them with **Chop**, join neighbouring pieces of the same take, and start playback inside a block with Shift+Play.
- If the sound of a recorded pad was deleted, its block is skipped during playback with a warning (*Missing audio*). Bring the sound back with Undo or by loading the original WAV into that pad.
- Recording ends at the end of the song.

## Arrange

- **New button layout.** **B2** Follow on / off (the view follows the playhead), **B3** Actions. With Shift: **Shift+B1** Export, **Shift+B2** Range, **Shift+B3** New block. Open a block with **Shift+DATA**, edit its position and length by holding **Note Repeat**.
- **Grouped Actions.** Pattern, Block, Track and Song are folders: press a folder to open it, press it again to close it. The open folders are remembered.
- **Mute** mutes the selected blocks, or the block under the cursor. Press it again to unmute. Muted blocks are grey and silent.
- **Pattern blocks show their notes** as small squares, one row per pad. Audio blocks show their waveform.
- **A sequence pad adds its block at once**, without a confirmation window.
- **Empty pattern** fills the free space up to the next block on the row. On an occupied place Arrange says so instead of failing.
- **Play while playing** restarts from the start, **Shift+Play** from the cursor.
- **Slim title row** with the playhead (or cursor) position and the tempo; the freed space goes to the rows.
- **Renaming:** Shift+Erase clears the whole name; when you pick a letter with DATA, the pads switch to the matching keypad (capitals, small letters or digits).

## FX add-ons and the HS effects

- Am MOD can load **optional effect add-ons** from the card: `AmMod/Addons/<name>/addon.so`. They appear in the Add Effect list next to the built-in effects. Without that folder nothing changes. The format is described in `SOURCE/sd-mod-session/src/am_fx_addon.h`.
- **The built-in HS Saturator, HS Bass Focus and HS Heat are no longer part of Am MOD.** Projects that use them still open; those slots pass the sound through unchanged. Henry Skillz's effects are distributed separately by their author.

## Fixes

- Recording in Arrange could not be stopped, and the end of a take stopped the whole song.
- Sample Record followed by Stop in Arrange threw you out to the Sample screen.
- Play and Shift+Play did nothing while the song was playing; the second Stop did not silence the sounds.
- At the end of the song Arrange now stops the same way as the Stop button: your Song steps are restored only after the transport has stopped.
- Arrange Record left open behind the Mixer kept the buttons B1–B3, DATA, Seq Rec, the knobs and the fader, so the Sample screen stopped responding.
- Pressing the free FX slot pad reset the Add Effect filter; HS Saturator showed twice when the HS add-on was installed.
- 16 Levels did nothing on the Synth page of the Mixer.
- An empty pattern at the cursor failed with *Invalid pattern operation* when it ran into the next block.
- Shift+B3 on a minimized recorder opened the recorder instead of Actions.
- From Input Test 5d–5f: a crash after a recording was saved into Arrange (stock Undo read missing type information), the Power dialog did not take the buttons while a mod window was open, and recording did not start after the sound of a recorded pad had been deleted.

## Status

Tested in the QEMU MPC Sample lab (ARM, stock 1.3.0.12 application): recording, punch-in, restart, double Stop, the Mixer during playback, the new Arrange buttons, Mute, grouped Actions, renaming and the FX add-on loader. The recording features were also used on a physical MPC in the Input Test builds up to 5f. **The final r32 package has not been checked on a physical MPC yet.** The waveform of real recordings (the lab microphone is silent) and the pad colours of the text input need a device check.

## Limits

- Recording ends at the end of the song; songs longer than 128 bars are not supported yet.
- Trimmed or partly played audio blocks are prepared on free pads (they appear as `Arrange-…` samples) and take project memory; they are not cleaned up automatically yet.
- A block cannot be opened while the song plays.
- Seq 128 is Arrange's service slot.
- Stock firmware and older Am MOD versions may drop Arrange data when they re-save a project.

[Arrange guide](ARRANGE_GUIDE.md) · [Known limitations](KNOWN_ISSUES.md) · [Installation](INSTALL.md) · [Changelog](../CHANGELOG.md)
