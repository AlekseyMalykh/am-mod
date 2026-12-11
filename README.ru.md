# Am MOD r32e1

Четыре новые педали (Tide, Orbit, Echo, Coil), Radio с режимами Telephone/Walkie/Radio, громкость метронома в проекте (по умолчанию 80%) и запись Arrange на собственных часах. Новые проходы слышны после Stop и нового Play. [Изменения и ограничения](docs/RELEASE_NOTES-r32e1.ru.md).

**Микшер, эффекты, Synth и аранжировщик для Akai MPC Sample.**

[English](README.md) · [Русский](README.ru.md) · [Español](README.es.md) · [Скачать r32e1](https://github.com/AlekseyMalykh/am-mod/releases/tag/r32e1)

Прошивка **1.3.0.12**. Запуск с SD-карты в RAM, без перепрошивки. Без карты мода загружается штатная система.

Карта темпа Step/Linear, самостоятельное воспроизведение Arrange, продолжение внутри Loop, десять гитарных педалей. В Steps исправлены мерцание, навигация времени и вставка чопов; возвращена точная длина секвенции и изменены сочетания клавиш.

[Все изменения](docs/RELEASE_NOTES-r32e1.ru.md) · [Инструкция r32e1](docs/USER_GUIDE-r32e1.ru.md)

| Управление | r32e1 |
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

**AM Hush · Squeeze · Lift · Copper · Gravel · Wool · Tide · Orbit · Echo · Coil**.

![Am MOD DSP and pedals](docs/media/r32e/own-fx-r32e.png)

![Tide, Orbit, Echo, Coil](docs/media/r32e1/pedals-r32e1.png)

![Telephone, Walkie, Radio](docs/media/r32e1/radio-r32e1.png)

## Henry Skillz FX

**Спасибо Henry Skillz за разрешение включить все 16 эффектов!** DSP автора не менялся, приватные исходники не публикуются. [Henry Skillz](https://github.com/Holla-Back-Entertainment/hs-mpc-plugins). [NOTICE](NOTICE.md).

![16 Henry Skillz effects](docs/media/r32c/henry-skillz-fx.png)

## Arrange

![Arrange](docs/media/r32/arrange-r32.png)

Микшер: A–H, Master, отдельные каналы Synth/входов, маршрутизация и до четырёх FX в цепи. Knob FX открывает его, B1 Exit возвращает. Вход в Arrange: остановленный **Song → Shift+B1**; фейдер — строка, DATA — время, пэд секвенции — вставка. **Play** — начало/левая граница Loop, **Shift+Play** — курсор, в том числе внутри Loop.

Иллюстрации — рабочие отрисовщики с тестовыми данными и заменённым шрифтом, не фотографии MPC. Микшер и собственные FX пересобраны из текущего кода; галереи Henry Skillz и Arrange сохранены из предыдущих версий и не показывают новый редактор темпа. [Происхождение изображений](docs/media/r32e/provenance.json).

## Установка и статус

Сохраните копии проектов и карты. Выберите ZIP r32e1 и карту в установщике, безопасно извлеките её и перезагрузите MPC. Не заменяйте корневой autorun меню загрузки вручную. [Установка](docs/INSTALL.ru.md) · [USB](docs/USB_GUIDE.ru.md).

Arrange и его запись остаются бета. Экспорт переменного темпа пока недоступен. [Ограничения релиза](docs/RELEASE_NOTES-r32e1.ru.md#ограничения).

[CHANGELOG](CHANGELOG.md) · [Сборка](docs/BUILD.md) · [LICENSE](LICENSE) · [NOTICE](NOTICE.md)

Неофициальный проект, не связанный с Akai/inMusic. Спасибо Leusha, Henry Skillz, авторам загрузчиков, Virtual MPC Sample и сообществу.
