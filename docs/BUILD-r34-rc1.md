# Building r34 RC1

The functional source matches the frozen installed ArrangeAudio5 source. The version macro is r34-rc1. All 179 translation units are rebuilt and linked; no object files are reused. A second independent object set is compiled and its library compared byte for byte on the same source path/toolchain. Reports record the result and exact compiler version. This is not a claim of path-independent reproducibility.

SOURCE/exact-library/sd-mod-session contains the exact source and generated headers, including .inc files. baseline.json records the verified Audio5 commands/source hashes; build.json records the RC commands/dependencies/output; reproduce-build.json records the second build. Do not use the older development checkout as the binary source.

Prerequisites: Python 3, Linux/WSL, AArch64 GCC/G++ and binutils, pthread/dl/m development libraries. For tests additionally provide your own lawful MPC 1.3.0.12 app and prepared firmware 1.3/1.4 QEMU rootfs. Firmware and external plugin fixtures are deliberately not distributed.

To rebuild the library after extracting the ZIP, create a new empty candidate directory CANDIDATE, copy SOURCE/exact-library/sd-mod-session into CANDIDATE/source/sd-mod-session, and copy SOURCE/exact-library/baseline.json into CANDIDATE/baseline.json. Then run:

```sh
python3 SOURCE/release-tools/build_r34_rc1.py --candidate /absolute/CANDIDATE
python3 SOURCE/release-tools/build_r34_rc1.py --candidate /absolute/CANDIDATE --reproduce
```

Both builds refuse to reuse an existing object directory. Check source/compiler hashes against the bundled proof. Debug information includes the source path, so builds in a different path may differ even with the same functional code.

Release tests use the prepared local workspace, stock/native/QEMU fixtures and the two rootfs. The original controlled fixture paths are visible in SOURCE/release-tools. MPC_STOCK_APP must identify the owner's local verified 1.3 application for the live PCM test. Initial missing-variable invocation was retained as suite-live-invocation-error.log; the corrected final run and ready-suites.json record the actual result. QEMU/native service fixtures do not establish real hardware audio timing or physical USB interoperability.

Packaging is performed by package_r34_rc1.py against the verified Audio5 private package and prior firmware-free r33a legal/source bundles. Those local build inputs are not shipped. The proprietary application is removed; the installer requests the owner's local app for firmware 1.4. Third-party binaries are checked byte for byte against their previously distributed provenance/licence bundles.

Windows installer 1.7.1: Python 3.12/PyInstaller, onefile windowed build from INSTALLER/mpc_mod_installer.py. Its unit tests use disposable directories and do not access a physical card. Read RELEASE_VERIFICATION.json and HARDWARE_ACCEPTANCE.md before final promotion.
