# Am MOD r32e1 user guide

Four new pedals (Tide, Orbit, Echo, Coil), Radio with Telephone/Walkie/Radio voices, project metronome level (default 80%) and Arrange recording on its own clock. New loop passes become audible after Stop and a new Play. [What changed and limits](RELEASE_NOTES-r32e1.md).

Firmware **1.3.0.12**. DATA means encoder turn/press; K1–K3 are knobs, B1–B3 follow screen labels. Hold Shift for Shift combinations. [Release notes and limits](RELEASE_NOTES-r32e1.md) · [Полная инструкция на русском](USER_GUIDE-r32e1.ru.md).

## Install

Back up projects and the card. Use the [installer](INSTALL.md) with the r32e1 ZIP, safely eject and restart the MPC. The running RAM application changes only after restart. Check Project → Mod Settings → About. Boot without the mod card, or select Stock in your bootloader, to return to stock firmware.

## Mixer and effects

Press **Knob FX**. Physical pads **1–8** select A–H, **9** Synth, **10/11** L/R inputs, **12** Master, **13–16** FX slots. Stereo inputs share a channel. Synth keyboard and sound assignment retain their own pad actions.

Select a channel, adjust its fader and the labelled K controls. B2 Route opens routing, B3 Solo solos the channel. In overview, Shift+B2 renames and Shift+B3 clears solos; on the Synth channel Shift+B2 opens Instrument. B1 returns or exits.

Select an FX slot, turn/press DATA to select/open an effect or the empty-slot catalogue. K1–K3 adjust labelled parameters; Shift accesses additional parameters, DATA selects pages where available. B1 FX List returns, B2 bypasses, B3 solos. In the chain list, **Shift+B2** bypasses the chain, **Shift+Erase** copies an effect and **Shift+B3** pastes. Erase removes in the applicable context.

Guitar pedals: AM Hush, Squeeze, Lift, Copper, Gravel, Wool. Other original processors: Dynamic EQ, Multiband Compressor, Space Verb, De-esser. All 16 Henry Skillz effects are bundled. Follow the active page's parameter labels.

## Steps, Events and Seq

| Control | Action |
|---|---|
| DATA | Circular time navigation |
| Stop+DATA left / right | Start / final step |
| Stop+Play | Audition without starting transport |
| Steps K1 | 1, 2, 4, 8, 16, 32, 64, 128 bars |
| Steps Shift+K1 | Exact 1…128 bars |
| Steps Seq Rec / Sample Record | Write add/select / Toggle add/remove |
| Seq Shift+K1 / Shift+K2 | Native fine Bars / time signature |
| Seq K3 / Shift+K3 | Swing / sequence colour with Am MOD lighting |

Chop insertion: select a sliced sound and an empty step → **Chop** or **16 Levels** → choose/audition a slice with pads → **B3 Apply**. Write may be Off. Cancel leaves no event. Levels reopens an existing Chop event if no Levels event is present.

Automatic stopped-cursor audition: **Project → Mod Settings → Step Edit → Step preview**, default Off. Manual Stop+Play works independently. The steady white frame marks selection; the fill retains the step colour. The green strip follows the stopped edit cursor.

Metronome level: **Project → Mod Settings → Quick → Metronome volume**, 0…100%; use K1 or press DATA to edit and turn it. Metronome mode and Count-in are separate settings. Standard pad lighting retains native colour-shortcut behaviour.

## Build an arrangement

1. Prepare sequences, then open stopped **Song → Shift+B1**.
2. Fader selects track; DATA selects time. A sequence pad immediately inserts an independent block; Pad Bank selects the sequence bank.
3. Shift+B3 New block includes Empty pattern. Actions → Pattern inserts existing library material.
4. Play starts at the beginning; Shift+Play starts at the yellow cursor. Stop stops. Knob FX opens the Mixer during playback.
5. Stop before opening a block: Actions → Block → Open or Shift+DATA press. B1 Back returns.
6. Save the project with its WAV files.

New sequence insertions and independent copies have separate events, while instrument settings may be shared. Insertions of the same library entry can share a pattern and colour. Old linked Seq blocks retain their link. Arrange rows are not Mixer A–H assignments.

## Edit and Loop

| Control | Action |
|---|---|
| DATA / fader in Blocks | Time / track |
| Shift+DATA / Shift+fader | Horizontal zoom / row height |
| Stop+DATA | Beginning / end of material |
| K1 / K2 / K3 | Track scroll / Grid / time scroll |
| Shift+K1 / Shift+K2 / Shift+K3 | Vertical zoom / Grid / horizontal zoom |
| Shift+Note Repeat | Blocks ↔ Tracks |
| DATA in Tracks | Select track; press + Add track to create |
| B1 / B2 / B3 | Back / Follow / Actions |
| Shift+B1 / Shift+B2 / Shift+B3 | Export / Range / New block |
| Hold Note Repeat + DATA/fader | Move block/group; release to apply |
| Shift+Erase / Shift− / Shift+ | Independent duplicate / Undo / Redo |

After Range, ordinary DATA press selects another block or clears selection on empty space; Shift+press changes additive selection. Mute affects blocks in Blocks, tracks in Tracks. **Erase in Tracks immediately deletes the track and its blocks**; Shift− undoes it. Recording restricts deletion. MIDI colour: Actions → Block → Colour; shared patterns share colour. Custom audio-region colour is unavailable.

Piano Roll: Seq Rec toggles local Write; Note Repeat with DATA/fader moves notes; Shift+Erase copies; B2 selects a range, B2 with pads selects rows. Read the active K panel, especially with 16 Levels open.

Loop uses Range, selected blocks or available material, rounded to bars; an open block constrains it. Play starts at the left edge. Shift+Play inside the window starts at the cursor for the first pass, then repeats the whole window. Outside the window it starts at the left edge. Global Stop stops Arrange; Seq/Sample Play hands transport to the selected normal sequence. Restart playback for material edits that have not taken effect.

## Tempo map

Stop and hold **Tempo** for about 350 ms. DATA selects a point; K1 position, K2 BPM, Shift+K2 fine BPM, K3 Step/Linear. The first point stays at zero. B3 adds at the cursor; Shift+B3 deletes except the first point. B2 takes source-block BPM or current sequence BPM if absent. B1 Cancel discards; releasing Tempo commits one Undo operation. Playback permits viewing only; short Tempo remains Tap Tempo.

WAV speed/pitch remain unchanged. Musical bounds can cut tails or leave silence. Variable-tempo export is unavailable.

## Record

Select a destination track, press **Seq Rec** to open/arm Arrange Recorder; Sample Record opens it unarmed. Choose MIDI/audio sources and **Shift+B2 Routing** destinations. Synth MIDI and supported audio inputs can record jointly; not every source combination supports simultaneous capture.

B2 opens settings including Count-in and record mode. For Loop use the appropriate Loop Overdub, Replace, One pass or Cycle mode shown in the recorder; a linear take with Loop on may be rejected. Play starts; Seq Rec during playback punches in. B3 minimizes, B3 Recorder restores. **Stop** finishes the take and stops transport; **Seq Rec** finishes it while playback continues. Wait for WAV saving before another take.

A joint take is one Undo operation. Cancelled Count-in creates nothing; empty MIDI does not discard captured audio. Collisions can move destinations to a free row. New recording source is independent of old block instruments. Full loop-mode device validation remains separate.

Sample/Seq retain their Auto/Button recorder, targets, groups and To Seq. Finish any active/saving Arrange take first. [Detailed sample recording guide (RU)](SAMPLE_RECORD_START.ru.md).

## Save, export and USB

Save with WAVs and retain a copy before stock/older-version use. Native K3 in Save/Export selects Internal/External. Arrange Shift+B1 opens mixdown/stems; use constant BPM. External monitoring alone is not recorded export material.

USB defaults to Stereo Master. Mod Settings → Quick → USB audio → Master + A–H, then restart, enables 18 channels. SD Card Access stops audio while sharing the card; eject safely on the computer before returning. [USB guide](USB_GUIDE.md). For reports include version, screen, reproduction steps and `Logs/` or the installer's diagnostic report.
