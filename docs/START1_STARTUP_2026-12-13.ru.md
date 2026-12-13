# START1: отдельный кандидат ускоренного запуска

13 декабря 2026. Приватный Legacy 1.3 кандидат для ОС 1.4 на базе принятого UI2.
Установлен на физическую SD 13 декабря по команде пользователя; не опубликован.
Аппаратное ускорение в секундах и непрерывность видимого изображения пока не измерены.
Пользователь подтвердил: «запускаться стало лучше». Это качественная приёмка
улучшения запуска; пять холодных запусков и точные времена UI/audio отдельно не сняты.

## Изменения

- Entry больше не запускает stock и не ждёт его executable ради последующего stop.
  Контроллер принимает остановленный stock только по in-place пути SampleBoot:
  regular marker/runtime, inactive/failed unit, MainPID=0, отсутствие orphan stock.
  Активный stock по-прежнему проверяется по точному executable и останавливается.
- Точная проверка host 1.4, unit, legacy ELF, библиотеки, kernel и USB preference
  выполняется один раз внутри проверенного контроллера. Изменённые FragmentPath,
  DropInPaths и override отклоняются до переключения владельцев.
- Полные SHA256 неизменившихся входов повторно не читаются в одном controller run.
  Receipt живёт только в новом приватном `/run` каталоге; учитывает device/inode,
  размер, mtime/ctime с доступной точностью, mode/owner. Изменение требует нового SHA;
  symlink отвергается. Проверки RAM-копий, патча и границы clone сохранены.
  Это не постоянный cache и не замена SHA коротким fingerprint. Итоговые RAM-хеши
  сохраняют проверку содержимого даже при грубой точности времени на FAT/exFAT.
- Заставка и early-watch запускаются отдельными systemd-службами. `setsid` больше
  не используется как способ пережить завершение entry cgroup. Ready принимается
  только при совпадении живого service MainPID, executable и числового framebuffer.
  Старый marker убирается перед повторным стартом. Поверх запущенного clone заставка
  не возвращается. Helper освобождает только свой framebuffer после смены scanout,
  отмены или прежнего 120-секундного предела. В журнале сигнала теперь есть sender PID.
- Информационные события подготовки пишутся в RAM. Обязательные checkpoints,
  recovery/export и проверки сохранности SD остались; отдельного sync на каждый
  информационный log перед clone больше нет.

## Метки и их точные границы

Entry и фазы контроллера содержат `mono=` из `/proc/uptime`. Есть preflight,
копирование/патч, sandbox probe, data layer, USB prepare и начало/проверка процесса.
DRM helper пишет монотонное время смены scanout или остановки.

В библиотеке включён `MPC_STARTUP_METRICS`: загрузка библиотеки, первый callback
отрисовки Sample/Project, callback отрисовки после завершения native load,
первый завершённый внешний live audio block и вызов готовности project/workspace.
Audio только фиксирует один lock-free timestamp; UI timer сохраняет метки в
`startup-metrics.txt`, включённый в отчёт SD. Метка project соответствует фазе
native loader и попытке подготовки workspace; ошибки загрузки/подготовки смотреть
в соседнем native журнале. Это не доказательство успешного открытия каждого файла.

Callback painter ещё не равен физически показанному LCD кадру, завершённый PCM
callback ещё не означает слышимый сигнал на выходе. Эти границы специально
разделены; реальную видимость и звук нужно принять на MPC. Пустой проект может
не вызвать Sample/Project painter сразу — отсутствие метки остаётся отсутствием,
а не заменяется временем старта процесса.

## Проверки

- Полная ARM-библиотека: 168 translation units, настоящий preload constructor.
- 20 startup-проверок: hash/identity, отказ чужим состояниям stock и orphan process,
  цепочка SHA, сохранение sandbox/storage guards, host/ARM/UBSan метки без
  allocation/open/write на audio, DRM UAPI bounds/ownership и unwind, native
  startup-project/USB resume с metrics, обработчик пяти холодных запусков.
- В настоящей systemd VM с rootfs ОС 1.4: отдельная служба переживает выход parent;
  stale-ready перезапускается; поверх clone не запускается; смерть parent вызывает
  запрос восстановления. Для lifetime используется отдельный тестовый helper,
  физический DRM VM этим тестом не проверяется.
- В этой же VM точные host/legacy/library SHA прошли; повторные чтения попали в cache;
  неверная USB preference и изменённая после PASS библиотека отвергнуты.
- Native project fixture использует только адаптер конкатенации runtime temp root:
  production задаёт этот root строковым literal. Библиотека собрана без адаптера.
- Против UI2 изменения трёх прежних файлов библиотеки состоят только из явно
  ограждённых metrics-блоков: упаковщик удаляет их и требует точного совпадения
  исходников. Запись Arrange, B3 и DSP-вычисления сохранены.

Sandbox, namespace/proxy, USB18 и recovery не убирались ради ускорения.

## Артефакты и воспроизведение

- `out/r32e1-start1/verification.json` — полная сборка/preload.
- `out/startup1-candidate/verification.json` — 20 проверок и хеши исходников.
- `systemd-vm-verification.json`, `preflight-vm-verification.json` в том же каталоге.
- `package-verification.json` — CRC, SHA256 всех 97 payload и изменённая цепочка.
- Пакет `out/startup1-candidate/am-mod-legacy14-start1-private.zip`.
- Library SHA256: `2dba822d343bb1bb1cc392876a862f189f5b8a7cdc233db41f202f5eef95b951`.
- ZIP SHA256: `e5eaa78aefc1a01d284a2306f8291af0aae0d39ecbbe90ae3d530dceb0056722`.

`research/build_r32e1_ui_fixes.py --version r32e1-start1` строит библиотеку из
точного публичного source set и этих явных изменений; принимает release/stock/output.
Далее `research/startup/build.py prepare`, `verify.py`, две VM-проверки и `build.py package`.
VM-проверки привязаны к отдельному disposable runtime и не обращаются к MPC.

## Аппаратная проба

1. Выбрать установленный `FW 1.4 | START1 boot`. UI2 сохранён в архиве для отката.
2. Одна карта, одинаковые проект и USB-режим. Снять видео от выбора пункта меню
   до рабочего экрана и первого проверенного звука. Отдельно отметить чёрный экран.
3. Пять полных холодных запусков; после каждого сохранить отдельную копию Logs
   до следующего запуска. Повторить с тяжёлым проектом отдельной серией.
4. Проверить Play/Record/Stop, принятые B3 и несколько входов, USB audio и Screen Mirror,
   Mod Off/возврат и восстановление при ошибке подготовки на тестовой копии.
5. Сводка: `python research/startup/summarize.py --condition "карта/проект/USB"
   --output startup-summary.json run1 run2 run3 run4 run5`. В каждой папке нужен
   Logs с MPC_MOD_ENTRY.txt и MPC_CLONE_TRIAL.txt. Append-only история entry
   допускается: берётся последний entry; повторный boot ID не считается новым запуском.
   Median/max выдаются только при пяти образцах конкретной фазы; пропуски видны явно.

Старые 44 s — время до подтверждения процесса CURSOR1. Его нельзя выдавать за
старое время готового UI/audio и напрямую сравнивать с новыми painter/PCM метками.
Равного аппаратного сравнения DFOS/MPC600/SampQOL всё ещё нет.

Окно экспорта остаётся отдельной открытой задачей: скачущий курсор и скроллбар.

## Установка и уборка старых AM — 13 декабря 2026

По «пиши. старые версии можешь убрать» установлен
`D:/autorun/mods/AM-Mod-r32e1-Legacy14-Start1`, `last=Start1`,
пункт `FW 1.4 | START1 boot`. Все 97 payload SHA256 сверены.
Ручное меню `TIMEOUT=0` и настройки USB18 сохранены.

UI1 и UI2 (202 файла) сохранены в проверенный ZIP на ПК:
`C:/Users/Алексей/AM-Mod-Backups/20261213-024134-start1/old-am-modules.zip`.
Затем оба каталога перенесены в `D:/AM-Mod-Archive/20261213-START1` вне SampleBoot.
В меню остался один AM — START1. Прочие моды сохранены. После переноса сверены
1602 прежних файла (старые AM по новым архивным путям), включая 37 XPJ.

Отчёты: `out/physical-start1-card-install/verification.json`,
`old-am-cleanup-plan.json` и `cleanup-verification.json`. Проверка exFAT до записи
ошибок не нашла; исправление файловой системы не выполнялось.

Применены `research/install_start1_card.py`, `backup_start1_old_modules.py` и
`archive_start1_old_modules.ps1`. Финальные абсолютные пути обоих переносов
проверены до изменения каталогов; рекурсивное удаление не применялось.
Аппаратный запуск START1 и замеры ещё не выполнены.
