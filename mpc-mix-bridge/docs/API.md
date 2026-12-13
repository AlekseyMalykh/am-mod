# Bridge API

The firmware server binds to `192.168.155.1:8787` on the USB network. The synthetic demo binds to `127.0.0.1:8787`. Other bind addresses are rejected. The server has no authentication and is intended for the USB connection or local development.

Capabilities depend on the firmware profile and the running session. Read `/api/state` before using optional routes and use the current `sessionId`, pad index and sample ID. Treat changed sessions or sample assignments as new targets.

## Entry points

| Method | Path | Purpose |
| --- | --- | --- |
| GET | `/api/health` | Health and API version |
| GET | `/api/state` | Snapshot, session and capability flags |
| WS | `/api/events` | State snapshots and heartbeats |
| GET | `/api/wave/{session}/{pad}/{sample}/{start}/{end}` | Detailed waveform |
| GET | `/api/pcm/{session}/{pad}/{sample}/{start}/{end}` | S16LE sample window |
| WS | `/api/pad-audio/{session}/{pad}/{sample}` | Pad audio and wet returns |
| WS | `/api/pad-insert/{session}/{pad}/{sample}` | Pad insert audio |
| WS | `/api/pad-record/{session}/{pad}/{sample}` | Pad recording stream |
| WS | `/api/pad-level/{session}/{pad}/{sample}` | Control-only pad attenuation |
| WS | `/api/master-insert/{session}` | Master insert audio |
| GET | `/api/master-spectrum/{session}` | Master spectrum PCM windows |
| GET | `/api/sequence-clock/{session}` | Supported sequence clock |
| GET | `/api/audio-timing` | Audio transport counters |
| POST | `/api/master` | Master level and EQ settings |
| POST | `/api/mixer-solo` | Session-scoped solo selection |
| POST | `/api/markers` | Guarded marker editing |
| GET | `/api/commands/{requestId}` | Queued command result |
| POST | `/api/chop/open`, `/api/chop/close` | Native Chop navigation |
| POST | `/api/chop/method`, `/api/chop/fine` | Native sample controls |
| POST | `/api/smpl` | Native sample point controls |

Firmware-only routes are unavailable in the synthetic demo. Check advertised capabilities rather than assuming a route is supported. Stock project saving, an external project store, application UI and proxy APIs are separate from this bridge.

## Protocol sources

The implementation is the authoritative reference for request fields, limits and negotiated audio modes:

- [server.rs](../bridge/src/server.rs): HTTP routing, origin checks, WebSocket upgrade and responses.
- [model.rs](../bridge/src/model.rs): snapshots, capabilities, targets and command validation.
- [write.rs](../bridge/src/write.rs): marker request validation and queue semantics.
- [pad_audio.rs](../bridge/src/pad_audio.rs): pad transport, headers, PCM modes and negotiation.
- [master_stream.rs](../bridge/src/master_stream.rs): Master packet format and flags.
- [pad_playout.rs](../bridge/src/pad_playout.rs) and [returns.rs](../bridge/src/returns.rs): return scheduling and fallback.
- [firmware.rs](../bridge/src/firmware.rs): firmware hooks, source selection and native command execution.

Default audio packets contain an eight-byte little-endian header (sequence and acknowledgement) followed by 512 stereo S16LE frames at 44.1 kHz. Optional headers negotiate shorter blocks, source-frame timestamps and compact formats. Follow the specific stream implementation for reply layout; optional source timestamps are not part of the default reply header.

Native editing depends on its existing write gate (`MPC_CHOP_WRITES=1` or the opt-in `sd-chop-editor` feature). Edits affect current project state; persistence requires the stock MPC Save workflow. Building the library never enables writes on a running device.
