# Am MOD r32e

**Mixer, effects, Synth and arranger for Akai MPC Sample.**

[English](README.md) · [Русский](README.ru.md) · [Español](README.es.md) · [Download r32e](https://github.com/AlekseyMalykh/am-mod/releases/tag/r32e)

Firmware **1.3.0.12**. Runs from SD in RAM, without firmware flashing. Boot without the mod card to return to stock.

Step/Linear tempo maps, independent Arrange playback, Continue inside Loop and six guitar pedals. Steps fixes cover flashing colours, time navigation and chop insertion; fine sequence length and keyboard shortcuts are restored/reorganised.

[Release notes](docs/RELEASE_NOTES-r32e.md) · [r32e user guide](docs/USER_GUIDE-r32e.md)

| Control | r32e |
|---|---|
| Steps: K1 / Shift+K1 | 1, 2, 4, 8…128 bars / exact 1…128 |
| Steps/Events: Stop+DATA | Left: start; right: final step |
| Steps/Events: Stop+Play | Audition without starting transport |
| Seq: Shift+K1 / Shift+K3 | Native Bars / sequence colour |
| Mod Settings → Quick | Metronome volume, 0…100% |
| Arrange: hold Tempo | Tempo map |

## Mixer

![Mixer r32e](docs/media/r32e/mixer-r32e.png)

## Am MOD FX + Guitar

Dynamic EQ · Multiband Compressor · Space Verb · De-esser.

**AM Hush · Squeeze · Lift · Copper · Gravel · Wool**.

![Am MOD DSP and pedals](docs/media/r32e/own-fx-r32e.png)

## Henry Skillz FX

**Thank you Henry Skillz for permission to bundle all 16 effects!** Author DSP is unchanged; private sources are not published. [Henry Skillz](https://github.com/Holla-Back-Entertainment/hs-mpc-plugins). [NOTICE](NOTICE.md).

![16 Henry Skillz effects](docs/media/r32c/henry-skillz-fx.png)

## Arrange

![Arrange](docs/media/r32/arrange-r32.png)

Mixer: A–H, Master, separate Synth/input channels, routing and up to four FX per chain. Knob FX opens it; B1 Exit returns. Open Arrange from stopped **Song → Shift+B1**. Fader selects track, DATA time, sequence pads insert. **Play** starts at the beginning/Loop left edge; **Shift+Play** at the cursor, including inside Loop.

Illustrations use production painters, fixture data and a substitute font, not device photographs. Mixer/original FX were rebuilt from current code; Henry Skillz/Arrange galleries are retained from earlier versions and do not show the new tempo editor. [Image provenance](docs/media/r32e/provenance.json).

## Install and status

Back up projects and the card. Select the r32e ZIP and card in the installer, safely eject and restart the MPC. Keep a boot menu's root autorun intact. [Install](docs/INSTALL.md) · [USB](docs/USB_GUIDE.md).

The author tested the latest fixes on the MPC. Arrange and its recorder remain beta. Variable-tempo export is unavailable; see [limits](docs/RELEASE_NOTES-r32e.md#limits-and-status) and [validation status (RU)](docs/RELEASE_READINESS-r32e.ru.md).

Next: independent recording/export, audio-block editing and multi-Synth controls, then automation.

[CHANGELOG](CHANGELOG.md) · [Build](docs/BUILD.md) · [LICENSE](LICENSE) · [NOTICE](NOTICE.md)

Unofficial project, not affiliated with Akai/inMusic. Thanks to Leusha, Henry Skillz, bootloader authors, Virtual MPC Sample and the community.
