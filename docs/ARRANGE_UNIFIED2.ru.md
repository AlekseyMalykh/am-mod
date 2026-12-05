# Am MOD r32d-unified2

5 декабря 2026. Только иллюстрированное анимированное отображение FX. Пункт FX view и выбор Classic удалены из Quick settings. Старая настройка Classic на карте игнорируется; эффекты проекта и их параметры не изменяются.

Сохраняются изменения Song 1: один backend Am MOD, Song сразу открывает Arrange; B1 Mixer / Shift Export, B2 Follow / Shift Range, B3 Actions / Shift New block; Shift+Pad 12 из Mixer открывает Song, Shift+Pad 8 — MIDI Config.

На карте модуль по-прежнему расположен в autorun/mods/AM-Mod-Rows3. Имя папки сохраняется для обновления на месте, поэтому отдельной папки unified нет. В меню SampleBoot новый пункт называется «Am MOD r32d-unified2» (раньше был «Am MOD Song 1», поэтому unified не было видно). Версия также определяется файлом MPC_MOD_VERSION.json в корне карты, заставкой и About.

Полная сборка и 30 проверочных наборов пройдены; соответствие исходников сверено по SHA256. Аппаратная проверка впереди. Проверить после перезапуска: версию r32d-unified2 в About, отсутствие FX view в Quick, анимацию FX, переходы Mixer/Song и MIDI Config. Служебная Seq 128 и native export backend пока сохраняются внутри. Автоперенос старых native Song в Arrange ещё не реализован; данные проектов не удаляются.


Установлено на D: в AM-Mod-Rows3. Сверены 93 файла и имя SampleBoot «Am MOD r32d-unified2», 225 прочих файлов autorun, хеши 29 XPJ и метаданные 2330 файлов вне autorun. Проекты не изменились. Backup: C:\Users\Алексей\AM-Mod-Backups\20261205-130223. Отчёт: releases/r32d-unified2/card-verification.json основной папки.
