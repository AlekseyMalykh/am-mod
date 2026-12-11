# Am MOD r32e

**Микшер, эффекты, Synth и аранжировщик для Akai MPC Sample.**

[English](README.md) · [Русский](README.ru.md) · [Español](README.es.md) · [Скачать r32e](https://github.com/AlekseyMalykh/am-mod/releases/tag/r32e)

Прошивка **1.3.0.12**. Запуск с SD-карты в RAM, без перепрошивки. Без карты мода загружается штатная система.

Карта темпа Step/Linear, самостоятельное воспроизведение Arrange, продолжение внутри Loop, шесть гитарных педалей. В Steps исправлены мерцание, навигация времени и вставка чопов; возвращена точная длина секвенции и изменены сочетания клавиш.

[Все изменения](docs/RELEASE_NOTES-r32e.ru.md) · [Инструкция r32e](docs/USER_GUIDE-r32e.ru.md)

| Управление | r32e |
|---|---|
| Steps: K1 / Shift+K1 | 1, 2, 4, 8…128 тактов / точно 1…128 |
| Steps и Events: Stop+DATA | Влево — начало, вправо — последний шаг |
| Steps и Events: Stop+Play | Прослушать позицию без запуска |
| Seq: Shift+K1 / Shift+K3 | Штатный Bars / цвет секвенции |
| Mod Settings → Quick | Metronome volume, 0…100 % |
| Arrange: удерживать Tempo | Карта темпа |

## Mixer

![Mixer r32e](docs/media/r32e/mixer-r32e.png)

## Am MOD FX + Guitar

Dynamic EQ · Multiband Compressor · Space Verb · De-esser.

**AM Hush · Squeeze · Lift · Copper · Gravel · Wool**.

![Am MOD DSP and pedals](docs/media/r32e/own-fx-r32e.png)

## Henry Skillz FX

**Спасибо Henry Skillz за разрешение включить все 16 эффектов!** DSP автора не менялся, приватные исходники не публикуются. [Henry Skillz](https://github.com/Holla-Back-Entertainment/hs-mpc-plugins). [NOTICE](NOTICE.md).

![16 Henry Skillz effects](docs/media/r32c/henry-skillz-fx.png)

## Arrange

![Arrange](docs/media/r32/arrange-r32.png)

Микшер: A–H, Master, отдельные каналы Synth/входов, маршрутизация и до четырёх FX в цепи. Knob FX открывает его, B1 Exit возвращает. Вход в Arrange: остановленный **Song → Shift+B1**; фейдер — строка, DATA — время, пэд секвенции — вставка. **Play** — начало/левая граница Loop, **Shift+Play** — курсор, в том числе внутри Loop.

Иллюстрации — рабочие отрисовщики с тестовыми данными и заменённым шрифтом, не фотографии MPC. Микшер и собственные FX пересобраны из текущего кода; галереи Henry Skillz и Arrange сохранены из предыдущих версий и не показывают новый редактор темпа. [Происхождение изображений](docs/media/r32e/provenance.json).

## Установка и статус

Сохраните копии проектов и карты. Выберите ZIP r32e и карту в установщике, безопасно извлеките её и перезагрузите MPC. Не заменяйте корневой autorun меню загрузки вручную. [Установка](docs/INSTALL.ru.md) · [USB](docs/USB_GUIDE.ru.md).

Последние правки проверены автором на MPC. Arrange и его запись остаются бета. Экспорт переменного темпа пока недоступен; [ограничения](docs/RELEASE_NOTES-r32e.ru.md#ограничения-и-статус) и [состояние проверок](docs/RELEASE_READINESS-r32e.ru.md) описаны отдельно.

Ближайшие планы: независимая запись/экспорт, редактор аудиоблоков, управление несколькими Synth, затем автоматизация.

[CHANGELOG](CHANGELOG.md) · [Сборка](docs/BUILD.md) · [LICENSE](LICENSE) · [NOTICE](NOTICE.md)

Неофициальный проект, не связанный с Akai/inMusic. Спасибо Leusha, Henry Skillz, авторам загрузчиков, Virtual MPC Sample и сообществу.
