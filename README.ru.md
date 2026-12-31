# Am MOD r35c-fix3

Akai MPC Sample · [English](README.md) · [Русский](README.ru.md) · [Español](README.es.md)

[Скачать r35c-fix3 для FW 1.4.0.8 Legacy](https://github.com/AlekseyMalykh/am-mod/releases/download/r35c-fix3/am-mod-r35c-fix3_1.4.zip) · [SampleBoot ZIP](https://github.com/AlekseyMalykh/am-mod/releases/download/r35c-fix3/sampleboot-r35c-fix3_1.4.zip) · [Установщик Windows](https://github.com/AlekseyMalykh/am-mod/releases/download/r35c-fix3/MPC-Sample-Mod-Installer.exe) · [Описание релиза](https://github.com/AlekseyMalykh/am-mod/releases/tag/r35c-fix3)

Для Legacy нужна собственная локальная копия приложения Akai 1.3.0.12. Сделайте резервную копию проектов. Программные тесты пройдены. Запуск и длительная нагрузка на MPC ещё не проверены. Для прошивки 1.3.0.12 используйте [r34c](https://github.com/AlekseyMalykh/am-mod/releases/tag/r34c).

[AM Grain 0.4.0](https://github.com/AlekseyMalykh/am-mod/releases/download/r35c-fix3/AM-Grain-0.4.0-mpc-arm64.zip) · [AM Grain RU / EN](docs/AM-Grain-INSTALL.md) · [Практикум r35c-fix3](docs/PRACTICE.ru.md) · [PDF r35a](https://github.com/AlekseyMalykh/am-mod/releases/tag/r35a)

В **Steps и Events** нажмите **Shift + Knob FX** для быстрых параметров Am MOD. B1 закрывает панель. Knob FX без Shift открывает Piano Roll.

- **Note Length** показывает длину на сетке 4×4. Одна клетка равна шагу Grid. Выберите ноту, нажмите B3 в Steps или Shift+B3 в Events и откройте Note Length. Вращайте K3 или DATA. Видны дробные шаги и страницы до 64 шагов.
- **Steps → 16 Levels** сохраняет состояние Write. При Write Off можно прослушивать ноты. Seq Rec включает запись, Sample Record включает Toggle. Erase удаляет одиночную ноту под курсором, Erase + пэд выбирает высоту в аккорде. Если известна Orig Note, сетка показывает звучащую ноту.
- **AM Grain 0.4.0** устанавливается отдельно. Старую папку плагина оставьте для прежних проектов. Удерживайте Loop в редакторе эффекта для доступа к пяти кнопкам.

## Эффекты и окна

Экраны эффектов и тюнера отрисованы программно для r35b.

**[Установка по версии ОС и загрузчику](docs/INSTALL.ru.md)** · **[Запись, MIDI, кривые, Step Edit и Piano Roll](docs/PRACTICE.ru.md)**

Graphic EQ | Tape Delay | Amp Sim
:---:|:---:|:---:
![Graphic EQ](docs/media/r35b/eq.png) | ![Tape Delay](docs/media/r35b/tape-delay.png) | ![Amp Sim](docs/media/r35b/amp.png)

OptoCat Comp | Radio | Drum Color
:---:|:---:|:---:
![OptoCat Comp](docs/media/r35b/opto.png) | ![Radio](docs/media/r35b/radio.png) | ![Drum Color](docs/media/r35b/drum.png)

Arrange | WAV | Mixer
:---:|:---:|:---:
![Arrange](docs/media/r34-rc1/arrange-timeline.png) | ![WAV](docs/media/r34-rc1/audio-editor.png) | ![Mixer](docs/media/r34-rc1/mixer-overview.png)

Synth | Note | Key
:---:|:---:|:---:
![Synth](docs/media/r34b/synth-k-panel.png) | ![Note](docs/media/r35b/note.png) | ![Key](docs/media/r35b/key.png)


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

Играйте через Keys/16 Levels или MIDI. **B3 — Hold note**, **Shift+B3 — оболочка/параметры внешнего инструмента**. Для записи доступны **Synth MIDI** и **Synth Audio**; готовую MIDI-партию можно перевести в аудио через Freeze. Сохраняются назначения и состояния поддерживаемых инструментов. [Подробное управление](docs/RELEASE_NOTES-r34-rc3.ru.md#синтезаторы-и-инструменты-arrange)

## Внешние плагины с SampleMods

Поддержаны совместимые **ARM64 VST2/CLAP эффекты и инструменты** с **[SampleMods](https://samplemods.com/)** — [Knob FX](https://samplemods.com/knob-fx/) и [Plugins](https://samplemods.com/plugin/). Поместите целые папки MPC/ARM64-плагинов с ресурсами в **`SD:/VST2 Plugins/`**, перезапустите мод и дождитесь сканирования. Эффекты находятся в Mixer FX, инструменты — в Synth. В FX **B3 Params/Skin**, в Synth — **Shift+B3**.

**Удерживайте Loop** в редакторе плагина: появится подписанная карта **4×4**. Не отпуская Loop, нажмите пэд для кнопки/команды; **DATA** листает страницы, **Shift+пэд** выбирает предыдущий вариант. Отпускание Loop возвращает экран плагина и завершает удерживаемую команду. Плавные параметры — **K1–K3/Shift**. Для игры на пэдах отпустите Loop.

В проверенных версиях использованы Minicosm, Rodent Drive, Sinewz, Tape 90, Cortex Filter; в базовой интеграции инструментов — MoonBass и Melodee Sample Engines. У Minicosm 25 действий на двух страницах, включая Hold/Tap/Phrase Looper. Набор кнопок зависит от метаданных плагина. Это не гарантия совместимости всего каталога, будущих версий, desktop VST/VST3 или MIDI FX. Плагины скачиваются отдельно у авторов. [Управление и ограничения](docs/RELEASE_NOTES-r34-rc3.ru.md#loop--пэды-кнопки-внешних-плагинов)

## Контроль DSP и памяти

Следите за загрузкой при нескольких синтах и тяжёлых FX. **Mod Settings → Diagnostics → Status bar / Developer Info**: **CPU/AUD/RAM**, голоса **DV/SV**, **Full render/Full late**, время wall/CPU, страницы **Threads** и **Synth load**. Общий CPU не показывает весь запас аудиопотока; SV внешнего плагина не измеряет его внутреннюю полифонию.

Если AUD приближается к бюджету буфера, растёт Late или слышны провалы, уменьшайте нагрузку, сравнивайте FX через bypass и используйте Freeze. Проверяйте самый плотный участок с хвостами. Индикаторы помогают диагностике; все исторические OOM/прерывания звука не объявляются исправленными.

## Микшер, FX и MPC Mix

A–H/Master, маршрутизация, sends, четыре слота FX, встроенные эффекты и разрешённые эффекты Henry Skillz. **Knob FX** открывает микшер.

![Текущий микшер, тестовый сигнал](docs/media/r34-rc1/mixer-overview.png)

**Особая благодарность [orrpunk-art](https://github.com/orrpunk-art) за MPC Mix, мост и разрешение включить их в Am MOD. [Приложение MPC Mix, AltStore и инструкция](https://github.com/orrpunk-art/altstore).** Включите USB Stereo и MPC Mix в Mod Settings → Quick, затем перезапустите MPC. USB18 и MPC Mix — отдельные взаимоисключающие профили. Авторство и ссылка сохранены в Settings → About. Спасибо [Henry Skillz](https://github.com/Holla-Back-Entertainment/hs-mpc-plugins) за эффекты и разрешение на их включение.

## Загрузчики и установка

Универсальный ZIP через установщик 1.7.2 поддерживает **обычный SD autorun, SampleBoot, D.S.B Boot и mpc-boot-thingy**. Меню и другие моды сохраняются; заменяемые файлы копируются в резервную копию. SampleBoot получает отдельную папку релиза. Дополнительный SampleBoot ZIP предназначен только для этого меню. Не заменяйте корень чужого загрузчика ручной распаковкой универсального ZIP. [Инструкция](docs/INSTALL.ru.md)

## Готовность, ограничения и планы

[r35c-fix3 · QEMU / ARM](docs/RELEASE_NOTES-r35c-fix3.ru.md) · [Build](docs/release/r35c-fix3/BUILD.md)

Аудио декодируется целиком, бюджет Arrange 256 MiB; потокового чтения пока нет. ОС 1.4 использует приложение 1.3 Legacy, полного native port нет. USB-имена на физической ОС 1.4 остаются открытыми.

Далее: потоковое аудио и память, полная аппаратная проверка импорта XPJ, MIDI/remap, Piano Roll, автоматизация и Looper.

Обложка — иллюстрация image_gen. Изображения UI — рендер текущего кода с тестовыми данными и подменным шрифтом, не фото устройства. [Галерея](#эффекты-и-окна) · [Лицензии и благодарности](NOTICE.md)


**Установщик 1.7.2:** сразу показывает начало операции, текущий этап 1–5, объём/процент резервного копирования и проверки, записываемый файл и прошедшее время. Пока работа идёт, кнопки изменения установки заблокированы; после проверки появляется окно «Установка завершена». Проверка выбранного ZIP выполняется в фоне и сама по себе не запускает установку.
