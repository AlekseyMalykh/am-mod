#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
export CARGO_TARGET_AARCH64_UNKNOWN_LINUX_GNU_LINKER="$PWD/scripts/zig-linker.sh"
case "${MPC_FIRMWARE:-1.3.0.12}" in
    1.3.0.12) features=firmware ;;
    1.4.0.8)
        features=firmware-1-4
        export CARGO_TARGET_DIR="${CARGO_TARGET_DIR:-$PWD/.artifacts/firmware-1.4.0.8-target}"
        ;;
    *) echo "Unsupported MPC_FIRMWARE: $MPC_FIRMWARE" >&2; exit 1 ;;
esac
cargo build --locked --release --target aarch64-unknown-linux-gnu -p mpc-chop-bridge --lib --features "$features"
