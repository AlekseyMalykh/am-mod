# USB audio and MPC Mix — r33a

**MPC Mix:** huge thanks to [orrpunk-art](https://github.com/orrpunk-art). [App, downloads and installation instructions](https://github.com/orrpunk-art/altstore).

1. Install the iPhone/iPad app following the author's guide.
2. Open **Project → Mod Settings → Quick** in Am MOD. Select **USB Stereo**, enable **MPC Mix**, then restart the MPC.
3. Connect a data-capable USB cable and permit local-network access in the app. Open **Sample** and move **MAIN VOLUME** once to initialise the observed level.
4. If the app shows “Waiting for MPC”, check cable, local-network permission, enabled Mix setting and that the MPC was restarted after changing profiles. Save your project before restarting.

There are three profiles: Stereo / Mix Off, Stereo / Mix On, USB18 / Mix Off. USB18 and MPC Mix cannot run together. The bridge uses USB IPv4 192.168.155.1 and port 8787; no port 8789 service is provided. OS 1.3 uses the matching named USB18 module; OS 1.4 uses its own native UAC2 profile. Channel-name improvements remain pending. Do not copy a kernel module between firmwares.

**SD Card Access:** connect the computer, save, open **Project → SD Card Access → Connect**, then wait for its drive. Copy files, safely eject in the computer OS, and use **B3 Disconnect → B3 Return**. The transfer screen is expected while storage is shared. Sharing the card temporarily suspends the app/audio bridge; stop app playback before the transfer. Reconnect/restart the app as needed afterwards. Keep project backups.

[Installation](INSTALL.md) · [Guide](USER_GUIDE-r33a.md) · [Español](USB_GUIDE.es.md) · [Русский](USB_GUIDE.ru.md)
