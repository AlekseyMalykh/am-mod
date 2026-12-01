# Arrange guide (r32a, beta)

Arrange builds a song on a timeline. Rows are free lanes (not Mixer tracks); you place **blocks** on them, and all rows play together. A block is a window into one of two sources:

- **Seq block**: a live view of a stock sequence. It always plays the sequence's current version, so a re-recorded sequence sounds in Arrange at once. Editing a Seq block edits the sequence itself.
- **Pattern**: your own copy. It is built from sequence events, lives in the project, and does not change when the source sequence is re-recorded. Use patterns for variations.

The arrangement is saved inside the project. Stock firmware and older Am MOD versions do not know these fields and may drop them when they save the same project, so keep a separate copy of projects you arrange.

![Arrange](media/r32/arrange-r32.png)

*Pictures come from the production painter in a QEMU fixture with a substitute font; the content is test data, not a hardware photo.*

## Open and leave

| Action | Result |
|---|---|
| Song screen, transport stopped: **Shift+B1** | Opens Arrange |
| **B1** | Back: cancels an edit, closes a menu, clears the selection; on a clean screen returns to the sequential Song |
| **Shift+B1** | Export the arrangement through the stock Song Export menu (see *Export*) |

## Move around the timeline

| Control | Result |
|---|---|
| **DATA** | Move the cursor by the grid |
| **Shift+DATA** | Zoom in / out |
| **Stop + DATA** left / right | Jump to the start / to the end of the last block |
| **Fader** | Choose a row |
| **Shift+Fader** | Row height (3–6 rows on screen) |
| **K1 / K2 / K3** | Scroll rows / grid size (1/4 beat … 1 bar) / scroll time |
| **B2** | Follow on / off: the view follows the playhead |

The grid follows bar lines (beats when zoomed in) and scrolls with the blocks. The slim title row shows the playhead (or cursor) position and the tempo; the status line shows the length of the block under the cursor. Pattern blocks show their notes as small squares, audio blocks their waveform.

## Add blocks

- **Tap a sequence pad** (the pad bank selects the sequence group): a live Seq block for that sequence is added at the cursor on the current row at once, without a confirmation window.
- **Shift+B3 New** on an empty place lists the sequences that have notes, plus *Empty pattern*. With **Shift+B2 Range** on, New creates an empty pattern as long as the range.
- **B3 Actions → Pattern → pattern from library** inserts a pattern you already have.

All blocks of one sequence share one entry of the pattern library (32 patterns per project); entries that no block uses are removed when room is needed.

Seq 128 is the service slot Arrange plays from; do not use it for your own material.

## Select, edit, move

| Control | Result |
|---|---|
| **DATA click** | Select / deselect the block under the cursor |
| Hold **DATA** + turn / move the fader | Draw a range across rows; on release every block inside is selected (one rectangle frame) |
| **Mute** | Mute the selected blocks (or the block under the cursor); press again to unmute. Muted blocks are grey and silent |
| Hold **Note Repeat** + DATA / fader | Move the block or the whole selection (the blocks are drawn at their new place); release applies |
| **Erase** | Delete the block or the selection |
| **Shift+Erase** | Copy the block (or the selection) right after itself |
| **Chop** | Cut the block at the cursor |
| **Shift+ − / +** | Undo / Redo |

Blocks use the colour of their sequence; patterns get a palette colour. Names are centred in the block.

## Actions (B3)

The groups **Pattern**, **Block**, **Track** and **Song** are folders: press a folder to open it, press it again to close it; open folders are remembered. Turn DATA or move the fader, then click or press B3.

- **Add:** current sequence · empty pattern · pattern from library
- **Block:** open in Piano Roll · rename pattern · copy · paste at cursor · move selection here · extend one cycle · trim end to cursor · join next block · make variation · delete
- **Track:** add · rename · mute · solo · delete (asks for confirmation)
- **Song:** +4 bars · −4 bars · render to current sequence

## Rename patterns and tracks

*Block: rename pattern* and *Track: rename* use the Mod text input, as in the browser and the Mixer: pads type letters (tap again for the next letter, Shift for capitals), DATA moves the cursor, Erase or B2 deletes, **K1** switches between pad and encoder input (shown top right), **B3** saves, **B1** cancels. The pads light with their letters. Renaming a Seq block renames the block's pattern label only; the stock sequence keeps its own name.

## Play

| Control | Result |
|---|---|
| **Play** | Play the arrangement from the start |
| **Shift+Play** | Play from the cursor |
| **Stop** | Stop |
| **Loop** (lit when on) | Loop the range, the selection, the block under the cursor, or the whole song, rounded to bars. Takes effect from the next Play |

A white playhead follows the song and the view scrolls with it. Playback stops at the end of the last block. Edits made while the song plays (moving, copying, deleting blocks, editing a Seq block) are rendered again and heard without stopping.

**Play** while playing restarts from the start, **Shift+Play** from the cursor. **Stop, Stop**: the second Stop silences everything (stock Stop).

**Knob FX** opens the Mixer while the song plays; **B1 (Exit)** returns to Arrange without stopping.

## Record audio into Arrange (beta)

Open the recorder with **Seq Rec** (armed) or **Sample Record** (not armed). The window lists the sources (Synth, Mic / Rear / USB as set in the Mixer) and their target rows.

| Control | Result |
|---|---|
| **Seq Rec** | Arm / disarm; the Seq Rec light blinks while armed |
| **Play** / **Shift+Play** | Start playback and the take from the start / from the cursor |
| **Stop** or **Seq Rec** during a take | End the take; playback goes on |
| **Seq Rec** while playing | Punch in: a new take from the current position |
| **B1** / **B2** / **B3** | Back to the timeline (playback continues) / recorder settings / minimize (meters on the recorded rows and a growing clip) |

Takes become **audio blocks** where they were recorded; a take that would overlap a block goes to a new row. Audio blocks show their waveform; you can trim them (In point and length), cut them with **Chop**, join neighbouring pieces of one take and start playback inside them with Shift+Play. If a recorded pad's sound was deleted, its block is skipped with *Missing audio*; Undo or reloading the WAV brings it back. Recording ends at the end of the song.

## Edit a block in the Piano Roll

Open a block with **Shift+DATA click** or *Block: open in Piano Roll*. The Piano Roll opens on top of Arrange (B1 returns). The header shows the block's position in the song (for example `3.1-5.1`), the ruler counts song bars, and each row shows its pad and the beginning of the sample name.

| Control | Result |
|---|---|
| Play / Shift+Play / Stop | Same as on the timeline; the playhead runs inside the block |
| **Shift+B2** | Follow on / off |
| **Loop** | Loop this block (separate from the timeline loop) |
| **Seq Record** | Toggle local Write. With Write on, each pad press adds a note at the cursor with its velocity and a Grid-long gate; the cursor stays put. This does not arm native real-time recording |
| **Pad** | Write off: go to that row (audition in the sequence editor). **B3 New** inserts on an empty cell; DATA click selects |
| **Shift+pad** | Toggle the nearby note in the selection |
| Hold **B2** + pads | Select whole rows; several rows can be selected. Tap B2 to start/end a range |
| Hold **B2** + pads, then **B3** | Separate: move the selected rows into their own pattern |
| **Shift+Erase** | Copy and deselect the selection; with nothing selected, paste at the cursor. The clipboard is kept when you open another block, so you can copy from a sequence into a pattern |
| **Erase** | Delete the selection on release; Erase + pad clears that row |
| Hold **Note Repeat** + DATA / fader | Move the selected events; release applies |
| **Shift+ − / +** | Undo / Redo (a Seq block uses the stock sequence history) |
| Stop + DATA | Jump to the start / end of the block |

A block cannot be opened while the song plays, but you can start playback from an open block; your edits there are rendered again and heard while it plays.

## Export

**Shift+B1** in Arrange renders the arrangement into Seq 128, sets the Song to that single step and opens the stock **Song Export** menu (mixdown, stems). Your own Song steps are restored when the export flow ends. The Export menu opened from Arrange does not offer Arrange again.

## Limits in r32

- Recording ends at the end of the song; no named song sections; very long songs (more than 128 bars) are not supported yet; MIDI recording into patterns and MIDI file import are planned.
- Trimmed or partly played audio blocks are prepared on free pads (`Arrange-…` samples) and use project memory; they are not cleaned up automatically yet.
- A block cannot be opened while the song plays.
- While Arrange plays, leaving it can leave Step Edit on service Seq 128. Edits there do not update Arrange and can be lost on the next render. Stop Arrange before editing; r32b restores the ordinary sequence after Stop. See [r32b notes](RELEASE_NOTES-r32b.md).

[Release notes](RELEASE_NOTES-r32.md) · [Known limitations](KNOWN_ISSUES.md) · [README](../README.md)
