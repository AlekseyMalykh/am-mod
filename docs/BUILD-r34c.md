# Rebuild Am MOD r34c

The archive contains the library sources, generated headers and the build plan under `SOURCE/exact-library/`. Use Linux or WSL with Python 3 and AArch64 GNU GCC/G++ 13.3.0. From the extracted package directory run:

```sh
python3 SOURCE/exact-library/build_r34c.py \
  SOURCE/exact-library/sd-mod-session SOURCE/exact-library/build-plan.json build-r34c
```

The build produces `phone-input.so`, `boot-splash-1.3`, `boot-splash-1.4` and `build-verification.json`. The compile plan pins all source and generated header hashes. Compare the output fingerprints with `RELEASE_VERIFICATION.json`. The runtime support binaries and boot scripts are derived from the verified RC3 layouts. Their source and license notices are included with the package.
