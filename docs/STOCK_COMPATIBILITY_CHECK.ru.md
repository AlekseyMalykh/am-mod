# Проверка FX mode Stock — 5 декабря 2026

Проверена установленная r32d-workflow2 (исходники f739c86/a9037ab). Stock здесь — выбор FX mode, а не Standard в Pad lighting. Переключение FX mode применяется после перезапуска.

## Piano Roll

Общий редактор не отключается выбором Stock. ARM/QEMU проверяет вход из Step Edit, операции с событиями и возврат. Дополнительная текущая проверка production input подтверждает владение обеими границами Knob FX для Step Edit в Stock и Am MOD. Фоновая штатная страница Knob FX не перехватывает K1–K3 у Piano Roll/MIDI Tools. При передаче управления в редактор штатное FX-окно закрывается парой нажатие/отпускание.

## Knob FX

В Stock сохраняется штатный выбранный Pad FX bus, Am MOD Mixer не подменяет маршруты. Текущие ARM/QEMU и UBSan проверки это подтверждают. Обычные кнобы штатной страницы остаются штатными. Реальное поведение дисплея и звук на устройстве этой проверкой не измерялись.

## Arrange

UI и путь MIDI к родным сэмплам не отключены режимом Stock. Проверка поверхности подтверждает, что скрытый рекордер не забирает Pads/16 Levels на другом экране; сохранённый Arrange доступен при возврате.

Полная совместимость НЕ обеспечена: mixer_runtime_ui_tick() в Stock возвращается до создания Mixer session, а Audio PCM и отдельные Synth-дорожки Arrange звучат через render_sources() этого Mixer. Следовательно, доступный интерфейс Arrange не означает, что весь смешанный проект прозвучит в Stock. Статический путь: src/mixer_runtime.cc → src/mixer_live.c → arrange_audio_player_render()/am_synth_tracks_render_at().

Mixer Stems в Stock намеренно недоступны; обычный штатный экспорт не доказывает наличие в WAV всех Audio/Synth Arrange. Для полного смешанного Arrange в текущей сборке использовать FX mode Am MOD после перезапуска. Для Stock требуется отдельный совместимый звуковой/экспортный путь с сохранением штатного Knob FX. Это ограничение не исправлено данной проверкой; прошивка на карте не менялась.

## Свидетельства

- build/mixer-fx-policy/verification.json: 8 прогонов normal/UBSan, Stock и Am MOD DSP, production phone routes, Stock stems gate.
- build/stock-fx-policy.log: PASS Stock preserves the native selected-Pad FX bus; PASS Step Edit Piano Roll ... both Stock and Am MOD; PASS Piano Roll ... background stock Knob FX.
- build/arrange-surface/verification.json и build/stock-arrange-surface.log: 2 прогона ARM/UBSan.
- Проверка актуальности предыдущего build/piano-roll/verification.json и build/arrangement-ui/verification.json: хеши исходников сверены при составлении отчёта.

Аппаратная проверка не выполнялась. Производственные исходники и файлы проектов на карте не изменялись. В проверочном скрипте добавлен MPC_STOCK_APP для использования того же закреплённого ELF из активного checkout.
