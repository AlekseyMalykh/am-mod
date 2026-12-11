# Am MOD r32e1

For MPC Sample firmware **1.3.0.12**. Runs from SD in RAM; no firmware flashing.

## New effects

The Guitar category now contains all ten pedals. Added **Tide** stereo chorus, **Orbit** six-stage phaser, **Echo** damped delay with ping-pong width and **Coil** spring-style reverb. Existing Hush, Squeeze, Lift, Copper, Gravel and Wool retain their IDs and parameters.

**Radio**, in Emulator, has three voices: **Telephone**, **Walkie** and **Radio**. Mode changes the filtering, saturation and illustration: handset, walkie-talkie or radio receiver. Controls: Mode, Tone, Drive, Noise, Mix, Output. Noise defaults to Off. The processed signal is mono; the dry part preserves stereo. This is a sound effect, not an actual receiver.

All five effects use the existing FX slots, bypass, copy/paste and project storage. The illustrations follow their controls. Echo time is in milliseconds; tempo sync is not included.

## Metronome

New projects and older projects without a stored metronome level start at **80%**. Change Project → Mod Settings → Quick → Metronome Volume, then **save the project**. Its level, including 0% or 100%, is restored when that project is loaded. It is not a card-wide preference. The mod restores the level through the native metronome once the audio engine is ready.

## Arrange recording

Supported Pads/Synth/WAV songs now use Arrange's own audio-frame timeline for ordinary MIDI recording, Overdub/Replace, audio capture, Count-in and MIDI/audio Loop Record. Capture follows Step/Linear tempo maps. Audio loop passes are cut at frame boundaries without accumulating rounding drift; Stop finishes a partial pass, and One pass closes at the loop end. Ordinary joint Synth MIDI + physical audio capture shares a start and an Undo transaction.

## Limits and validation

- Arrange remains beta. The playing plan stays fixed: **newly recorded passes, Overdub/Replace and recording Undo become audible after stopping and starting Play again**. Seamless publication of passes is unfinished.
- Combined MIDI + audio Loop Record is not enabled. Audio Loop mixes the selected inputs into one WAV per pass. Unsupported song sources retain the legacy backend.
- Mixdown/Stems still use the previous export path. Variable-tempo export remains blocked. Pre-roll ends on an audio-buffer boundary; the rest of the Seq128 removal is unfinished.
- The MPC Mix bridge is not integrated. No 1.4 port, VST host or Freeze/Bounce is included.
- Linear-transition crackle and Save/USB EIO are not claimed fixed.
- ARM/QEMU, sanitizers, DSP response/tail tests, recording tests, native archive callbacks and full preload/input-route checks provide software validation. This is not a claim of physical MPC Save/reopen, latency, CPU or audio acceptance for the final release.

Save projects with their WAV files and keep backups before opening them in stock firmware or older mods, which may discard newer metadata on save.

[Installation](INSTALL.md) · [Guide](USER_GUIDE-r32e1.md) · [Русский](RELEASE_NOTES-r32e1.ru.md) · [Español](RELEASE_NOTES-r32e1.es.md)
