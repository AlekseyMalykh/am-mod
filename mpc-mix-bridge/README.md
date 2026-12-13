# MPC Sample Bridge

Standalone Rust bridge for the Akai MPC Sample: HTTP/WebSocket control, pad audio, insert returns, Master processing transport, waveforms and sample editing.

This repository contains the current bridge sources and its patched SDK dependency. It starts with a new Git history. The iOS/iPadOS app, web UI, effects plug-ins, project-store service, control panel, firmware images and SD release packages are not included.

## Layout

- `bridge/`: bridge library, firmware integration, protocol and embedded unit tests.
- `bridge/src/bin/demo.rs`: synthetic local server for client development without an MPC.
- `vendor/mpc-sample-sdk/`: patched SDK 0.7.4 required by the firmware build.
- `scripts/`: ARM64 cross-build script and Zig linker wrapper.
- [API](docs/API.md): entry points and protocol implementation references.

The crate and output retain their existing names (`mpc-chop-bridge` and `libmpc_chop_bridge.so`) for compatibility.

## Local development

Install Rust 1.97 or later. Run from the repository root:

```sh
cargo test --locked -p mpc-chop-bridge
cargo run --locked -p mpc-chop-bridge --bin chop-demo
```

The demo listens on `127.0.0.1:8787`. In another terminal:

```sh
curl --fail http://127.0.0.1:8787/api/health
curl --fail http://127.0.0.1:8787/api/state
```

The demo generates synthetic sample metadata and waveforms. It does not emulate firmware hooks or audio streaming. No client UI is required to build or test the bridge.

## Firmware library

Install Zig and Python 3, then add the Rust target:

```sh
rustup target add aarch64-unknown-linux-gnu
sh scripts/build-bridge.sh
MPC_FIRMWARE=1.4.0.8 sh scripts/build-bridge.sh
```

The default firmware profile is `1.3.0.12`. Outputs are:

- 1.3: `target/aarch64-unknown-linux-gnu/release/libmpc_chop_bridge.so`
- 1.4: `.artifacts/firmware-1.4.0.8-target/aarch64-unknown-linux-gnu/release/libmpc_chop_bridge.so`

These commands build the library only. Loading it into the MPC application requires a separate compatible SDK loader and device setup; this repository does not install or restart anything on a device.

The existing opt-in `sd-chop-editor` feature enables the SD workstation profile. To build that profile without the rest of the application:

```sh
CARGO_TARGET_AARCH64_UNKNOWN_LINUX_GNU_LINKER="$PWD/scripts/zig-linker.sh" \
  cargo build --locked --release --target aarch64-unknown-linux-gnu \
  -p mpc-chop-bridge --lib --features sd-chop-editor
CARGO_TARGET_AARCH64_UNKNOWN_LINUX_GNU_LINKER="$PWD/scripts/zig-linker.sh" \
  cargo build --locked --release --target aarch64-unknown-linux-gnu \
  -p mpc-chop-bridge --lib --features sd-chop-editor,firmware-1-4
```

Use the profile matching the exact firmware version. A successful host test or cross-build does not establish physical-device compatibility.

## Third-party code

The vendored [mpc-sample-sdk](https://github.com/ioma8/mpc-sample-sdk) by Jakub Kolcar is MIT licensed; its [license](vendor/mpc-sample-sdk/LICENSE) and [local patch notes](vendor/mpc-sample-sdk/MPCMIX-PATCH.md) are retained. The SDK license applies to that dependency; no new license is granted for the bridge code by this extraction.
