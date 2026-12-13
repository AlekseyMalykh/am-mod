# Am MOD r33a — изменения

**Две сборки: r33a_1.3 для ОС 1.3.0.12 и r33a_1.4 для ОС 1.4.0.8.** Микшер, собственные эффекты и 16 эффектов Henry Skillz сохранены.

- Поддержка запуска и USB ОС 1.4 через совместимое приложение 1.3 Legacy; отдельная поддержка ОС 1.3 сохранена.
- MPC Mix: настройка/восстановление USB IPv4, данные Sample и MAIN VOLUME, сохранение sandbox приложения, исключение одновременного USB18. Огромное спасибо [orrpunk-art](https://github.com/orrpunk-art)! [Приложение MPC Mix и инструкция](https://github.com/orrpunk-art/altstore).
- Arrange: длина MIDI-блока на сетке, склейка соседних паттернов, расширение при вставке, trim/repeat/offset в Piano Roll; независимые источники и поддерживаемая совместная запись Pads/аудио.
- Export: Mixdown и Stems without/with FX первыми. Sequence, MIDI song и MIDI sequence внизу, отключены, с подписью **Available in future releases**.
- Имена: Pads по умолчанию, видимая подпись **Input (K1): Pads / DATA**, приоритет окна имени для DATA, полная перерисовка поля для удаления остатков штатного курсора.
- Подтверждение B3 в Step Edit, передача запуска и заставка.
- Публичные ZIP без приложения Akai; установщик **1.7.0** проверяет локальный файл владельца. Подпись загрузчика **Am MOD r33a · FW 1.3 / FW 1.4**.

**Проверка:** шесть ARM-проверок naming/Song с UBSan, четыре набора Arrange, полный preload на обоих rootfs, матрица принятия/отказа ОС/ядра/USB, HTTP/WebSocket и systemd. В полной VM ОС 1.3 запущено настоящее приложение MPC, проверены Pads по умолчанию, K1 DATA/Pads и стабильность dry/wet с открытым окном имени. Пользователь подтвердил подключение, звук и управление FIX3 на физической ОС 1.4. Последние изменения курсора r33a и полная аппаратная регрессия ещё не подтверждены. Save/load roundtrip в эту VM-проверку не входил. Проверки публичных пакетов и установщика приложены в verification.

**Ограничения:** предрелиз; Arrange/запись — бета. Нет экспорта переменного BPM, бесшовных новых проходов, native port приложения 1.4, 8789/project-store и удалённой навигации Chop. Сохраните рабочую старую версию и копии проектов.

[Установка](INSTALL.ru.md) · [USB / MPC Mix](USB_GUIDE.ru.md) · [Полное описание](../README.ru.md) · [Henry Skillz](https://github.com/Holla-Back-Entertainment/hs-mpc-plugins) · [Видео](https://www.youtube.com/shorts/jNHb4EHNuc0)

[Detailed mixer, effects, Arrange and sampling reference](USER_GUIDE-r32e.ru.md) — r33a changes above take precedence.
