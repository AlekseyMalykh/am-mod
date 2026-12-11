> **r32e:** use the [current guide](USER_GUIDE-r32e.md). The older guide below is retained for reference; r32e instructions take precedence.

# Arrange guide — r32c

Arrange combines MIDI patterns and WAV regions on free timeline tracks. Tracks are not Mixer A–H assignments. Save a project backup before using older firmware/mods.

## Start a song

1. Stop transport in Song and press **Shift+B1**.
2. Choose a row with the fader and time with DATA. Press a sequence pad to insert immediately. New insertions are independent patterns; old linked clips keep their links. Instrument settings remain shared.
3. Play starts from the beginning; **Shift+Play** starts at the yellow cursor. With Loop enabled, both start at the loop window boundary.
4. Stop, then open a clip through Actions → Block → Open or Shift+DATA click. Back returns to Arrange.
5. Save the project with its WAVs. **Shift+B1** opens mixdown/stems export.

## Controls

| Control | Action |
|---|---|
| DATA / fader | Time / row in Blocks |
| Shift+DATA / Shift+fader | Horizontal zoom / row height |
| K1 / K2 / K3 | Row scroll / Grid / time scroll |
| Shift+K1 / K2 / K3 | Vertical zoom / Grid / horizontal zoom |
| Shift+Note Repeat | Blocks ↔ Tracks |
| DATA in Tracks | Select track without moving time |
| Click DATA on + Add track | Create track |
| B1 / B2 / B3 | Back / Follow / Actions |
| Shift+B1 / B2 / B3 | Export / Range / New block |
| Hold Note Repeat + DATA/fader | Move clips/group; release to apply |
| Shift+Erase | Duplicate: after originals, or new tracks below if occupied |
| Shift− / Shift+ | Undo / Redo |

Erase in Tracks deletes the whole track and clips immediately; Undo restores it. Deletion is blocked during recording. Mute follows Blocks/Tracks focus. Grey notes and PM identify muted pad rows. After confirming Range, normal DATA click selects another item or clears the group on empty space; Shift-click is additive. Actions → Block → Colour changes MIDI pattern/group colours with swatches. Shared library entries share edits/colour; audio has no custom colour yet.

Loop uses Range or explicit selection, otherwise first-to-last clip, rounded to bars. The block editor loops its clip. Stop before opening another block. Mixer remains available through Knob FX during playback; B1 Exit returns. Live mute, moves and region edits update after preparation, without restart; rebuilding is deferred while recording.

## Record Synth MIDI and audio

Seq Rec opens/arms Arrange Recorder. Enable Synth MIDI and desired Mic/Rear/USB audio; choose Rear Stereo or split L/R. Shift+B2 Routing controls separate destinations; selected rows are defaults, free tails can be reused, collisions move to free tracks. B2 opens settings/count-in. Play starts the take; Seq Rec during playback punches in. Stop/Seq Rec ends it. B3 minimizes; B3 Recorder returns; Shift+B3 still adds a new block. Wait for WAV saving. MIDI plus audio clips are one undo step; cancelled count-in creates nothing.

Sample/Seq has its own Auto/Button recorder and pad/group/To Seq workflow. Finish an active Arrange take before starting that recorder. Physical-input Monitor and Input Config share Off/Auto/On; Synth monitoring is separate. Monitor Off does not disable an armed physical recording source.

## Piano Roll and audio

Synth parts open as melodies near their notes; pad patterns retain pad rows. Seq Rec enables local cursor Write. Note Repeat moves notes, Shift+Erase copies/pastes, B2 handles ranges/rows. 16 Levels exposes musical layout/transposition controls on a turquoise K panel. Shift+Play uses the yellow cursor, subject to the Arrange Loop rule above.

Audio is an independent WAV region through Mixer FX, without source-pad FX duplication. Trim/Chop/compatible Join and export do not create another sample on another pad. Keep source WAVs with the project. Decoded audio is limited to 256 MiB without streaming. Other limits: 32 tracks/library patterns, 512 clips, 128-bar native transport. Overdub/replacement, independent Synth instances and full automation are future work.

[Full illustrated/control guide (Russian)](ARRANGE_GUIDE.ru.md) · [Release notes](RELEASE_NOTES-r32c.md) · [Roadmap](ROADMAP.md)
