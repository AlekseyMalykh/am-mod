> r32e1: all ten Guitar pedals and Radio are implemented; supported Arrange recording/Count-in/Loop use its own timeline. Seamless playback of new passes, export, the remaining Arrange UI and 1.4 port are next. [Current release limits](RELEASE_NOTES-r32e1.md). Older status entries below are historical.

> Current published baseline: **r32e**, 11 December 2026, based on prerelease r32e14 (commit `1306245`). r32e11 was a prerelease. See [current status](ARRANGE_PLAN_STATUS.ru.txt) and [full plan](ARRANGE_SYNTH_ACTION_PLAN.ru.txt). Six of ten Guitar FX are implemented. Recording/count-in/export still retain the legacy backend. Older queues below are historical.

# After r32c

Updated 4 December 2026. [Consolidated status and action plan (Russian)](ARRANGE_SYNTH_ACTION_PLAN.ru.txt).

Priorities, without promised dates. Joint MIDI/audio recording, independent new MIDI copies, direct WAV playback and live mute are already implemented.

User clarification, 4 December: Arrange tracks must be universal placement rows, separate from Mixer channels. Pads MIDI, Synth MIDI and WAV belong on any row. Choose the recording source in the recorder; preserve each clip's instrument/audio identity when moving or copying it. Migrate existing track instruments without changing old playback. This replaces track-type restrictions and is not implemented in Song Loop 3. Prioritize after the recording crackle investigation and before new Synth/pedal features.

First priority from the 4 December device report: synchronize L+R Mix across Input Config, Arrange Recorder and Mixer. Show independent Rear L/Rear R Mixer sources with separate FX/pan and one mixed recording destination; preserve Mix across Mixer acknowledgements. Turn inactive Arrange Sample/Seq Record LEDs off while preserving recorder, arm and Piano Roll indicators. Implemented, software-verified and installed as r32d-songloop2. Device validation remains pending. [Controls and checks](ARRANGE_INPUT_CONTROLS.ru.md).

Local r32d-pads1 adds linear physical-Pads MIDI recording during Arrange playback, with one Undo per take. Hardware validation is pending. [Prototype instructions](ARRANGE_PADS_RECORD.ru.md).

Local r32d-loop1 adds selected-clip Loop Overdub, per-pass Undo, direct Pads/Synth source access and Piano Roll input priority with a retained recorder. Basic Pads MIDI recording was user-confirmed in r32d-overdub2; Loop still needs device validation. [Prototype instructions](ARRANGE_LOOP_RECORD.ru.md).

1. Hardware validation: recorder mode transitions, cursor playback/Loop, long takes, monitoring/source isolation, save/reload/export, FX sound and CPU load.
2. Arrange: r32d-songloop1 code adds independent song loop bounds, range MIDI Overdub and cyclic physical-input WAV takes, one free pad and new track per full lap. Software checks and packaging passed; the prototype is installed on the card. Device playback/import timing, source isolation, Count-in and save/reopen still require validation. [Instructions](ARRANGE_SONG_LOOP.ru.md). A visual Synth editor follows this stage. Pads-to-audio recording was cancelled by the user on 4 December; it is no longer planned. Independent track Synths and Mixer outputs exist in the r32d-synth3 prototype; only basic Synth sound has user confirmation so far. Streaming beyond the 256 MiB decoded-audio budget, longer songs, named sections and automation lanes remain planned.
3. MIDI: extend existing Router/Learn and SMF import/export, multitrack mapping and tempo handling. Instrument architecture precedes any compatible Linux/ARM64 VST2/VSTi host; VST3 is separate. Arbitrary Windows VST compatibility is not promised.
4. Connectivity: shared PC/iPhone Remote model, reconnect/presets, USB charging controls only after confirming hardware access. Further native sampler Gate/note-off work remains separate from Synth Hold fixes.

[Detailed roadmap (Russian)](REMAINING_PLANS.ru.md) · [r32c changes](RELEASE_NOTES-r32c.md)

Separate future idea: a standalone audio Looper outside Arrange — record sounds onto pads, loop playback, and mute/start/stop individual loops. This is planned separately from Arrange Loop Record; no implementation is included.

New user request: a guitar FX pedalboard, with a clear effect chain, individual bypass and whole-board presets. Amp/cab inclusion, effect order and implementation as one composite FX versus a Mixer chain view remain to be decided. Existing Amp Sim/Cab Model and modulation FX may be reusable; no pedalboard implementation has started. Validate latency, CPU, gain and dry/processed recording on MPC.
