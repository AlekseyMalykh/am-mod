# Installing Am MOD r33a

[English](INSTALL.md) · [Español](INSTALL.es.md) · [Русский](INSTALL.ru.md)

Choose the package for the firmware already installed on your MPC Sample. This mod does not update firmware.

1. Back up the entire SD card, including projects and samples. Use exFAT, or experimental FAT32 (files below 4 GiB), with an ASCII volume label such as `MPC`.
2. Download `am-mod-r33a_1.3.zip` for OS **1.3.0.12**, or `am-mod-r33a_1.4.zip` for OS **1.4.0.8**. Use **installer 1.7.0** and a local ZIP; its automatic latest-release download may still select the previous stable release while r33a is a pre-release.
3. Connect the card reader, or use **Project → SD Card Access** and wait for the computer drive. Select the correct card, ZIP and Install in the installer.
4. On OS 1.4, when prompted select your own **1.3.0.12 `update.img`, extracted ext4 filesystem or `MPC Sample` application**. A Windows updater EXE can be read if local 7-Zip is installed; it is never executed. Otherwise extract `update.img` with 7-Zip first. The exact application fingerprint must match. Nothing is downloaded or flashed. Public ZIPs contain no Akai application. OS 1.3 uses the verified app already installed on the MPC.
5. The installer backs up autorun on the computer, preserves the detected loader and other mods, copies and verifies the payload. This backup does not replace a project backup. Do not disconnect during copying.
6. Safely eject the card in the computer OS. With SD Card Access, then use **B3 Disconnect → B3 Return**. Restart the MPC and select the correct **Am MOD r33a · FW 1.3 / FW 1.4** entry. Verify **Project → Mod Settings → About**.

| Card / Карта / Tarjeta | Destination |
|---|---|
| Direct autorun | `autorun/` |
| SampleBoot | `autorun/mods/AM-Mod-r33a_1.x/` |
| D.S.B Boot | `autorun/os/AM-Mod/` |
| mpc-boot-thingy | `autorun/apps/am-mod/autorun/` |

The OS 1.4 build runs the compatible 1.3 application in a Legacy environment, not the native 1.4 app. A package for the wrong firmware/kernel refuses startup. Keep your previous working mod and separate project copies. Stock firmware and older mods may drop newer project fields when resaving.

**Manual installation:** `sampleboot-r33a_1.x.zip` is only for an existing SampleBoot card; copy its `autorun/mods/` module without replacing the loader. On OS 1.4 you must also supply the verified local application as `MPC-Sample-1.3.0.12` inside that module. Prefer the installer. Never extract a normal `am-mod-*.zip` over a bootloader's root autorun.

```sh
python mpc_mod_installer.py install am-mod-r33a_1.4.zip --card E: --legacy-app /path/to/update.img
```

Application 1.3.0.12 SHA-256: `b6584cba76e416e432ad202509099d34373dc2c3d6a8fb625f5678bf0193b508`.

[USB / MPC Mix](USB_GUIDE.md) · [Am MOD r33a](../README.md)
