# Install Am MOD r34 RC1 on Windows

The Windows installer is **[MPC-Sample-Mod-Installer.exe 1.7.2](https://github.com/AlekseyMalykh/am-mod/releases/download/installer-1.7.2/MPC-Sample-Mod-Installer.exe)**. Download it and the universal ZIP matching your installed MPC firmware: **[1.3.0.12](https://github.com/AlekseyMalykh/am-mod/releases/download/r34-rc1/am-mod-r34-rc1_1.3.zip)** or **[1.4.0.8 Legacy](https://github.com/AlekseyMalykh/am-mod/releases/download/r34-rc1/am-mod-r34-rc1_1.4.zip)**. Leave the ZIP compressed and select it locally; automatic latest skips this pre-release.

## Steps

1. Save your project and back up the card. Connect it through a reader, or use Project → SD Card Access and wait for its Windows drive.
2. Run MPC-Sample-Mod-Installer.exe. Select the correct SD drive and your downloaded mod ZIP, then Install and confirm the destination.
3. **Only for firmware 1.4:** when asked for local 1.3 firmware/application, select your official [MPC Sample 1.3.0 Updater.exe](https://cdn.inmusicbrands.com/akai/sample/MPC%20Sample%201.3.0%20Updater.exe). Install [7-Zip](https://www.7-zip.org/) first if selecting the EXE. The mod installer reads the archive; **do not run Akai's updater** or downgrade/flash the device. Alternatively select an extracted 1.3 update.img, ext4 image or the native MPC Sample application. The exact supported 1.3.0.12 app is verified.
4. Wait for backup, copying and verification. Completion is the final **`Done: r34-rc1_1.4 is on … Eject the card safely before removing it.`** line (1.3 packages say 1.3). Package OK, local-app verification and SampleBoot notices are intermediate, not a completed installation. Do not disconnect while it works; backing up a large autorun tree may take time. ERROR means failure.
5. Safely eject in Windows. For SD Card Access, then use B3 Disconnect → B3 Return on MPC. Restart and select **Am MOD r34 RC1 FW 1.3 / FW 1.4** in the existing menu. Plain cards use normal SD autorun confirmation. Verify Mod Settings → About.

## File names and boot menus

The file picker lists update.img as an example; installer 1.7.2 also accepts the official Windows 1.3 EXE through local 7-Zip. There is no need to rename update.img or copy it to the card root. The installer extracts the native **MPC-Sample-1.3.0.12**, without an extension, into the module. This is different from the update.img container; do not add .img or .exe to the extracted app.

Use the universal ZIP through the installer for plain autorun, SampleBoot, D.S.B Boot or mpc-boot-thingy. The installer preserves the detected menu and other modules. Destinations: autorun/; autorun/mods/AM-Mod-r34-rc1_1.x/; autorun/os/AM-Mod/; autorun/apps/am-mod/autorun/ respectively. The optional sampleboot ZIP is only for SampleBoot. Do not manually overwrite another menu's root autorun.

## Back up projects and settings

Copy the whole card including hidden files. At minimum retain **MPC-Sample/** (XPJ projects, associated *_[ProjectData] directories, Samples and persistent generated audio), **VST2 Plugins/** (or the old VST2-Plugins), the full **autorun/** tree and root metadata/config files. Hidden **.am-mod-*** settings are stored with the selected MPC-Sample/Projects directory. Internal-storage projects need a separate copy from the MPC.

By default installer backups are in **C:/Users/<user>/AM-Mod-Backups/<timestamp>/**. They preserve autorun and install metadata, not your projects/samples. Reinstall through the installer; formatting or deleting the boot menu is unnecessary.

## Black screen / incomplete log

If the log names r33a, the selected package is the older release, not r34. Without the final Done line completion is not established. An old-SampleBoot compatibility notice alone does not establish the black-screen cause. Do not change ROOT_FILES or delete projects/menus based only on that notice. Retain the full installer log, MPC OS and loader version, module selection, module Logs/ directory and SampleBoot last-boot.log if present. The cause of the reported black screen is not established by this guide.

[Подробно по-русски](INSTALL-r34-rc1.ru.md) · [Release](https://github.com/AlekseyMalykh/am-mod/releases/tag/r34-rc1)


**Installer 1.7.2:** immediate started/current-stage 1–5 status, backup/verification byte progress, current written file, elapsed time and activity indicator. Mutating controls are disabled while busy; successful installation ends with an explicit completion dialog. ZIP checking is asynchronous and does not itself install the mod.
