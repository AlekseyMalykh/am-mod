# Am MOD r34 RC1

Микшер, эффекты, синтезаторы, запись и самостоятельный Arrange для **Akai MPC Sample**. Запуск с SD, работа приложения в RAM, без перепрошивки MPC. Отдельные пакеты для **1.3.0.12** и **1.4.0.8 Legacy**.

[Русский](README.ru.md) · [English](README.md) · [Español](README.es.md)

## Скачать

**[Установщик Windows 1.7.2](https://github.com/AlekseyMalykh/am-mod/releases/download/installer-1.7.2/MPC-Sample-Mod-Installer.exe)** · **[Все файлы релиза](https://github.com/AlekseyMalykh/am-mod/releases/tag/r34-rc1)**

| ОС вашего MPC | Основной ZIP для установщика | Дополнительно только для SampleBoot |
|---|---|---|
| **1.3.0.12** | **[Скачать для 1.3](https://github.com/AlekseyMalykh/am-mod/releases/download/r34-rc1/am-mod-r34-rc1_1.3.zip)** | [SampleBoot 1.3](https://github.com/AlekseyMalykh/am-mod/releases/download/r34-rc1/sampleboot-r34-rc1_1.3.zip) |
| **1.4.0.8 Legacy** | **[Скачать для 1.4](https://github.com/AlekseyMalykh/am-mod/releases/download/r34-rc1/am-mod-r34-rc1_1.4.zip)** | [SampleBoot 1.4](https://github.com/AlekseyMalykh/am-mod/releases/download/r34-rc1/sampleboot-r34-rc1_1.4.zip) |

[Python-установщик](https://github.com/AlekseyMalykh/am-mod/releases/download/installer-1.7.2/mpc_mod_installer.py) · [Полный комплект, около 103 MiB](https://github.com/AlekseyMalykh/am-mod/releases/download/r34-rc1/r34-rc1-release-kit.zip) · [SHA-256](https://github.com/AlekseyMalykh/am-mod/releases/download/r34-rc1/SHA256SUMS)

Скачайте установщик и ZIP именно под вашу ОС; в установщике выберите локальный ZIP. Автоматический `latest` пока выбирает стабильный выпуск и не выбирает этот RC. Для ОС 1.4 нужен собственный локальный файл Akai 1.3.0.12: установщик проверит его. В загрузках нет приложения Akai, прошивки, заводских звуков или коллекции сторонних плагинов.

**RC1 — предрелиз.** Программные проверки прошли; полная аппаратная приёмка, пять холодных запусков и длительный тест ещё впереди. Сохраните рабочий мод и копии проектов. [Описание RU](docs/RELEASE_NOTES-r34-rc1.ru.md) · [English](docs/RELEASE_NOTES-r34-rc1.md) · [Приёмка на MPC](docs/HARDWARE_ACCEPTANCE-r34-rc1.ru.md)

![Am MOD r34 RC1](docs/media/r34-rc1/r34-rc1-cover.png)

**[Пошаговая установка в Windows: EXE, файл Akai 1.3, завершение и резервная копия](docs/INSTALL-r34-rc1.ru.md)**

## Arrange и работа с аудио

- Независимые Play и экспорт без использования пользовательской Seq128 как служебной секвенции.
- Редактор Start/End, Gain, Warp/Pitch, Reverse, Normalize и фейдов: предпрослушивание, автоприменение, Chop и Undo/Redo.
- Полосы наложений, выбор блока под курсором и кривые кроссфейдов.
- Combine разных WAV одной дорожки в новый файл: позиции, паузы и перекрытия сохраняются; оригиналы не перезаписываются.
- Сохранение аудиоблока отдельным сэмплом Internal/SD и назначение на свободный пэд.
- Freeze MIDI пэдов/Synth и пакетный Freeze; исходный MIDI сохраняется, WAV переносятся в ProjectData при Save/Save As.

![Выбор перекрывающихся блоков](docs/media/r34-rc1/overlap-picker.png)

## Synth: встроенный и внешние инструменты

**AM Synth**: два осциллятора, Sub/Noise, фильтр и огибающие, LFO, Unison/Detune/Spread, Glide и velocity. На экране Synth нажмите **Shift+DATA**, выберите AM Synth или внешний инструмент и подтвердите **DATA**. Дорожки и MIDI-блоки Arrange могут использовать независимые экземпляры и состояния.

Играйте через Keys/16 Levels или MIDI. **B3 — Hold note**, **Shift+B3 — оболочка/параметры внешнего инструмента**. Для записи доступны **Synth MIDI** и **Synth Audio**; готовую MIDI-партию можно перевести в аудио через Freeze. Сохраняются назначения и состояния поддерживаемых инструментов. [Подробное управление](docs/RELEASE_NOTES-r34-rc1.ru.md#синтезаторы-и-инструменты-arrange)

## Внешние плагины с SampleMods

Поддержаны совместимые **ARM64 VST2/CLAP эффекты и инструменты** с **[SampleMods](https://samplemods.com/)** — [Knob FX](https://samplemods.com/knob-fx/) и [Plugins](https://samplemods.com/plugin/). Поместите целые папки MPC/ARM64-плагинов с ресурсами в **`SD:/VST2 Plugins/`**, перезапустите мод и дождитесь сканирования. Эффекты находятся в Mixer FX, инструменты — в Synth. В FX **B3 Params/Skin**, в Synth — **Shift+B3**.

**Удерживайте Loop** в редакторе плагина: появится подписанная карта **4×4**. Не отпуская Loop, нажмите пэд для кнопки/команды; **DATA** листает страницы, **Shift+пэд** выбирает предыдущий вариант. Отпускание Loop возвращает экран плагина и завершает удерживаемую команду. Плавные параметры — **K1–K3/Shift**. Для игры на пэдах отпустите Loop.

В проверенных версиях использованы Minicosm, Rodent Drive, Sinewz, Tape 90, Cortex Filter; в базовой интеграции инструментов — MoonBass и Melodee Sample Engines. У Minicosm 25 действий на двух страницах, включая Hold/Tap/Phrase Looper. Набор кнопок зависит от метаданных плагина. Это не гарантия совместимости всего каталога, будущих версий, desktop VST/VST3 или MIDI FX. Плагины скачиваются отдельно у авторов. [Управление и ограничения](docs/RELEASE_NOTES-r34-rc1.ru.md#loop--пэды-кнопки-внешних-плагинов)

## Контроль DSP и памяти

Следите за загрузкой при нескольких синтах и тяжёлых FX. **Mod Settings → Diagnostics → Status bar / Developer Info**: **CPU/AUD/RAM**, голоса **DV/SV**, **Full render/Full late**, время wall/CPU, страницы **Threads** и **Synth load**. Общий CPU не показывает весь запас аудиопотока; SV внешнего плагина не измеряет его внутреннюю полифонию.

Если AUD приближается к бюджету буфера, растёт Late или слышны провалы, уменьшайте нагрузку, сравнивайте FX через bypass и используйте Freeze. Проверяйте самый плотный участок с хвостами. Индикаторы помогают диагностике; все исторические OOM/прерывания звука не объявляются исправленными.

## Микшер, FX и MPC Mix

A–H/Master, маршрутизация, sends, четыре слота FX, встроенные эффекты и разрешённые эффекты Henry Skillz. **Knob FX** открывает микшер.

![Текущий микшер, тестовый сигнал](docs/media/r34-rc1/mixer-overview.png)

**Особая благодарность [orrpunk-art](https://github.com/orrpunk-art) за MPC Mix, мост и разрешение включить их в Am MOD. [Приложение MPC Mix, AltStore и инструкция](https://github.com/orrpunk-art/altstore).** Включите USB Stereo и MPC Mix в Mod Settings → Quick, затем перезапустите MPC. USB18 и MPC Mix — отдельные взаимоисключающие профили. Авторство и ссылка сохранены в Settings → About. Спасибо [Henry Skillz](https://github.com/Holla-Back-Entertainment/hs-mpc-plugins) за эффекты и разрешение на их включение.

## Загрузчики и установка

Универсальный ZIP через установщик 1.7.2 поддерживает **обычный SD autorun, SampleBoot, D.S.B Boot и mpc-boot-thingy**. Меню и другие моды сохраняются; заменяемые файлы копируются в резервную копию. SampleBoot получает отдельную папку релиза. Дополнительный SampleBoot ZIP предназначен только для этого меню. Не заменяйте корень чужого загрузчика ручной распаковкой универсального ZIP. [Инструкция](docs/INSTALL-r34-rc1.ru.md)

## Готовность, ограничения и планы

Две полные сборки по 179 модулей побайтно совпали. Пройдены 21 группа регрессии, UI обеих ОС, Windows/WSL-проверки установщика и проверки установки готовых пакетов в четырёх вариантах меню на временных каталогах. Это не заменяет проверки звука/тайминга/USB на MPC. [Отчёт](docs/RELEASE_VERIFICATION-r34-rc1.json) · [Точный исходник](docs/release/r34-rc1/source-manifest.json) · [Сборка](docs/BUILD-r34-rc1.md)

Аудио декодируется целиком, бюджет Arrange 256 MiB; потокового чтения пока нет. ОС 1.4 использует приложение 1.3 Legacy, полного native port нет. USB-имена на физической ОС 1.4 остаются открытыми.

Далее: программы/банки XPJ с сохранением Arrange, потоковое аудио и память; затем MIDI/remap, Piano Roll, автоматизация и Looper. Это планы, а не функции r34 RC1.

Обложка — иллюстрация image_gen. Изображения UI — рендер текущего кода с тестовыми данными и подменным шрифтом, не фото устройства. [Галерея](docs/GALLERY-r34-rc1.ru.md) · [Лицензии и благодарности](NOTICE.md)


**Установщик 1.7.2:** сразу показывает начало операции, текущий этап 1–5, объём/процент резервного копирования и проверки, записываемый файл и прошедшее время. Пока работа идёт, кнопки изменения установки заблокированы; после проверки появляется окно «Установка завершена». Проверка выбранного ZIP выполняется в фоне и сама по себе не запускает установку.
