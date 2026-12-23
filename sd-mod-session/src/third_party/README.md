# External plugin ABI headers

- `clap/`: MIT, free-audio/clap commit
  `e0657772aac32bb40ab383d9bc2e342ee77aab6a`. License retained in
  `clap/LICENSE` and headers. Headers only; no plugin binaries.
- `mpc_vst2_abi.h`: MIT clean-room VST2 binary interface description from
  inMusic `mpc-plugin-builder-sdk`. Original header SHA-256:
  `470da1cf9b615b26d6752876e2097c14106fa1a6f665c0fb11a5035f24a1ac07`.
  Contains no Steinberg SDK source. Original comments and SPDX retained.

These are the same headers used by the earlier verified ARM64 isolated
Minicosm/MoonBass probe. No third-party install scripts are run.
