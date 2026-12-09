# Am MOD r32d-transport3-shadow2

Экспериментальная диагностическая сборка.

## Изменения

- Synth DSP OPT1–OPT4.
- Mixer DSP OPT1–OPT3.
- Оптимизация обработки пустых FX-цепочек.
- Оптимизация очистки аудиобуферов.
- DSP Profiler: Engine, Synth, FX, Arrange PCM,
  Source, Track Mixer, Master Mixer.
- Диагностика USB Ring, ALSA и Routing.
- Диагностика выбора Record Tap (Dry/Wet).
- Независимые флаги Shadow Transport и DSP Profiler.
- USB Audio 18 каналов независимо от legacy FX Mode.

## Лабораторные результаты

- 120 сравнений Synth PCM без обнаруженных различий.
- Mixer DSP PCM comparison: PASS.
- Profiler ON/OFF: 2560 измеренных блоков.
- PCM checksum: 66f42b3695964725 во всех 10 сериях.
- Измеренная разница Profiler ON/OFF: -0.982%.
- Результаты QEMU не являются измерениями на MPC.
- Full Preload: PASS.

## Ограничения

Native Arrange playback остается основным.
Shadow Transport работает параллельно в диагностическом режиме.
Зависимость от H16 / Seq128 пока сохраняется.
Исправление Arrange Loop некратной длины еще не реализовано.
Dry/Wet: добавлена диагностика, исправление не подтверждено.
Аппаратная производительность требует проверки.

Не для публичного распространения.