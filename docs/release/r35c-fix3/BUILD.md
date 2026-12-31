# Build Am MOD r35c-fix3

Use Linux with Python 3 and the AArch64 GNU GCC/G++ 13.3 toolchain. Each mod ZIP includes the complete library inputs. From the extracted ZIP directory run

```sh
python3 SOURCE/exact-library/build_r35c-fix3.py SOURCE/exact-library/sd-mod-session SOURCE/exact-library/build-plan.json build-r35c-fix3
```

For a Git checkout, copy the three headers from docs/release/r35c-fix3/generated to sd-mod-session/build and use docs/release/r35c-fix3/build_r35c-fix3.py with sd-mod-session and docs/release/r35c-fix3/build-plan.json. Compare the library hash with RELEASE_VERIFICATION.json. Physical tests are pending.
