# Am MOD r35c · Ноты в Steps

В **Steps** удерживайте B1 Sound и нажмите пэд нужного звука. Отпустите B1 и нажмите **16 Levels**. На экране остаётся сетка 4×4, на пэдах появляется нотная раскладка. Энкодер DATA перемещает мигающий курсор шага. Курсор воспроизведения движется независимо. Нажатие пэда сразу записывает ноту на выбранный шаг. Для выхода снова нажмите **16 Levels**.

### Что изменилось после r35b

- Номер пэда определяет высоту, а позиция курсора задаёт шаг. Например, выберите шаг 5 и нажмите пэд 9. Чтобы заменить ноту, нажмите другой пэд на том же шаге. Seq Rec и Apply не требуются.
- Когда оба курсора попадают на один пэд, их цвета чередуются. На экране выбранный шаг отмечен рамкой.
- В обычной сетке Steps кнопки −/+ листают страницы. В 16 Levels они меняют октаву, в Chop переключают банки срезов. Для возврата к исходной октаве нажмите обе кнопки вместе.
- В Steps с открытой раскладкой Shift + K1 меняет раскладку, Shift с −/+ сдвигает её на полутон, K3 задаёт силу новых ударов. Записанные ноты сохраняют высоту. Для правки аккордов откройте Piano Roll.
- Кнопки октавы также работают в Chords и на клавиатуре сэмпла и синта, в том числе в Sample Record и Arrange.

Для **MPC Sample FW 1.4.0.8 Legacy** требуется собственное приложение MPC Sample 1.3.0.12. Установленная ОС остаётся версии 1.4.

## Установка

Сделайте копию SD и проектов. В [установщике Windows](https://github.com/AlekseyMalykh/am-mod/releases/download/r35c/MPC-Sample-Mod-Installer.exe) выберите корень карты и ZIP целиком. Проверьте режим установки и дождитесь Done. Безопасно извлеките карту и перезапустите MPC.

| Способ запуска | Пакет | После перезапуска |
|---|---|---|
| D.S.B Boot | [Универсальный ZIP](https://github.com/AlekseyMalykh/am-mod/releases/download/r35c/am-mod-r35c_1.4.zip) | Выберите AM Mod в списке систем |
| mpc-boot-thingy | [Универсальный ZIP](https://github.com/AlekseyMalykh/am-mod/releases/download/r35c/am-mod-r35c_1.4.zip) | Откройте AM Mod в приложениях |
| SampleBoot | [ZIP для SampleBoot](https://github.com/AlekseyMalykh/am-mod/releases/download/r35c/sampleboot-r35c_1.4.zip) | Выберите Am MOD r35c FW 1.4 в списке модулей |
| SD без меню | [Универсальный ZIP](https://github.com/AlekseyMalykh/am-mod/releases/download/r35c/am-mod-r35c_1.4.zip) | Мод запустится автоматически |

## AM Grain 0.1.2

Скопируйте папку **VST2 Plugins** из [архива гранулятора](https://github.com/AlekseyMalykh/am-mod/releases/download/r35c/AM-Grain-0.1.2-mpc-arm64.zip) в корень SD, сохранив остальные плагины. После перезапуска откройте **Mixer → FX → свободный слот → AM Grain**. B3 переключает экран и параметры, K3 регулирует Mix в первом банке. Поверните DATA до второго банка и включите Freeze ручкой K1.

[Установка мода](https://github.com/AlekseyMalykh/am-mod/releases/download/r35c/INSTALL.ru.md) · [Практикум](https://github.com/AlekseyMalykh/am-mod/releases/download/r35c/PRACTICE-r35c.ru.md) · [Инструкция AM Grain](https://github.com/AlekseyMalykh/am-mod/releases/download/r35c/AM-Grain-INSTALL.md)

Проверены сборка, интерфейс в эмуляторе и установка во всех четырёх режимах. Запуск r35c и длительная работа под нагрузкой на физической MPC пока не проверены.
