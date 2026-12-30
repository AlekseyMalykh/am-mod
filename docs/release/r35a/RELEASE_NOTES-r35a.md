# Am MOD r35a Atlas5

**Akai MPC Sample FW 1.4.0.8 Legacy** · [Windows installer](https://github.com/AlekseyMalykh/am-mod/releases/download/r35a/MPC-Sample-Mod-Installer.exe) · [Universal ZIP](https://github.com/AlekseyMalykh/am-mod/releases/download/r35a/am-mod-r35a_1.4.zip) · [SampleBoot ZIP](https://github.com/AlekseyMalykh/am-mod/releases/download/r35a/sampleboot-r35a-Atlas5_1.4.zip)

Use one ZIP. Back up your projects and supply your own local Akai 1.3.0.12 application to the installer. For MPC firmware 1.3.0.12 use [r34c](https://github.com/AlekseyMalykh/am-mod/releases/tag/r34c).

**[Complete kit / Мод, гранулятор и инструкции одним архивом](https://github.com/AlekseyMalykh/am-mod/releases/download/r35a/r35a-release-kit.zip)**

## AM Grain 0.1.1

[Download the ARM64 granular effect](https://github.com/AlekseyMalykh/am-mod/releases/download/r35a/AM-Grain-0.1.1-mpc-arm64.zip) · [Installation and controls in Russian and English](https://github.com/AlekseyMalykh/am-mod/releases/download/r35a/AM-Grain-INSTALL.md) · [Plugin source](https://github.com/AlekseyMalykh/am-mod/releases/download/r35a/AM-Grain-0.1.1-source.zip)

Install the plugin separately. Copy its **VST2 Plugins** folder to the SD root, then restart Am MOD and select AM Grain in Mixer → FX.

## Guides / Инструкции

[Русский · 75 страниц](https://github.com/AlekseyMalykh/am-mod/releases/download/r35a/Am-MOD-r35a-RU.pdf) · [English](https://github.com/AlekseyMalykh/am-mod/releases/download/r35a/Am-MOD-r35a-EN.pdf) · [Español](https://github.com/AlekseyMalykh/am-mod/releases/download/r35a/Am-MOD-r35a-ES.pdf) · [Установка и откат](https://github.com/AlekseyMalykh/am-mod/releases/download/r35a/INSTALL.ru.md) · [SHA-256](https://github.com/AlekseyMalykh/am-mod/releases/download/r35a/SHA256SUMS)

The PDF guides cover r35a. The Russian edition includes the illustrated Atlas supplement. The latest engine changes are covered below.

## Changes

- Arrange adds track labels, faster WAV playback at loop boundaries and lower CPU use for overlapping clips. Stale prepared audio is released when switching projects.
- Freeze can resume interrupted project copies when the source, complete staging file and existing prefix match.
- In Events and Steps, **Shift + B1** toggles step preview. In Sample, press **Stop + Chop**, then **B2** for a key estimate. Play a phrase with several notes. B3 resets the estimate.
- Updated FX illustrations, K3 category selection, Pad Bank resets in HS Heat and Synth Solo routing.

## Что изменилось

- В Arrange появились подписи дорожек. Ускорена обработка WAV при наложении клипов и переходе через конец петли. При смене проекта освобождается подготовленный звук.
- При повторном сохранении Freeze недостающая часть WAV дописывается только при совпадении исходника, полной временной копии и записанного начала файла.
- **Shift + B1** в Events и Steps включает прослушивание шагов. В Sample нажмите **Stop + Chop → B2** и сыграйте фразу для оценки тональности. B3 сбрасывает анализ.
- Обновлены иллюстрации эффектов. Исправлены выбор категории через K3, сброс ручек HS Heat через Pad Bank и маршрутизация Synth Solo.

**Проверка / Testing** — PCM matched Atlas4 byte for byte in the host and ARM comparison suites. QEMU UI and installation checks passed. Physical boot and sustained load remain unverified. Under full CPU saturation the host still missed some audio deadlines. Сохраните резервную копию проектов. Аппаратная проверка и длительный тест под нагрузкой ещё предстоят.
