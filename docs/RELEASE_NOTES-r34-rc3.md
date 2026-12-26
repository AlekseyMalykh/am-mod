# Am MOD r34 RC3

- Sample and new Arrange Synth MIDI parts follow the current Mixer Synth. Pads MIDI retains its program. Frozen audio retains its sound. Legacy projects with independently saved instruments remain compatible.
- Common Synth audio and live keys enter the same Source Synth FX chain. Freeze snapshots the current preset, source FX, gain, pan and output.
- Arrange tempo can be applied during independent playback, outside recording. Held notes and future events use the updated clock from the next buffer. Holding Tap again hides the editor/curve, including after Apply.
- Chop opens Chords for Synth as well as Sample. Chord Latch defaults to OFF every time either mode opens. Note Repeat toggles the arpeggiator toolbar; its B buttons remain owned until the next press.
- Empty prepared MIDI rows can start Loop recording without selecting an existing block. The first new Synth route joins playback without disarming/rearming.
- Freeze Cancel closes its window immediately. Queue rejection is retried; a five-second pre-start timeout cancels the queued job; its error is reported after native cleanup. Cancelled or purged native jobs retain ownership until cleanup finishes.
- Mixer 16 Levels enables the keyboard while keeping the instrument visible; B2 shows/hides layout settings. External instruments never show AM Synth module settings there.
- Plugin labels retain preset/algorithm names and plugin units. Explicit normalized percent metadata is scaled correctly, including Braids. Busy values show `...`.
- Compressor pad-color classification no longer uses the Sample Record all-yellow heuristic. A mute-group DSP fault has not been established.
- Includes RC2 memory Stop/LOW MEMORY behavior, K footer alignment and corrected boot version (now RC3).

Validation: two byte-identical clean builds of 179 units; host and ARM sanitizer fixtures; real native queue execute/Cancel/purge; common Synth PCM, routing, Store and Freeze Save/Load; complete plugin UI with firmware 1.3/1.4 user rootfs. Hardware acceptance remains pending. This is a prerelease; keep RC2 for rollback.

Install with installer 1.7.2 and the ZIP matching firmware 1.3.0.12 or 1.4.0.8 Legacy. Firmware 1.4 needs your own verified local Akai 1.3 application. No firmware, projects or external plugin collection is included. Program import/export and parameter automation curves are planned separately.
