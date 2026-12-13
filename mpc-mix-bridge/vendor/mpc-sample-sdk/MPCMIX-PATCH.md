This source is from the MIT-licensed mpc-sample-sdk 0.7.4 crate. See LICENSE.

MPC Mix keeps a separate scratch buffer and guard for the MPC Sample's stereo
44.1 kHz USB monitor (24-frame ALSA period). The internal output and USB
monitor can wait in ALSA concurrently without bypassing the other's mix tap.
The main output keeps providing the SDK's output history and metering.

A paired control surface can assign MAIN VOLUME to the final playback gain.
Both writers apply it to their existing PCM buffers after the output callback.
Reads for Master processing and metering precede this gain. While the monitor
owns the gain, a writer that cannot safely process a buffer returns an error
without sending unattenuated audio.

The browser tap carries a scoped compiler lint allowance for the existing
firmware-specific open ABI because local Cargo patches do not cap dependency
lints the way registry builds do.
