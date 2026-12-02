# Am MOD r32c

**Аранжировщик, совместная MIDI/аудиозапись, микшер, Synth и эффекты для Akai MPC Sample.**

[English](README.md) · [Русский](README.ru.md) · [Español](README.es.md) · [r32c](https://github.com/AlekseyMalykh/am-mod/releases/tag/r32c)

Firmware **1.3.0.12**. SD-card application, running in RAM; no firmware flashing. Boot without the mod card to return to stock firmware.

## Изменения r32c

Независимые MIDI-паттерны, запуск от жёлтого курсора, Add track, цвета с образцами, live mute и прямые WAV-регионы без служебных пэдов. Исправлены переходы рекордера, мониторинг Mic после Synth и K-параметры 16 Levels. Добавлены четыре DSP Am MOD и 16 Henry Skillz FX.

[Полный список изменений](docs/RELEASE_NOTES-r32c.ru.md) · [Arrange](docs/ARRANGE_GUIDE.ru.md) · [Дальнейшие планы](docs/REMAINING_PLANS.ru.md)

![Arrange](docs/media/r32/arrange-r32.png)

## Henry Skillz FX

**Спасибо Henry Skillz за разрешение использовать его эффекты в Am MOD!** [Henry Skillz / hs-mpc-plugins](https://github.com/Holla-Back-Entertainment/hs-mpc-plugins).

![16 Henry Skillz FX](docs/media/r32c/henry-skillz-fx.png)

Рабочие отрисовщики, тестовый PCM, заменённый шрифт; это не фотография MPC. Все 16 эффектов входят в пакет. DSP автора не менялся; приватные исходники не публикуются. [NOTICE](NOTICE.md).

## Установка

Сделайте копию проектов и карты. Скачайте `am-mod-r32c.zip` и установщик из релиза; на macOS/Linux используйте Python-установщик. Выберите ZIP и карту: установщик определит обычную карту, SampleBoot, D.S.B или mpc-boot-thingy. Не заменяйте корневой autorun загрузочного меню вручную. Безопасно извлеките карту и перезагрузите MPC. Используйте exFAT и ASCII-метку тома, например MPC. Установщик сохраняет резервную копию autorun, но не проектов.

[Установка и восстановление](docs/INSTALL.ru.md) · [Bootloaders](docs/BOOTLOADERS.md)

## Arrange за шесть шагов

1. Song при остановленном транспорте → **Shift+B1**.
2. DATA выбирает время, фейдер — строку; пэд секвенции вставляет независимый блок сразу.
3. **Play** — с начала; **Shift+Play** — от жёлтого курсора. При Loop старт — начало окна цикла.
4. **Shift+Note Repeat** → Tracks; DATA на **+ Add track** создаёт дорожку. Erase удаляет выбранную дорожку сразу; Shift− отменяет.
5. **Seq Rec** → источники/назначения → Play: Synth MIDI и аудио пишутся вместе. Stop/Seq Rec заканчивает дубль; B3 сворачивает рекордер.
6. Остановите транспорт для открытия блока. **Shift+B1** в Arrange — экспорт. Сохраните проект вместе с WAV.

## Руководства

| Область | Документация |
|---|---|
| Arrange | [Controls, recording, colours, Loop](docs/ARRANGE_GUIDE.ru.md) |
| Piano Roll | [Write, notes, K, selection](docs/PIANO_ROLL_CONTROLS.ru.md) |
| Sample/Seq recording | [Auto / Button, pads, Routing](docs/SAMPLE_RECORD_START.ru.md) |
| Synth | [Synth guide](docs/SYNTH_GUIDE.ru.md) |
| Mixer / FX | [Gallery](docs/FX_GALLERY.md), [K controls](docs/FX_KNOB_LAYOUT.ru.md), [new DSP](docs/ADVANCED_FX.ru.md), [HS](docs/HENRY_SKILLZ_BUNDLE.ru.md) |
| USB | [USB guide](docs/USB_GUIDE.ru.md) |
| Troubleshooting | [Feedback](docs/FEEDBACK.ru.md), [known limits](docs/KNOWN_ISSUES.ru.md) |

Knob FX opens Mixer during Song/Arrange playback; B1 Exit returns. USB defaults to Stereo Master; Mod Settings → Quick → USB audio → Master + A–H plus restart enables 18 channels. SD Card Access stops sound while sharing the card. Logs are in `Logs/` inside the mod directory; the installer can collect a bug report.

## Статус и планы

Arrange и запись в Arrange — бета. Пройдены программные проверки host/ARM/QEMU/UBSan; итоговая r32c ещё требует проверки на физическом MPC. Старые версии могут потерять новые поля проекта при пересохранении. Пределы: 32 дорожки/паттерна, 512 блоков, 128 тактов, 256 MiB декодированного аудио без streaming. Overdub, несколько независимых Synth, автоматизация и VST — в планах.

[Дальнейшие планы](docs/REMAINING_PLANS.ru.md) · [CHANGELOG](CHANGELOG.md) · [Build](docs/BUILD.md) · [LICENSE](LICENSE)

Unofficial project, not affiliated with Akai/inMusic. Thanks to Leusha, Henry Skillz, D.S.B, SampleBoot, Virtual MPC Sample and the community. Third-party components retain their own terms: [NOTICE](NOTICE.md).
