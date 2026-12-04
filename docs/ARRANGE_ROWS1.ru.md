# Arrange Rows 1 — r32d-rows1

Тестовый кандидат после Audio Clock 2 (исправление треска подтверждено на MPC).
Первый шаг согласованной переработки Arrange. Аппаратная проба впереди.

## Что нового

**Заголовок строки.** Слева у каждой строки под именем — Out, громкость и
панорама, например `B -3 L20`. Out: `M` — Master, `A`…`H` — трек Mixer,
`Pad` — как раньше, по маршруту исходного пэда (так открываются старые проекты).

**Режим Tracks** (Shift+Note Repeat):

| Управление | Действие |
|---|---|
| K1 | Level строки: Off, −60…+6 dB |
| K2 | Pan строки (центр «примагничен») |
| K3 | Out: Master, A–H, Pad route |
| Mute / Shift+Mute | Mute / Solo строки |
| Удерживать Note Repeat + фейдер или DATA | Переставить строку; отпускание применяет (один Undo) |

Level/Pan/Out строки действуют на её аудиоблоки сразу, во время игры и записи,
плавно (без щелчков). Если Out = трек A–H, дальше работают фейдер, FX,
Mute/Solo этого трека в Mixer. Pads MIDI и Synth звучат по своим маршрутам.
Настройки строки сохраняются в проекте (формат аранжировки AAR6; более старые
версии мода откроют такой проект только для чтения). Изменение Level/Pan/Out
не попадает в Undo и не прерывает запись; Undo других действий их не откатывает.
Новые строки по умолчанию идут в Master, 0 dB, центр.

**Count-in по умолчанию 1 bar** — в Arrange, Sample Record и обычной записи Seq.
Выключить: рекордер → Settings → Count-in → Off (до перезапуска).

**Resample не записывается в Arrange.** Если в Input Config выбран Resample,
аудиодубль Arrange не стартует: «Resample is not an Arrange input». Выберите
Mic/Rear/USB в Settings рекордера. Сохранение звучания Arrange в WAV будет
отдельной командой Bounce.

## Проверки

pattern-tools (новый тест: live-mix без Undo/serial, сохранение при Undo,
диапазоны, перестановка строк одним Undo), arrangement (AAR6 туда-обратно,
старый формат → Pad route, move_track), arrange-audio-player (Level/Pan с
плавным переходом, Out строки, неизвестная строка → маршрут пэда), arrange-audio,
arrange-audio-cache, arrange-preflight, arrange-audio-clock, arrange-pcm-clock,
arrangement-ui, arrange-record-ui, sample-record-ui/start/groups/loop/native,
record-count-in, piano-roll, arrange-metronome. Полная сборка и предзагрузка в QEMU.

## Проба на MPC

1. Открыть прежний проект: аудиоблоки звучат как раньше, в заголовке `Pad`.
2. Shift+Note Repeat → Tracks. K3 → Master/A–H, K1/K2 во время игры:
   громкость и панорама гитары меняются плавно, без щелчков.
3. Удерживать Note Repeat, фейдером переставить строку, отпустить; Undo.
4. Сохранить, открыть снова: Out/Level/Pan и порядок строк сохранились.
5. Seq Rec + Play: идёт отсчёт 1 bar. Input Config → Resample, затем запись
   в Arrange — должна быть отклонена с подсказкой.
6. Loop Record гитары, во время записи крутить K1/K2 — запись не прерывается.

## Ещё не сделано (следующие шаги)

Запись аудио без занятия пэдов + Block → To pad / Track → Freeze to pad;
новая раскладка кнопок и короткое Actions; перестройка рекордера; Bounce;
педали как отдельные эффекты.
