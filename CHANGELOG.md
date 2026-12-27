# Changelog

## r34c — 2026-12-27

External VST2 and CLAP parameter readouts remain visible during knob edits and while processors are idle or busy. Author-provided labels and units return after audio adoption; pending values use numeric feedback. Sample Screen SDK and r34b features retained. [English](docs/RELEASE_NOTES-r34c.md) · [Русский](docs/RELEASE_NOTES-r34c.ru.md).

## r34b — 2026-12-27

Live Chords and arpeggiator, saved Sample slices in Arrange, explicit 16 Levels Tune → Chop entry, Host OPT2, program import and device workflow improvements. Two byte-identical builds, 22 regression groups, both firmware UIs and ten synthetic-card installations passed. Physical acceptance remains pending. [English](docs/RELEASE_NOTES-r34b.md) · [Русский](docs/RELEASE_NOTES-r34b.ru.md).

## Installer 1.7.2 — visible installation progress

Immediate operation status, stage and elapsed time, chunk-level backup/verification counters, pre-write file status, asynchronous ZIP checking, disabled controls while busy and explicit success/failure. Backup integrity and launcher-last writes retained. 54 tests on Windows/Linux and Tk integration on synthetic cards; 10 real-package install cases passed. Mod payloads unchanged.

## r34 RC1 — 2026-12-23

Consolidated ArrangeAudio5 release candidate for firmware1.3.0.12 and1.4.0.8 Legacy: independent Arrange/export, pad/Synth/batch Freeze, audio editing, overlap picker/crossfades, WAV consolidation, sample and empty-pad export; AM Synth and compatible SampleMods ARM64 VST2/CLAP instruments/effects, Loop+pad plugin actions, DSP monitoring. Installer1.7.1 supports plain autorun, SampleBoot, D.S.B and mpc-boot-thingy. Two clean179-unit builds are byte-identical; software checks passed; physical acceptance remains pending. Firmware-free downloads and direct links on the homepages. [English](docs/RELEASE_NOTES-r34-rc1.md) · [Русский](docs/RELEASE_NOTES-r34-rc1.ru.md).

## r33a_1.3 / r33a_1.4 — 2026-12-13

Dual firmware support (1.3.0.12 / 1.4.0.8 Legacy), integrated MPC Mix with prominent orrpunk-art credits, block/paste and B3 fixes, export menu ordering and deferred choices, naming cursor repaint and Input (K1) DATA/Pads footer. Firmware-free packages, installer 1.7.0 and clear boot-menu titles. Pre-release: latest cursor hardware acceptance remains pending. [English](docs/RELEASE_NOTES-r33a.md) · [Español](docs/RELEASE_NOTES-r33a.es.md) · [Русский](docs/RELEASE_NOTES-r33a.ru.md).

## r32e1 — 2026-12-11

Tide chorus, Orbit phaser, Echo delay, Coil spring reverb and Radio with three voices/illustrations. Project metronome volume defaults to 80% and survives project Save/Load. Supported Arrange MIDI/audio/Loop recording and Count-in use the independent timeline. Newly recorded passes still require Stop and a new Play; export and remaining limits are documented in the [release notes](docs/RELEASE_NOTES-r32e1.md).

## r32e — 2026-12-11

Arrange Step/Linear tempo maps, independent Pads/Synth/WAV playback and Loop Continue; six original Guitar pedals; stable Steps colours, cyclic navigation, Stop+DATA edges, Chop insertion with Write Off, stopped preview and cursor strip. Steps K1 power-of-two Bars / Shift+K1 exact Bars. Seq native Shift+K1 restored, colour moved to Shift+K3, metronome volume moved to Mod Settings and its live binding fixed. Recording/transport and FX shortcuts clarified.

Arrange remains beta; variable-tempo export and full recording/export independence are unfinished. [English](docs/RELEASE_NOTES-r32e.md) · [Русский](docs/RELEASE_NOTES-r32e.ru.md).

## r32c — 2026-12-02

Independent new MIDI clips; Synth melody editing; joint MIDI/audio capture; direct WAV region playback and export; live mute/move/trim; Tracks focus and Add track; duplicate collision fallback; colour swatches; cursor Shift+Play; recorder context and microphone monitoring fixes; 16 Levels K panel; Caps Lock; four Am MOD DSP effects and 16 permitted Henry Skillz FX with distinct displays.

Full scope, software validation and remaining hardware checks: [English](docs/RELEASE_NOTES-r32c.md) · [Русский](docs/RELEASE_NOTES-r32c.ru.md) · [Español](docs/RELEASE_NOTES-r32c.es.md).

## r32b — Sample Record, source Mixer and shared Piano Roll controls

Consolidates Piano Tests 1–5 on r32a. [Release notes](docs/RELEASE_NOTES-r32b.md).

- Sample Record Auto/Button start, cleared targets on entry, independent recording groups, save/retake per pad, blinking recording pads and consistent Pad Bank resets.
- Input/Synth use the existing FX Chain panel, large L/R meters, K1 Balance/Pan, K2 Output, K3 Monitor and Erase+slot-pad FX removal.
- Shared Piano Roll gestures and cursor Write; Shift+pad nearest-note and B2+pad whole-row selection; Arrange K1–K3 panel and Grid-aligned drawing.
- Retained Arrange return without Stop, Mixer/Sample synth input ownership, hidden Recorder controls and ordinary sequence restoration after Stop.
- Known unresolved issue: leaving a playing Arrange can expose service Seq 128 to Step Edit; edits there do not update Arrange and can be overwritten. Playback/edit separation, coloured transport indication and independent background sequence recording remain planned.
- Rebuilt as r32b; source-matched Test 5 checks, fresh full ARM bootstrap and input-route checks. Final hardware verification pending.

## r32a — pattern library fix

- Fixed *Pattern library limit* when adding a sequence to Arrange: all blocks of one sequence now share one library entry; Seq entries and empty patterns that no block uses are pruned when the 32-pattern library is full (old projects are repaired on the next add). Clearer messages for a full library, 32 rows and 512 blocks. Host/ASan/ARM/UBSan store checks cover reuse, pruning, Undo and a real 32-entry project archive.

## r32 — several inputs, recording into Arrange (beta)

New on top of r31a. Details: [release notes](docs/RELEASE_NOTES-r32.md), [Arrange guide](docs/ARRANGE_GUIDE.md).

- **Inputs:** the Synth and the selected Mic / Rear / USB input are independent sources with their own Mixer pages (level, pan or balance, mute, monitor, meters); Rear Stereo or Split; per-source FX chain and output (Master or A–H), several sources per track, saved in the project. 16 Levels on the Synth page opens the synth keyboard.
- **Sample Record:** several sources in one take, a WAV per pad or one mix; Dry / Source FX / Track FX taps; B2 To Seq; Settings edited with DATA click → turn → click.
- **Recording into Arrange (beta):** Seq Rec arms (its light blinks), Play / Shift+Play start playback and the take, Stop or Seq Rec end the take while playback goes on, Seq Rec while playing punches in; B1 back to the timeline, B2 settings, B3 minimize (meters on the recorded rows, growing clip). Sample Record opens the recorder unarmed. Takes become audio blocks; a take that would overlap a block goes to a new row; trim, Chop, join and start inside an audio block; missing audio is skipped with a warning.
- **Arrange:** B2 Follow, B3 Actions, Shift+B1 Export, Shift+B2 Range, Shift+B3 New; Actions grouped into folders (Pattern / Block / Track / Song) that open and close; Mute mutes the selected blocks; pattern blocks show their notes, audio blocks their waveform; a sequence pad adds its block without confirmation; Empty pattern fills the free gap; Play / Shift+Play restart while playing, the second Stop goes to the stock Stop; slim title row with position and BPM; Shift+Erase clears a name, the text keypad follows the letter chosen with DATA.
- **Mixer during playback:** Knob FX opens the Mixer while Song or Arrange plays; B1 (now *Exit*) returns without stopping. The Add Effect filter is kept between openings.
- **FX add-ons:** optional effects loaded from `AmMod/Addons/<name>/addon.so` (ABI in `src/am_fx_addon.h`); a built-in effect with the same name as an add-on is hidden; add-ons may receive the shown knob page.
- **Removed:** the built-in HS Saturator, HS Bass Focus and HS Heat. Projects that use them load; those slots pass audio through.
- **Fixes:** recording in Arrange could not be stopped and ended the song; Sample Record + Stop left Arrange for Sample; Play / Shift+Play / double Stop during playback; Arrange Record kept buttons behind the Mixer; Add Effect filter reset; duplicate HS Saturator; 16 Levels on the Synth page; Empty pattern refused next to a block; Shift+B3 on the minimized recorder; crash after saving a recording into Arrange (Undo RTTI); Power dialog buttons while a mod window is open; recording after a recorded pad's sound was deleted. End of song stops like the Stop button.
- Boot screen and About show r32.

## r31a — Arrange (beta)

New on top of r30d-beta4. Details: [release notes](docs/RELEASE_NOTES-r31a.md), [Arrange guide](docs/ARRANGE_GUIDE.md).

- **Arrange (beta)** in the Song screen (Song → Shift+B1): free lanes, live Seq blocks and patterns; add a sequence from its pad; DATA-click and multi-row rectangle selection; Note Repeat + DATA / fader moves a block or a selection with a live preview; Erase / Shift+Erase delete / copy; Chop; grouped Actions menu (Add / Block / Track / Song) with track delete and rename; Play / Stop through the stock Song transport, Shift+Play from the cursor, stop at the end of the last block; Loop button for range / selection / block / song (lit); edits while playing are re-rendered and heard; block colours from the sequence, centred names, bar grid that scrolls and zooms with the blocks, bar.beat cursor, Stop+DATA start / end; Shift+B1 exports the arrangement through the stock Song Export (mixdown, stems) and restores the Song steps.
- **Piano Roll in a block:** song bars and block range in the header, playhead and Shift+B2 Follow, sample names on the rows, Shift+pads row selection, Shift+Erase copy / paste with a clipboard kept between blocks, Erase on release, Note Repeat move, pad + click / B3 insert, Seq blocks edited in place with the stock Undo / Redo.
- **Rename** patterns and Arrange tracks with the Mod text input (pad letters lit, K1 Pads / Encoder indicator).
- **Logs/** subfolder for the mod journals (`MPC_CLONE_TRIAL.txt`, `MPC_MOD_EVENTS.txt`, `MPC_MOD_CONSOLE.txt`, `MPC_MOD_ENTRY.txt`, `MPC_CLONE_ALREADY_ATTEMPTED.txt`); old copies beside the mod files are removed at the first start. Installer 1.6.0 collects both locations.
- Mixer entry is refused while Song or Arrange plays on the Song screen (the stock SongScreen cannot be re-entered during playback).
- Power-button dialog: B1 Cancel, B2 Bootloader, B3 Power off, with a project copy saved first.
- Rear input: independent Rear L / R monitor, pan and level; Rear monitoring through the stock path to the Mixer Master; Sample Record Shift+B2 Routing removed.
- To Seq: exact start position, several waiting notes, no take before Play.
- Sequential Song repeats fixed in the native playback list.
- SD Card Access under SampleBoot: binding release / restore fixed.
- Sample Swap replacement target pinned; Screen Mirror streams more frames.
- Experimental Synth Keys recording (Mixer → Synth → 16 Levels → Shift+Seq Record).
- Boot screen and About show r31a. Documentation rewritten (EN / RU / ES) with new Arrange and Mixer pictures.

## r30d-beta4 — beta

Fixes on top of r30d-beta3:

- Card root kept tidy: the power report `MPC_POWER_AUDIT.txt` and the status markers (silent `.wav` names for the stock Sample Browser) now live in one folder, `AmMod/` (`AmMod/MPC_POWER_AUDIT.txt`, `AmMod/Status/`), instead of `MPC_POWER_AUDIT.txt` and `MPC_TRIAL_STATUS/` at the card root. The first start removes the old report and the old marker names (user files in the old folder are never touched).
- SampleBoot 1.0.3 or later no longer mounts card-root settings files such as `mpcqol.conf` into the mod's folder, so the `ROOT_FILES=""` workaround is only for older SampleBoot versions.
- Installer 1.5.1: the SampleBoot note is now a hint for older versions only; bug-report logs are also collected from the boot-menu folders (`autorun/mods/AM-Mod`, `autorun/os/AM-Mod`) and SampleBoot's `last-boot.log`.

## r30d-beta3 — beta

Fixes on top of r30d-beta2:

- SampleBoot support: Am MOD installs into `autorun/mods/AM-Mod/` (with `sampleboot.inplace`), starts from the SampleBoot menu, and **Exit to bootloader returns to the SampleBoot menu** (verified on a physical MPC). Installer 1.5.0 detects SampleBoot, warns when SampleBoot's `ROOT_FILES` would mount a writable card-root file such as `mpcqol.conf` into `mods/` (Am MOD's sandbox check refuses to start then), and never edits SampleBoot's files.
- Boot menu art: `sampleboot.png` + `sampleboot.txt` for SampleBoot and `dsb-record.png` for D.S.B (the Am MOD logo), installed with the mod.
- D.S.B behaviour is unchanged.

## r30d-beta2 — beta

Fixes on top of r30d-beta1:

- USB, USB L and USB R go through the Input track (Input FX, fader, pan, mute); the USB source was mislabelled.
- Input list order: Source, Mode, Monitor, Threshold, Record via, Record track, Record FX, Tuner, MIDI In; Monitor Off / Auto / On for all sources; Record track "-" for Master and Input.
- K1 = Pan on the FX chain for tracks, Input and Master; Input ROUTE K1 = Pan, K2 = Threshold, K3 = Source for every source including Rear.
- Rear Mode starts in Stereo (default, first option); the monitor follows the mode (Rear L left only, Rear R right only); the MPC output-level panel shows Rear.
- D.S.B record label shows the current version.
- Log diagnostics: `REAR_MONITOR`, `INPUT_FX_PAIRS`.

## r30d-beta1 — beta

**Beta:** compatibility with other mods and boot menus (Stock, SampQOL, D.S.B, SampleBoot, mpc-boot-thingy) still needs testing; the items below were finished after the last full device check and await hardware verification.

- Synth: five modules (Tone, Envelope, Keys, Filter+LFO, Voices) on Mixer pad 13; Loop + pad or + / − changes module, DATA flips pages, hidden parameter on Shift+K; synth passes through the Input FX slots (pads 9–12) and mixer track selection is cleared on entry.
- Synth K1–K3 on every page use the MIDI-config takeover mode (Pickup / Scaled / Jump).
- Layout and Transpose16 swapped everywhere: K1 = Transpose16, Shift+K1 = Layout (Tune, synth Keys, Sample Record). Sample Record panels use the Tune style.
- Input ROUTE: Shift+Sample from any screen opens one Input list; Sample Record K1 selects the Source.
- Piano Roll: hold DATA + encoder (time) + fader (rows) selects an area; a short DATA click still selects a note.
- Exit to bootloader (Mod Settings → About): saves a project copy and returns to the D.S.B menu, or stock if no D.S.B is present; D.S.B's local “OK” boot state is carried to the card so a good session is not counted as a crash. Diagnostics: `dsb-boot.log`, `dsb-state-fix.log`.
- Boot layouts: plain card, D.S.B (`autorun/os/AM-Mod/`), mpc-boot-thingy, SampleBoot marker. Installer 1.4.0.
- Docs: release notes, synth guide and boot-menu guide in EN/RU/ES; new overview, synth-module and bootloader-exit images in `docs/media/r30d/`.
- Release notes: [EN](docs/RELEASE_NOTES-r30d.md) · [RU](docs/RELEASE_NOTES-r30d.ru.md) · [ES](docs/RELEASE_NOTES-r30d.es.md).

## r30c-beta1 — beta

**Beta:** compatibility with other mods (Stock, SampQOL, D.S.B) still needs testing; hardware verification is ongoing.

- Mixer: new effects HS Saturator, HS Bass Focus and HS Heat, DSP by Henry Skillz ([hs-mpc-plugins](https://github.com/Holla-Back-Entertainment/hs-mpc-plugins), included with permission); credited in NOTICE.md. Not yet tested on hardware.

- MIDI Input B3 cycles Drum map, Channels and Selected pad without losing channel assignments; Selected pad exposes incoming channel and root note, with Shift+B3 reset.
- Input Config has a B3 MIDI In entry sharing the existing channel and Map/Learn settings.
- Recovery metadata identifies Internal/SD and the nested project folder; native Save retains that folder, with no fallback to a same-named project on another volume.
- Internal audio exports now remain on Internal flash. Save/Export K3 retains the native storage selector when persistent Internal user folders are available.
- Piano Roll shows the K1/K2/K3 values directly above the knobs (scroll, zoom, move, length, velocity, grid), independently of zoom.
- Sample Record B2 is To Seq: the native Mic recording inserts the target pad's note into the playing sequence at the moment the take starts. With To Seq on and playback stopped the input waits (silenced) until Play starts, so recording and sequence stay aligned.
- Startup auto-load now stages the project's `_[ProjectData]` audio into the native temporary project, so the native recorder no longer returns an older sample with the same "Sample NNN" name (a take could show the previous recording or another pad's sample).
- Trial synth: 8-voice synth (sine / saw / square / triangle, ADSR, lowpass) played from MIDI channel 16 and mixed into the Input chain; parameters in MIDI Tools > Synth (K1-K3, Shift K1-K3, B3 plays a test note).
- New diagnostics for the save/recovery investigation: `SAVE_TARGET` and `PROJECT_RECOVERY ORIGIN_UNKNOWN` log lines.
- Press Mute on the selected Piano Roll row to toggle that pad's local mute in the current sequence; red M marks muted rows, including the source pad's Tune/Chop layers.
- Red SM now also appears in Piano Roll and ordinary Mixer/FX headers, with space reserved for the B3 caption.
- D.S.B shared-mount SD Card Access and return to AM are confirmed on MPC. The new Piano Roll/Mixer UI changes still need final device verification.
- Trial synth is now a full Input source: Input routing Clean/Track/Synth (Mixer → Input → ROUTE), Mic layering, Direct out, synth pages (Tone/Envelope/Keys) on Mixer pad 13, parameter reset with Pad Bank + knob.
- Synth 16 Levels reuses the project's engine and colours (Monochrome/Piano/Scale/Degrees, project key and scale); Transpose moves the notes along the scale and the lights follow. In Sample Record the keyboard starts off; the 16 Levels button turns it on and is lit while it is on.
- MIDI Tools → MIDI Buttons: list, delete one entry, assign faders.
- Pad Bank letters stay off on the synth page.
- Release notes: [EN](docs/RELEASE_NOTES-r30c.md) · [RU](docs/RELEASE_NOTES-r30c.ru.md) · [ES](docs/RELEASE_NOTES-r30c.es.md).

## r30b — USB audio, SD access and updated effects

- Restored SD Card Access with safe eject and B3 return; updates over the exported card drive.
- Optional 18-channel USB audio (Master + stereo A–H), device-supplied names; Stock/phone stereo retained.
- New effect artwork/GIFs, dedicated knob pages and seven guitar/bass Amp voices.
- Background pitch analysis and state-preserving FX edits; user confirmed clicks resolved.
- Unified FX controls, compressor DATA/focus/takeover, feedback-safe Send To choices.
- Am MOD hides stock Rec Input Effects; Sample Record monitor indication corrected; Routing Stop reaches transport. New device checks are explicitly pending.
- Rewritten EN/RU README, user/USB guides, current verification status and build/media documentation.

[English notes](docs/RELEASE_NOTES-r30b.md) · [Русский](docs/RELEASE_NOTES-r30b.ru.md).

## Installer 1.1.0

- GitHub and release history links, latest release news and a download action for the displayed release.
- Offline release notes from a selected ZIP.
- A local bug report form with an editable mod version, diagnostic file list and optional SD/installer logs.
- Diagnostic ZIP export, full report copying and a prefilled GitHub issue draft with manual attachment and submission.
- Bounded log collection skips links and includes only known diagnostic filenames.

## r30a — release

- Two modes: Stock (stock FX Select) and Am MOD (mixer: tracks A–H, Master, sends, sidechain, stems). Mod Settings → Quick → FX mode.
- Input channel (mixer pad 15): record point Input / Track A–H / Master, Wet / Dry, monitoring from the same point, Rear modes.
- Resample a pad or a sequence through the mixer; destination dialog, Replace and stop confirmations, independent banks.
- Tuner for the input and for the sample of any pad (Stop+Chop), Original note from the tuner.
- Pad colour from Track on every screen with pad sounds.
- The "SD Card Access" item is hidden in the Project menu (USB transfer mode cannot work while the mod runs).
- Fixes: Save Project / Sample, Stems export, resampled attack, dry recording through Track/Master, stock FX Select in Am MOD, resample dialog banks and prompts, compressor and Seq+Sample pad lighting, Shift+Erase in the mixer, K3 Volume read-out.
- Thanks to Leusha for testing and bug reports.

[English notes](docs/RELEASE_NOTES-r30a.md) · [Русский](docs/RELEASE_NOTES-r30a.ru.md).

## r29a — release

- Redrawn effect pictures (Tape Delay, cassette Tape with PLAY/STOP and level-driven VU, Vinyl turntable, Sample Delay, Spring Reverb, Tube Drive, Soft Clipper, Ensemble, Multi Chorus, Auto Wah, Pitch Shifter, Flanger, Bit Crusher) with category-coloured AM MOD plates; value strips removed.
- Typing with the pads is the default for names and search; Mod Settings → Quick → Text input; Shift+Erase clears the text in every window. The first Mod Settings tab is Quick.
- Stems go to the card: `Samples/User/Export/<song>/` with Track names in the file names and `<song>_Master.wav`.
- Fixes: Save Project / Sample save to External only, Stems export with an External Export window, pads not responding in the Stems name window. The Sample Comp row on Master FX is hidden.

[English notes](docs/RELEASE_NOTES-r29a.md) · [Русский](docs/RELEASE_NOTES-r29a.ru.md).

## r28e-fx2 — pre-release (superseded by r29a)

- Illustrated mixer effect screens (Mod Settings → Pads → FX view), eight new effects including OptoCat Comp, the Sample compressor pinned on Master FX with a lamp under MSTR.
- Add Effect category filter on K3, Sidechain Compressor screen with red key and white threshold, Attack on K1 and Key Track on Shift+K1, Chain Bypass on Shift+B2, named Amp Sim cabinets.
- Solo overrides Mute; double Stop restarts mixer effects.
- Fixes: Gate and Limiter lines at 100 %, idle and bypassed pictures, Tape needles, empty Shift cells, OptoCat level history and knee display.

[English notes](docs/RELEASE_NOTES-r28e-fx2.md) · [Русский](docs/RELEASE_NOTES-r28e-fx2.ru.md).

## r28d — release

- Song step numbers, persistent Repeats footer, bounded selection, Clear All confirmation and Shift + B3 Duplicate.
- Group level range and encoder balance fixes, clearer focus/scales and a horizontal Master fader.
- Four EQ points with confirmed point deletion and a disabled add action at the limit.
- Strict Pad Lock, other-track warning lights and contextual bank LEDs.
- Correct lighting across settings windows, RGB name persistence and system-colour conflict fallback.
- Complete parameter reset notifications, preserved OptoCat bypass, Rear Routing and resampling fixes.
- Unified B/K panels and hints, Batch Copy/Extract navigation fixes and silent-export failure reporting.

[English notes](docs/RELEASE_NOTES-r28d.md) · [Русский](docs/RELEASE_NOTES-r28d.ru.md).

## r28c — experimental

- USB Screen Mirror for a browser, with a switch in Mod Settings.
- A 4 × 4 RGB palette with names, selection by pad or encoder, live pad preview and one Save for all edited cells.
- Pad Lock, a shortcut to Pad Routing and new FX Chain button assignments.
- Solo preserves sends into the receiving track.
- Project and sample saves use SD. Song Mixdown and stems use the SD Export folder.
- Long pad-typed names keep the cursor visible. Sample returns from 16 Levels and Chop.

[English notes](docs/RELEASE_NOTES-r28c.md) · [Русский](docs/RELEASE_NOTES-r28c.ru.md).

## r28b — experimental

- The Mixer Mute button toggles the selection, Shift + Mute clears A–H, and B2 opens track renaming.
- Redesigned mixer strips and effect editors, with distinct FX Chain hints and signal views for EQ, filters, delay, reverb and compression.
- Graphic EQ point selection wraps with DATA. Pad Bank + knob restores effect defaults on the current page and Shift layer.
- Brighter default palette and an RGB editor in Mod Settings → Colours.
- Song Export explains the output options and disables export for empty songs.

[English notes](docs/RELEASE_NOTES-r28b.md) · [Русский](docs/RELEASE_NOTES-r28b.ru.md).

## r28a — experimental

- Eight-track mixer with Master, groups, sends, track naming, mute/solo feedback and undo/redo.
- Four insert slots, effect copying and reordering, Graphic EQ and Sidechain Compressor.
- Song stem export with or without mixer FX, aligned WAVs and silent-bus skipping.
- Fine global tempo, OptoCat takeover, Tap Tempo lighting and persistent Steps status.
- Restored the Sample Mix Pad Colour display and dimmed the Mixer FX pads for empty slots and group selections.

[English notes](docs/RELEASE_NOTES-r28a.md) · [Русский](docs/RELEASE_NOTES-r28a.ru.md).

## r27r — release

- **Recall** (Shift + Sample Record) no longer freezes the MPC: only Stop is serialised with the audio render.
- **Pad lighting rules:** white cursor and selected sequence; Copy / Copy Sequence source blinks, free targets green, occupied red; Mute keeps colours with muted pads red (also in the browser), muted pads grey outside Mute; Erase keeps colours; brighter pressed and playing pads; no green flash on a short Pad Bank press; Resample source lit at once; running pad while the project loads.
- **Chop** lit on entry, after Extract and after leaving (no native repaint inside Chop). Seq Colour, Scaled takeover after EQ and the Mix encoder cycle fixed; Mix with Shift keeps Volume / Pan.
- **Search:** Internal and All (Internal + SD), SD limits 4096 folders / 200 000 entries and a faster scan, B2 idle while typing, steady K3 Volume, stock Internal / External tab, no Knob FX over the browser.
- **Lights renamed Scales.** Sample / Seq leave Mod Settings, Key / Scale, Search and Stereo > Mono; Pad Bank + K resets the browser and Rear Routing; Filter spectrum in the EQ colour; Preview from end cuts the sounding pad and can be Off (replaces 4000 ms); Copy Sequence carries the sequence colour; Restored note and screen after autoload repaint correctly.
- Thanks to **Leusha** for careful testing.

[English notes](docs/RELEASE_NOTES-r27r.md) · [Русский](docs/RELEASE_NOTES-r27r.ru.md).

## r27q — release

- **Degrees layout** for 16 Levels Tune: pads play consecutive key notes; tonic Red, key notes Cyan, IV Violet, V Yellow by default (IV/V stored as MPCS19 when changed); K1 on the Lights page is now called Layout.
- **Search:** live top matches, match count, Shift+Erase clears, the last query is restored, five-row list with folder line.
- **Rear Routing, Mod Settings and confirmations** redrawn in the stock list/panel/frame style.
- **Splash:** original “Am” with “MOD” at the same height; anti-aliased version and repository text.
- Clearer error messages and Turn / Press hints.

[English notes](docs/RELEASE_NOTES-r27q.md) · [Русский](docs/RELEASE_NOTES-r27q.ru.md).

## r27p — release

- **Rear recording and monitoring.** Sample Record → B2 Routing: K1 chooses Record Rear L / Record Rear R / Record L + R. Press a pad to record mono. For L + R, choose the L pad, then a different R pad; recording starts simultaneously after the second choice. B1 or STOP cancels the first choice; occupied pads require confirmation. STOP finishes recording. Hold Pad Bank and use pads 1–8 for banks. Standard stereo recording on one pad remains in the normal Sample Record window; Routing is offered only for the Rear source.
- **Monitor without recording.** Input Config → Shift+B2 Routing: B2/B3 toggle L/R monitoring, K2/K3 set pan, Shift+K2/K3 set monitor level. The same controls work in recording Routing. Input Config pad presses never start recording. Monitor gain/pan do not change the dry mono recordings. Settings are saved with the project.
- **Knob FX priority.** Physical K1–K3 control Knob FX while it is open, including over custom screens. Routing resumes afterwards. Note Repeat keeps its controls.
- **Scale and Orig Note.** Setting Orig Note selects Scale. Tune lighting resolves the current sample from the project model, including when a different pad is selected in Compressor and across banks A–H.
- **Menu clicks.** A fast encoder click after leaving Mod Settings is passed to the current native menu. Hidden Sample controls no longer take Project controls.
- **Copy and EQ.** Hold Erase after entering Copy with Shift+Erase; Shift+Pad Bank switches banks backwards. Returning from Seq to Sample retains the EQ page.

[English notes](docs/RELEASE_NOTES-r27p.md) · [Русский](docs/RELEASE_NOTES-r27p.ru.md).

## r27n — prerelease

- **Preview from end.** Hold **STOP** and press a pad in Sample or Chop to hear the end of the trimmed sample or slice. In **Project → Mod Settings → B3 → Sample → Preview from end**, choose 100–4000 ms. The default is 1000 ms. The setting is saved with the project and in card defaults.
- **Steps.** K1 sets the sequence length in bars, K2 sets the grid, and Shift+K1 is free. Use **SOUND + pad** to choose the sound and **PAD BANK** to switch banks. Available empty steps are dim, steps with events are brighter, and pads beyond the end stay dark. Mute shows audible steps in green, muted steps in red and mixed steps alternating.
- **Sample lighting.** A playing loop flashes in its assigned colour after you select another pad. Pressing SHIFT alone keeps the pad brightness. While using Mute, audible and muted pads are green and red. Muted pads have a grey waveform and spectrum, with filter/EQ curves and envelopes still visible.
- **Palette.** Eight assignable colours plus Default for samples and sequences. Six separate system colours remain swappable in Mod Settings.
- **Copy Pad and recovery.** Temporary audio uses a dedicated SD workspace to avoid false “Insufficient space on drive” errors with large samples. A successful named Save is recorded for project recovery.

[Release notes](docs/RELEASE_NOTES-r27n.md) · [Список изменений](docs/RELEASE_NOTES-r27n.ru.md).

## r27f — prerelease

Fixed the missing temporary ProjectData folder that prevented loading samples
from the built-in library/search, Copy Pad and assigning rendered sounds or
sequences. The author confirmed the correction on MPC Sample. Prepare the
shared audio workspace across startup, Load, New Project and recovery identity
changes while preserving existing audio and native project/autosave paths.

The splash now reads `version: r27f`; About and the boot helper use the same
shared version. Includes all r27e changes, which had not been publicly released.
Installer 1.0.3 replaces the obsolete Mod Off shutdown hint.
[Release notes](docs/RELEASE_NOTES-r27f.md) ·
[Описание исправления](docs/RELEASE_NOTES-r27f.ru.md).

## r27e — prerelease

Consolidates all changes since public r26s: Mod Settings/Standard/AM Mod,
palette/tint/pulse defaults and project snapshots, source/target and empty-pad
cursors, native browser load-target selection, supported Pad Bank+K reset,
recovery identity/first Save and missing Temp-Project autosave handling, first
native startup Load/DRM splash/About, normal shutdown without Mod Off, exclusive
Steps WRITE/TOGGLE, browser ERASE, Repeat priority and drawing fixes.
Preserves the confirmed K end-stop fix, OptoCat/Warm and earlier musical tools.
Hardware scenarios and future requests remain explicitly open.
[Full English changes](docs/RELEASE_NOTES-r27e.md) ·
[Полный список](docs/RELEASE_NOTES-r27e.ru.md).

## r27d — local browser cursor fix, unpublished

White browser selection follows the native load-target index, including empty pads and all banks; search retains the current destination. Steady/blink settings are preserved.

## r27c — local candidate, unpublished

- Fixed delayed Auto Save Error after New Project: the first autosave uses
  the native serializer to create the missing Temp-Project.xpj from the
  current project, without importing the previous project's data.
- White library/Copy/Batch/Chop/Mono/Render selection now follows Selected
  Pad → Cursor pulse: Steady / Slow / Normal / Fast. Assigned colours show
  between flashes; empty selected pads turn off between flashes.
- Hold Pad Bank and turn K to reset that parameter to its factory default;
  hold Pad Bank, then Shift, and turn K for its Shift parameter. Further
  turns are consumed until Pad Bank is released. Native held-Pad-Bank
  selection using pads 1–8 is preserved.

## r27b — prepared test release, unpublished

- Use compact 8-pixel version/repository text near the bottom of the splash.

- Shared version/repository on the DRM and in-app splashes and read-only About (5/5).
- Circular five-tab navigation; About cannot reset or edit settings.
- Log real splash duration without adding a minimum display delay.
- r27a splash is now confirmed visible on MPC; preserve the validated DRM handoff.
- Consolidate all changes since public r26s and separate remaining device checks.
- [Changes](docs/RELEASE_NOTES-r27b.md) · [Русский](docs/RELEASE_NOTES-r27b.ru.md).

## r27a — local DRM-display candidate, unpublished

- Replace fbdev splash writes with an owned DRM framebuffer, explicit active
  scanout verification, master release and automatic native-frame handoff.
- Bound resource allocation/cleanup and preparation cancellation; repeated
  display starts are idempotent. Application library remains byte-identical.
- Native VM QMP output matches the owned image; handoff/cancel pass. Physical
  MPC visibility remains pending after the failed r26y/r26z fbdev trials.
- [Changes](docs/RELEASE_NOTES-r27a.md) · [Русский](docs/RELEASE_NOTES-r27a.ru.md).

## r26z — local display-fix candidate, unpublished

- Address the r26y device report of a black boot screen: blank/unblank before
  framebuffer transfer, sequential writes, explicit layout/reset/error logs.
- Start early recovery via an acknowledged setsid watcher; retain systemd fallback.
- Retain the exact r26y application library, one native SD Load, project recovery,
  OptoCat/Warm, settings and all previous fixes. Physical splash retest pending.
- [Changes](docs/RELEASE_NOTES-r26z.md) · [Русский](docs/RELEASE_NOTES-r26z.ru.md).

## r26y — local candidate, unpublished

- Replace Pad Lighting with four Mod Settings tabs: optional waveform/spectrum tint, service/user palette swaps, cursor timing, confirmed per-section recommended reset (B1 Cancel / B3 Restore) and encoder scrolling. Keep five user slots and Standard Piano/Scale.
- Persist display settings and OptoCat Type/controls/Warm in optional XPJ data; retain native Duck/Bypass. Restore on successful reads, preserve state on failure, support legacy projects and reset Opto on New Project.
- Preserve recovery project identity across asynchronous serialization, retain recovery sample paths and the native Temp-Project autosave destination, and require a separate first-Save confirmation. Remove Project Mod Off while keeping normal-power copy saving and emergency recovery.
- Early Am MOD splash before application preparation, independent early rollback and SD selection in the first native full Load; disable late duplicate autoload while retaining Temp-Project autosave and manual Load. Physical startup timing is pending.
- Exclusive SEQ RECORD WRITE and SAMPLE RECORD TOGGLE in Steps. Retain K, OptoCat/Warm, browser ERASE and prior workflow fixes.
- [Changes](docs/RELEASE_NOTES-r26y.md) · [Русский](docs/RELEASE_NOTES-r26y.ru.md) · [Readiness](docs/RELEASE_READINESS-r26y.md). Public download remains r26s; device confirmation is pending.

## r26x — local candidate, unpublished

- Keep 16 Levels Lights controls and musical Piano/Scale layouts available in Standard and AM Mod; preserve tonic/scale/Transpose16 and role colours. Standard still disables Pad Colour/Seq Colour controls and identity overlays.
- Ignore queued paints from a hidden Note Repeat overlay; restore the compressor header once after Repeat closes. Add regression coverage for hidden paints and stable Type across subsequent frames. Original MPC fast-release confirmation is pending.
- Audit README, feature/colour maps and all tester report statuses. Separate implemented, device-confirmed, open and proposed work; retain L01–L04 as stable-release gates. Public download remains r26s. [Readiness](docs/RELEASE_READINESS-r26x.md) · [Русский](docs/RELEASE_READINESS-r26x.ru.md).

## r26w — local candidate

- Add Project → Pad Lighting: global Standard / AM Mod preference; retain project colour data.
- Keep Mod Off last in the native seven-entry menu with a six-row viewport.
- Give Note Repeat B1–B3 priority over Type/Warm, including latched overlay and queued release.
- Scope and controls: docs/RELEASE_NOTES-r26w.md.

## r26v — local candidate

- Keep empty unassigned destination pads off; show red/green only on assigned targets.
- Give Sample/Chop/Sound selection a clear400ms white/identity cursor and reset selection phase.
- Preserve muted-event flashes, Seq rhythm, native K and integrated OptoCat/Warm.
- Device candidate scope: docs/RELEASE_NOTES-r26v.md.

## r26u — local candidate

- Separate assignable identities from reserved service colours; add Pink without renumbering legacy IDs.
- Show destination occupancy with red/green service colours and selected source double flashes.
- Add Sample focus/Mute activity snapshots, Chop focus and Steps erase precedence; preserve Seq rhythm and OptoCat.
- Scope, compatibility and pending hardware checks: docs/RELEASE_NOTES-r26u.md.

## r26t candidate — visible pad selection across workflows

- Pulse selected Batch Copy sources and Batch Extract slices between white and their assigned/source hue, including the reported all-purple layout; unselected pads stay steady. Selected white pads pulse in brightness. Preserve red overwrite warnings and metadata.
- Recognise the exact native Copy Pad source marker using its validated UI mode; retain Mute/browser warnings and exclude sequence-copy mode from sound-pad recolouring. Add source pulses to Mono/Resample and white/base-colour cursors to Chop/Tune event pickers. Keep native ordinary Chop, Sound and Seq markers.
- Verify actual native Copy selected-source bitsets, purple Batch pages/eight banks, all colours, picked slice values, bank/preview/Undo and unchanged audio routing in ARM/QEMU/UBSan. Preserve r26s EQ strips and OptoCat Gain −6…+6 dB. [English](docs/RELEASE_NOTES-r26t.md) · [Русский](docs/RELEASE_NOTES-r26t.ru.md). Local device-test candidate; unpublished.

## r26s — public release, 2 November 2026

- Combine r26e–r26r: experimental FAT32/installer1.0.2, confirmed native K fix, OptoCat/Warm and Shift controls, shared Bypass/master rebinding, project-start gating, Copy/Extract colour history, compressor/mute colours, Seq pulses and Sound cursor.
- Restore native EQ volume/pan indicators by limiting the overlay to the centre; preserve assigned hues in ordinary Copy/browser and Mono/Resample/Extract palettes. Set OptoCat Gain to −6…+6 dB, default0.
- Keep remaining project-error, navigation and waveform cases separate from implemented fixes. Thank Leusha and other testers. [English](docs/RELEASE_NOTES-r26s.md) · [Русский](docs/RELEASE_NOTES-r26s.ru.md). Earlier candidate entries record the verification status at their time.

## r26r candidate — paw follows GR, Sound cursor reveals colour

- Drive the OptoCat paw from the same real gain-reduction snapshot as the red GR bar and number. Keep the bow on dry input level. Sustained compression holds the paw down; recovery returns it. DSP Attack/Release govern both without a second gesture envelope or threshold/hit trigger. Preserve audio DSP, gain bounds, Warm, artwork and sleep.
- While holding Sound in Steps, alternate the selected pad between white and its assigned hue (240 ms white / 400 ms colour). Preserve other pads, selection/bank mapping and empty-slot indication.
- ARM/QEMU/UBSan verify actual DSP-to-paw timing, no false strikes and Sound cursor phases across colours/banks; physical trial pending. Preserve r26q Seq pulses and previous fixes. [English](docs/RELEASE_NOTES-r26r.md) · [Русский](docs/RELEASE_NOTES-r26r.ru.md). Local candidate.

## r26q candidate — tempo-synced sequence pad pulses

- Pulse the selected Seq pad once per bar when stopped, the playing pad once per beat and a queued target twice per beat. Keep the assigned hue and visible background between short flashes; return to the normal beat rate after handoff.
- Keep other occupied selectors at the same brightness before and after Play. Read native tempo and time signature on the UI thread; interpolate the engine clock while playing and use a tempo-driven clock while stopped. Preserve empty/selected/queued, bank, recording and Mute ownership.
- Preserve r26p shared Bypass/master lifecycle, OptoCat/Warm and previous fixes. ARM/QEMU/UBSan verify pulse timing, colour, tempo/meter and transitions; physical trial pending. [English](docs/RELEASE_NOTES-r26q.md) · [Русский](docs/RELEASE_NOTES-r26q.ru.md). Local candidate.

## r26p candidate — compressor lifecycle and shared Bypass

- Rebind OptoCat to replacement native master processors after New Project; keep the shared hook table immutable and reject handoff until an in-flight block finishes. Late old callbacks/destructors cannot retire the new master.
- Use the native Bypass parameter for both types and retain native B3 handling. Type browsing while bypassed keeps processing disabled; waking enables only the selected algorithm. Opening the page shows the active type, or Duck when both are off.
- Preserve Warm, artwork, sleep display, meters, +6 dB cap, K and pad-colour fixes. ARM/native-factory and UBSan checks cover repeated replacement and routing; physical New Project/B3 verification is pending. [English](docs/RELEASE_NOTES-r26p.md) · [Русский](docs/RELEASE_NOTES-r26p.ru.md). Local test build.

## r26o candidate — OptoCat Warm

- Add B1 Warm with native header highlighting, mild compensated soft saturation, 35% colour mix and first-order ADAA. Default off; smooth switching, dry Bypass and saved in-session state on wake.
- Preserve the clean optical detector/envelope, K/Shift controls, +6 dB Gain cap, Duck Color and all r26n fixes. Verify harmonics/alias reduction, mono/stereo, native PCM routing, gain bounds and UI state in ARM/QEMU/UBSan.
- Local device-test build; publication held at the author's request. [English](docs/RELEASE_NOTES-r26o.md) · [Русский](docs/RELEASE_NOTES-r26o.ru.md).

## r26n candidate — OptoCat Bypass underline

- Draw the native amber one-pixel underline for enabled OptoCat Bypass; clear it on wake and restore it on repeated sleep. Preserve r26m graphics, meters, pad-colour and input fixes; no audio DSP changes.
- Verify underline geometry/colour/state in production-painter ARM/QEMU and UBSan tests. [English](docs/RELEASE_NOTES-r26n.md) · [Русский](docs/RELEASE_NOTES-r26n.ru.md). Physical MPC validation pending.

## r26m candidate — final OptoCat integration and sleep display

- Combine final OptoCat through `c025d04` with completed r26l pad-colour/Copy/Extract/Seq fixes, preserving K, startup restore, artwork, meters and Shift controls.
- Clear displayed input/output/GR bars and numeric GR during Bypass; hide awake grain behind the sleeping cat. Restore on wake; preserve sprites, breathing, audio DSP/fades and the +6 dB Gain ceiling.
- Reproduce both old bugs and verify the production painter/compositor in ARM/QEMU and UBSan. Combined hardware/native-main validation remains pending. [English](docs/RELEASE_NOTES-r26m.md) · [Русский](docs/RELEASE_NOTES-r26m.ru.md).

## r26l candidate — sample colours and sequence selection

- Add assigned Sample pad colours and playback to Duck/OptoCat, preserving native Mute/Erase and other control layouts.
- Carry source Pad Colour through ordinary and batch Copy/Extract, with destination Undo, captured Redo and rollback. Keep source/occupied hues across Batch banks and retain destination/overwrite service indicators.
- Suppress playback flashes for muted instruments after leaving Mute. Keep the playing Seq selector steadily bright in its assigned hue; dim other occupied selectors and blink queued switches.
- Preserve K, bounded OptoCat gain/Shift controls/artwork and r26k startup gating. Waveform Mute visibility, first-pass Chop and drawing tint remain separate work. [English](docs/RELEASE_NOTES-r26l.md) · [Русский](docs/RELEASE_NOTES-r26l.ru.md). Local candidate; hardware trial and publication pending.

## r26k candidate — wait for native dialogs before startup project restore

- Prevent autoload from starting a second project while a native modal is open, including startup missing-sample/error dialogs that permit other component input. Restart the quiet interval after dialogs close; log the selected XPJ path.
- Reproduce the old ordering in ARM tests and the full native VM; verify deferred restore, the valid B fixture and a complete Mod Off copy with available sample data. Other reported load errors and recovery-copy naming remain separate investigation items.
- Preserve the device-confirmed K implementation and all r26j OptoCat changes. [English](docs/RELEASE_NOTES-r26k.md) · [Русский](docs/RELEASE_NOTES-r26k.ru.md). Hardware trial pending; not published.

## r26j candidate — OptoCat Shift controls and bounded gain

- Add Shift+K1 Attack (1–100 ms), Shift+K2 Release (100–4000 ms) and Shift+K3 Knee (0–12 dB), with names/values and per-event Shift capture. Preserve the default optical response.
- Connect Attack to paw strike speed and Release to its return, including timing changes during a gesture. Preserve the artwork, eyes, sleep and no repeated hits on steady input.
- Reduce Opto Gain from a maximum of +18 dB to +6 dB. Actual native Duck In Boost=100% measures +6.02060 dB; Opto's master adapter measures +5.99996 dB. Verify the boost ceiling during parameter changes.
- Preserve the device-confirmed r26i native K/takeover path. ARM/QEMU/UBSan and the full preload constructor pass; the new controls await a device trial. [English](docs/RELEASE_NOTES-r26j.md) · [Русский](docs/RELEASE_NOTES-r26j.ru.md).

## r26i — restore native knob delivery and takeover (issue #2)

- Forward unclaimed native K1–K3 on the original input thread, retaining FIFO, in-flight action and naming boundaries. Custom controls keep UI routing.
- Remove r26h's formula hook from the production library; audit the original RotaryFixedConnection and TrimParameter instructions without modifying them.
- Preserve OptoCat and prior mod features; expand bounded RAM input diagnostics. ARM/QEMU/UBSan cover original-thread delivery, action boundaries and unchanged takeover code. The author confirmed the K parameter fix on a physical MPC Sample after testing r26i on 2 November 2026. This confirms the reported hardware fix; it does not establish coverage of every control combination. [English](docs/RELEASE_NOTES-r26i.md) · [Русский](docs/RELEASE_NOTES-r26i.ru.md).

## r26h candidate — Scaled endpoints and OptoCat (issue #2)

- Correct exact Scaled limits for first/reset or repeated-endpoint events through the native range/skew/quantisation and setter. Interior motion, disabled bindings, Pickup and Jump remain unchanged.
- Preserve the complete OptoCat compressor from `81189e0`, including DSP, animation and Type controls, in both candidate builders.
- Execute production permanent K rendering and the native display timeout between real takeover calls: no direct parameter/history/focus interference in the isolated fixture. Full GUI timing and hardware input remain unverified.
- Add bounded endpoint diagnostics. ARM/QEMU and UBSan cover native takeover, rendering, routing with OptoCat, compressor DSP/animation/native adapter and the full preload constructor. Hardware confirmation remains pending. [English](docs/RELEASE_NOTES-r26h.md) · [Русский](docs/RELEASE_NOTES-r26h.ru.md).

## r26g candidate — preserve Scaled/Pickup takeover history (issue #2)

- Replace r26f's last-value-only knob merging: preserve each knob's initial physical position and all direction changes, merging only later points within the same monotonic movement. Scaled and Pickup need that history to reach their limits and detect pickup crossings.
- Actual firmware takeover code reproduces the r26f failure: a direct sweep reaches 0, while r26f's queue leaves the parameter at 45%. The corrected queue matches direct native processing for Scaled, Pickup and Jump, both limits, direction reversals, three knobs and five initial parameter values, with and without UBSan.
- Preserve action/context boundaries and final knob focus. Retain the earlier protection against overflowing the queue on straight sweeps. No takeover setting or native takeover algorithm is changed.
- Full preload constructor validation and input regressions pass. Hardware verification remains pending. Includes experimental FAT32 support. [English](docs/RELEASE_NOTES-r26g.md) · [Русский](docs/RELEASE_NOTES-r26g.ru.md).

## r26f candidate — knob endpoints (issue #2)

Superseded by r26g: last-value-only merging omitted history needed by Scaled/Pickup. The r26f tests recorded raw parameter inputs and did not execute native takeover processing.

- Fix a reproduced input-queue overflow where a fast K1/K2/K3 sweep delivered its newest value immediately, then older queued values overwrote the endpoint. Retain the latest absolute positions and their final focus order within the trailing knob run.
- Preserve button/pad actions, relative encoder increments and ownership/source/generation boundaries. The physical Main Volume path is unchanged.
- ARM and UBSan checks reproduce the old failure (0 became 28), verify both endpoints on all three knobs, exercise 50,000 concurrent updates and check naming/resampling input routes. Full preload constructor validation passes. Warp verification on a physical MPC remains pending; the issue is not closed by fixture tests.
- Includes r26e's experimental FAT32 support. [English](docs/RELEASE_NOTES-r26f.md) · [Русский](docs/RELEASE_NOTES-r26f.ru.md).

## r26e candidate — experimental FAT32 support

- Add experimental FAT32 support alongside exFAT in native autorun, the session controller, sandbox checks, diagnostics and the ARM save/journal flush helper. Pin the detected filesystem and retain canonical path, device/inode and write-scope checks. Physical MPC FAT32 testing is pending.
- Installer 1.0.2 accepts FAT32 on Windows, macOS and Linux. It rejects older exFAT-only packages on FAT32 before backup or writes; existing projects and samples do not need reformatting.
- Preserve the r26d application library and its pad-colour, project restoration and Filter/EQ changes. FAT32's per-file size limit still applies.
- Validation and hardware status: [English](docs/RELEASE_NOTES-r26e.md) · [Русский](docs/RELEASE_NOTES-r26e.ru.md).

## r26d — 1 November 2026

User-facing list of fixes and new features: [English](docs/RELEASE_NOTES-r26d.md) · [Русский](docs/RELEASE_NOTES-r26d.ru.md).

- Fix the r26c regression that removed the filter and envelope curves together with the waveform. Suppress only native waveform rasterisation within Sample Filter/Filter Env; keep the native graph renderer and its curve stages, with a dim spectrum overlay.
- Trim, Tune and unrelated waveform views retain their native rendering. ARM/QEMU and UBSan checks cover the selective hook, relocated native prologue, argument forwarding, scope restoration and unchanged curve stages. The author approved r26d after the device trial.
- Keep spectrum capture active while Filter, Filter Env or EQ is visible, including after silence; stop capture when leaving those pages.

## r26c — device trial, 1 November 2026

Superseded by r26d: device testing found that the full graph clear also hid the filter/envelope curves.

User-facing list of fixes and new features: [English](docs/RELEASE_NOTES-r26c.md) · [Русский](docs/RELEASE_NOTES-r26c.ru.md).

- Replace the waveform, playhead and time ruler on Filter and Filter Env with an opaque spectrum and frequency labels. Clear the old graph on every paint, including silence. Native headers and parameter knobs remain available; EQ is unchanged.
- Device testing found that this graph correction also hid the native curves; r26d replaces it.

## r26b — device trial, 1 November 2026

- Open XPJ files as full projects during startup and project search. The browser callback's Boolean is `asKit`; passing `true` retained the previous project's sequences and mixer settings. Use `false` on the native UI path and retry startup until the browser callback exists.
- Sample → Mix: K2 selects Pad Colour without Shift; Shift+K2 keeps native Kit Volume and K1 keeps Volume. Insert Pad Colour into the encoder focus cycle. Green has no blue component.
- Sample playback flashes keep each source pad's assigned colour and bank; Stock, Levels/picker and Steps keep their existing semantics. Button LED CC IDs no longer masquerade as pad RGB updates.
- Show the selected pad's spectrum on Filter and Filter Env as translucent bars within the native graph, alongside the existing EQ spectrum.
- ARM/QEMU and UBSan regressions pass. Full native emulator tests restore three distinct B events, tempo and mixer/track volumes over an empty A; sampled playback RGB stays red at changing brightness. The author confirmed pad colours on the device; these changes continue in r26d.

## Installer 1.0.1 — 1 November 2026

- Stop installation before any writes on FAT32/MS-DOS, an unverified filesystem or an unsupported SD volume name; the current mod requires exFAT and an ASCII name without spaces.
- Read the actual filesystem and volume name on macOS with `diskutil`, and the device label on Linux. Unlisted paths no longer bypass metadata checks.
- Keep GUI validation errors visible and show the SD requirements at startup. Add regression tests on Windows, macOS and Linux.
- Add prominent English/Russian installation requirements. The r26a mod payload is unchanged; FAT32 support has not been added.

**English** · Russian: [docs/FEATURES.ru.md](docs/FEATURES.ru.md), [sd-mod-session/IMPLEMENTATION_HISTORY_RU.md](sd-mod-session/IMPLEMENTATION_HISTORY_RU.md)

All builds target MPC Sample firmware 1.3.0.12 and run from the SD card; none of them writes the firmware. Details of each build are in `sd-mod-session/R*_RU.md` (Russian). "Confirmed" means checked on a real MPC Sample.

| Build | Date (2026) | Changes |
|---|---|---|
| **r26a** | 1 Nov | Other Sounds background in Steps dimmed to native RGB080808; empty steps remain off and own Pad Colour events take priority. Real native colour conversion plus sparse/dense context verified under ARM/QEMU and UBSan. Published at the author's request; automated and hardware coverage have separate scopes. |
| **r26 (development)** | 1 Nov | Steps screen outline, numbering and event-state labels now use the same physical-to-chronological mapping as the pad fill. Encoder cursor toggle also hides the outline. Production drawing checked for all16 pads on two pages under ARM/QEMU and UBSan; device confirmation pending. |
| **r25z (development)** | 1 Nov | Steps owns both RGB and indexed pad LEDs, removing the mirrored native cursor; empty steps off, other sounds dim white and visible by default. Events B3 is red Erase for the selected row; Erase+pad keeps native sequence-wide confirmation. ARM/QEMU and UBSan verified; device confirmation pending. |
| **r25y (development)** | 1 Nov | Pad Colour limited to sound layouts so FX Select keeps native status colours; per-sound colours in Events names and sound pads, and in Steps events/Sound selection. Selection, playhead, Mute and Erase keep priority. ARM/QEMU checks pass; device confirmation pending. |
| **r25x** | 1 Nov | Public release of the author-confirmed r25w functionality; temporary Erase-route and project-open callback diagnostics removed; unnamed-storage diagnostic absent; English/Russian README and FEATURES updated; release/source privacy audit. |
| **r24y–r25w** | 31 Oct–1 Nov | Per-pad Pad Colour on Sample → Mix → Shift+K1 with encoder focus and project persistence; project/folder Erase confirmation and companion-data cleanup; one Mod-Exit-Last project; newest-project autoload; Internal/External labels; three Lights modes; framed Shift badges and text-cursor fixes. Author confirmed current functions on 1 Nov. |
| **r24x** | 31 Oct | Search results light the pads with the shared palette: target white, red and blinking when it would replace a sound, occupied pads dim white. |
| **r24w** | 31 Oct | The mod is now called **AM Mod**: packages `am-mod-*.zip`, `AM-Mod-Installer.exe`, start screen "AM Mod". No functional changes from r24v. |
| **r24t–r24v** | 31 Oct | Resample target chosen on a 4×4 bank grid (source outlined, overwrites red). **Live spectrum** of the edited pad behind the EQ curve (dim amber from r24v). |
| **r24q–r24s** | 31 Oct | **Pan** and Tune bars grow from a centre mark. **Block layout** for the Chords, Steps, Stereo → Mono and Resample windows and the Steps edit menu. Knob FX works inside Chords. |
| **r24k–r24p** | 31 Oct | Seq pads: **Stock** colour by default, the playing sequence blinks once per beat and the queued one twice, an empty queued pad stays visible; with recording armed the Seq screen stays and the pads show the Sample layout. **Note Repeat** in Chords repeats the held chord at the stock repeat rate. Queued buttons are passed to the stock app in step with the audio (crash on Stop fixed). |
| **r24e–r24i** | 30–31 Oct | Chords **arpeggiator** on K3 (Off by default; Shift+K3 rate 1/4…1/32, Shift+K1 range); plays only while roots are held. **Stop pressed twice** no longer crashes: releasing all voices waits for the audio render. Tap Tempo works in Chords; Shift no longer looks held on entry. Chord playback lights were tried and removed. |
| **r24b–r24d** | 30 Oct | Chords: physical pad releases, stock Poly switched on at entry. One meaning for pad colours across Steps, the event editor, Batch, Mono and Resample. Mod-Exit copies named by date and time. Crash backtraces in the card log. |
| **r24a** | 30 Oct | Chords entry fixed: background Sample observers no longer block it. |
| **r24** | 30 Oct | **Chords** mode in 16 Levels Tune → Chop: scale degrees, 6/7/maj7/9, Maj/Min/Dim/Aug/Sus4, octave, inversion, Latch; recorded as separate Tune events. |
| **r23a** | 29 Oct | Resample includes Pad Link and Bypass (confirmed). Confirmed: Poly recording, boot with the card inserted, Orig Note save/reopen. |
| **r23** | 29 Oct | **Power key**: stock question, project copy to SD, power off (confirmed). Sequence lighting confirmed. |
| **r22–r22c** | 28–29 Oct | Project copy to SD on Mod Off; autorun without an extra question; **Poly** chord recording as separate events; 12 sequence colours (Shift+K1 in Seq). Test boot animation removed in r22a. |
| **r21–r21d** | 28 Oct | Several notes in the Tune event editor; note entry on empty Steps; **Stereo → Mono** (Shift+B3); amber Note Repeat and Knob FX panels; lighting fixes. |
| **r20–r20g** | 27–28 Oct | Fast resample of a single pad with its processing (confirmed in r20g). |
| **r19–r19d** | 27 Oct | **Pad EQ** page Sample → Filter → Filter Env → EQ (audible, confirmed in r19c); stock Seq/Sample resample entry. |
| **r18–r18a** | 26–27 Oct | Experimental FX chain for resampling; later withdrawn in favour of the stock FX Select and the pad EQ. |
| **r17–r17d** | 26 Oct | Resample entry (Shift+Pad 11); text cursor, Backspace/Delete in pad typing; Steps "Other Sounds"; Lights in the Tune event editor; playback blinking in Sample/16 Levels/Chop. |
| **r16–r16d** | 25–26 Oct | Readable Steps, Copy/Extract and search screens; audition in the Chop / 16 Levels event editor (L confirmed). |
| **r15–r15h** | 25 Oct | **Batch Extract** (confirmed in r15c); C/L event editor; preview volume (K3); copy with events; Lights Degrees; search auto-preview; Erase = stock Delete in User; Mod Off moved to the end of Project with a confirmation. |
| **r14–r14f** | 24–25 Oct | **Batch Copy** of up to 16 sounds (confirmed in r14e); **search** in Sample Select / Open Project; Steps mute. |
| **r13–r13g** | 24 Oct | **Steps** on the physical pads; moving events along the grid in Step Edit; Copy/Paste of events. |
| **r12–r12b** | 24 Oct | Project **Key / Scale**, **Lights** page, mod settings saved in the project; unified top buttons and tabs. |
| **r11** | 24 Oct | **Orig Note** of a sample. |
| **r10–r10b** | 23–24 Oct | **Typing names with the pads** (phone keypad). |
| **r9–r9h** | 23–24 Oct | Saving to **External** (SD) from inside the mod; Mod Off. |
| **r8–r8a** | 23 Oct | Redesigned **K1–K3 panel**: names and values always visible, amber focus, S marks. |
| **r3** | 23 Oct | First display patch: K1–K3 values (`sd-k-value-peek`). |
| **clone trial** | 21–23 Oct | Loader: verified copy of the stock app runs from RAM, stock app restored on exit or failure (`sd-clone-trial`). |
