# Am MOD r33a — release notes

**Two builds: r33a_1.3 for OS 1.3.0.12; r33a_1.4 for OS 1.4.0.8.** Both retain the mixer, original effects and 16 Henry Skillz effects.

- OS 1.4 startup/USB support through a compatible Legacy 1.3 application; OS 1.3 is still supported separately.
- MPC Mix bridge: USB IPv4 setup/recovery, Sample-page updates and MAIN VOLUME observations, retained application sandbox and USB18 exclusivity. Huge thanks to [orrpunk-art](https://github.com/orrpunk-art): [MPC Mix app and guide](https://github.com/orrpunk-art/altstore).
- Arrange block-length preview, adjacent MIDI joins, paste extension, Piano Roll trim/repeat/offset; source assignments and supported parallel Pads/audio recording.
- Export: Mixdown, Stems without FX and Stems with FX first. Sequence, MIDI song and MIDI sequence moved to the bottom, disabled, labelled **Available in future releases**.
- Naming: Pads remains the default; **Input (K1): Pads / DATA** footer, native DATA ownership, full-field cursor repaint to remove the old caret residue.
- Step Edit B3 confirmation and startup handoff/splash improvements.
- Firmware-free public ZIPs and installer **1.7.0** with verified local firmware extraction. Boot title **Am MOD r33a · FW 1.3 / FW 1.4**.

**Verification:** six ARM naming/Song checks (normal/UBSan), four arrangement suites, full preload constructor on both rootfs profiles, host/kernel/profile acceptance and refusal, HTTP/WebSocket and systemd service checks. The OS 1.3 VM boots the actual MPC application; default Pads, K1 DATA/Pads and dry/wet naming stability were checked with the actual name dialog visible. User confirmed connection, audio and control with FIX3 on physical OS 1.4. Latest r33a cursor changes and the full physical regression matrix remain unconfirmed; save/load roundtrip was not part of this VM check. Public packaging and installer checks are recorded in the attached verification file.

**Limits:** pre-release; Arrange/recording beta; no variable-tempo export, seamless new-pass playback, native application-1.4 port, 8789/project-store or remote Chop navigation. Keep an older working version and project backups.

[Install](INSTALL.md) · [USB / MPC Mix](USB_GUIDE.md) · [Full overview](../README.md) · [Henry Skillz](https://github.com/Holla-Back-Entertainment/hs-mpc-plugins) · [Video](https://www.youtube.com/shorts/jNHb4EHNuc0)

[Detailed mixer, effects, Arrange and sampling reference](USER_GUIDE-r32e.md) — r33a changes above take precedence.
