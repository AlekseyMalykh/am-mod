## Am MOD r35c-fix3 · Steps / Events

[Universal ZIP](https://github.com/AlekseyMalykh/am-mod/releases/download/r35c-fix3/am-mod-r35c-fix3_1.4.zip) · [SampleBoot ZIP](https://github.com/AlekseyMalykh/am-mod/releases/download/r35c-fix3/sampleboot-r35c-fix3_1.4.zip) · [Windows installer](https://github.com/AlekseyMalykh/am-mod/releases/download/r35c-fix3/MPC-Sample-Mod-Installer.exe) · [Full kit](https://github.com/AlekseyMalykh/am-mod/releases/download/r35c-fix3/r35c-fix3-release-kit.zip) · [AM Grain 0.4.0](https://github.com/AlekseyMalykh/AM-Grain/releases/tag/v0.4.0)

В **Steps и Events** нажмите **Shift + Knob FX** для быстрых параметров Am MOD. B1 закрывает панель. Knob FX без Shift открывает Piano Roll.

- **Note Length** показывает длину на сетке 4×4. Одна клетка равна шагу Grid. Выберите ноту, нажмите B3 в Steps или Shift+B3 в Events и откройте Note Length. Вращайте K3 или DATA. Видны дробные шаги и страницы до 64 шагов.
- **Steps → 16 Levels** сохраняет состояние Write. При Write Off можно прослушивать ноты. Seq Rec включает запись, Sample Record включает Toggle. Erase удаляет одиночную ноту под курсором, Erase + пэд выбирает высоту в аккорде. Если известна Orig Note, сетка показывает звучащую ноту.
- **AM Grain 0.4.0** устанавливается отдельно. Старую папку плагина оставьте для прежних проектов. Удерживайте Loop в редакторе эффекта для доступа к пяти кнопкам.

Для FW 1.4.0.8 Legacy нужна собственная копия приложения 1.3.0.12. Сохраните резервную копию SD. В установщике выберите корень карты и ZIP без распаковки. Для D.S.B Boot, mpc-boot-thingy и SD без меню используйте универсальный ZIP. Для SampleBoot подойдёт любой из двух. [Установка](https://github.com/AlekseyMalykh/am-mod/releases/download/r35c-fix3/INSTALL.ru.md) · [Практикум](https://github.com/AlekseyMalykh/am-mod/releases/download/r35c-fix3/PRACTICE.ru.md)

Проверены ARM в QEMU, обработчики кнопок и установка в тестовые каталоги. Запуск на физической MPC ещё не проверен.
