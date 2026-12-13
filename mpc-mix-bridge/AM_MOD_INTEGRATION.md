# AM Mod backend

This is a local integration fork of orrpunk-art/mpc-sample-bridge at
`ac855d3dde0743cb197eddc22f0e0a268211ff02`. The supplied ZIP SHA-256 is
`f4201f8e30c45477e553578271cc0193de3750c02600ff00d62f0a6e2f5abd56`;
its 65 files matched that upstream revision before integration changes.

`--features am-mod` selects the Legacy ELF 1.3.0.12 backend used by AM Mod on
OS 1.4. Do not select `firmware-1-4` for this Legacy executable.

The host registers the SDK module explicitly, forwards Sample-page painting,
physical main-volume observations and project invalidation, and owns the MIX
and ALSA callbacks. This profile emits no SDK constructor or exported ALSA
interposers. Pad capture wraps AM's existing route callback. Native return
mixing still uses the bridge's original output processing; physical routing,
effects order and level/latency require device validation.

The network worker obtains the host's USB-bound 8787 listener via SCM_RIGHTS
over `/run/mpc-trial-app/mpc-mix.sock`. The application retains PrivateNetwork.
Bridge state and the desired preference are separate; loading changes require
a user-controlled application restart. USB18 and the bridge are exclusive.

The archive does not contain the iPhone/iPad app, project-store or panel.
No 8789 service is installed. `saveSupported` and `sequenceClock` remain false
on this backend, and unsupported remote Chop navigation is disabled. Start
with the MPC Sample page and a real MAIN VOLUME event. End-to-end iOS audio,
connection, audio and control were confirmed by the owner on physical OS 1.4 with FIX3. Full reconnection and all client workflows still need hardware regression.

The SDK MIT licence and local patch notes are retained. The owner confirmed the upstream author's permission to publish the modified bridge binaries and sources with Am MOD on 13 December 2026. See [NOTICE](NOTICE.md); Am MOD's MIT licence does not relicense upstream bridge code. About and the bundle retain author links and credits.

Build/check: run `python3 research/verify_mpc_mix.py` from the AM Mod checkout
inside Ubuntu WSL, with Rust 1.97+ and the AArch64 GNU toolchain installed.
The real ARM preload and namespace tests are described in the MIX1 report.
