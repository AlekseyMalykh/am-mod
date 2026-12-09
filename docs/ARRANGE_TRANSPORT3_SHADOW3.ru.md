# AM MOD r32d-transport3-shadow3

Диагностический релиз независимого Arrange Transport.

## Изменения

- Добавлен FX Slot Profiler для отдельных эффектов Mixer.
- Измерение среднего и максимального времени DSP.
- Подсчёт вызовов FX с нулевым входным PCM.
- Профилирование Track A-H и Master.
- Сохранена оптимизация Synth и Mixer DSP.
- Сохранено исправление USB Audio 18 channels.
- Сохранена диагностика Dry/Wet Recording.
- Independent Arrange Transport работает в Shadow-режиме.

## Проверки

- Same Binary PCM: Normal и UBSan.
- Active FX Benchmark: 30 запусков.
- Scalable FX Benchmark: 150 запусков.
- Silent Input Benchmark: 90 запусков.
- Crossfade Benchmark: 30 запусков.
- Проверены 1920 переходов Crossfade.
- Проверены Offline Export и восстановление Mixer.
- Выполнены регрессии Arrange, Synth, Mixer и USB.

## Ограничения

Нативный Arrange остаётся основным транспортом.
FX Smart Sleep и Synth Freeze пока не реализованы.
Исправление Dry/Wet Recording пока не подтверждено.
Аппаратная стоимость FX Slot Profiler ещё не измерена.
Межсборочные различия PCM окончательно не объяснены.

Экспериментальный диагностический релиз.
Не предназначен для публикации.
