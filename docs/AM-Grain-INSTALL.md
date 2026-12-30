# AM Grain 0.1.1 для Akai MPC Sample

AM Grain — экспериментальный стереоэффект VST2 (Linux ARM64). Для установки нужен Akai MPC Sample с Am MOD r35a Atlas5 на ОС 1.4.0.8 в режиме Legacy.

1. Сохраните проект и подключите SD-карту к компьютеру через кардридер или SD Card Access.
2. Откройте `AM-Grain-0.1.1-mpc-arm64.zip` и скопируйте папку `Am MOD - VST - AM Grain` из архивной папки `VST2 Plugins` в одноимённую папку **в корне SD-карты**. Если её ещё нет, скопируйте `VST2 Plugins` целиком. Проверьте путь к файлу:

   `SD:/VST2 Plugins/Am MOD - VST - AM Grain/VST/am-grain-arm64.so`

3. Безопасно извлеките карту или завершите SD Card Access. Перезапустите MPC и загрузите Am MOD.
4. В **Am MOD Mixer → FX** откройте нужную цепочку, выберите свободный слот и добавьте **AM Grain** из списка внешних эффектов. Откройте редактор эффекта. **B3** переключает параметры и графический экран, **DATA** меняет банк регуляторов.
5. Для проверки запустите звук через выбранную цепочку и поверните **K3 (Mix)** в первом банке. **K1 (Freeze)** во втором банке замораживает накопленный звук. При сохранении проекта сохраняются параметры эффекта, а звуковой буфер Freeze очищается при перезапуске.

Если AM Grain не появился, проверьте, что загружен Am MOD, а файл `.so` лежит по указанному пути без дополнительной папки с названием ZIP. После исправления перезапустите MPC.

Загрузка плагина проверена в Am MOD на эмулируемых средах обеих версий ОС. Проверка звука и длительной нагрузки на физическом MPC ещё предстоит.

## English

AM Grain is an experimental stereo VST2 effect (ARM64 Linux). It requires an Akai MPC Sample running Am MOD r35a Atlas5 with firmware 1.4.0.8 in Legacy mode.

1. Save your project and connect the SD card using a card reader or SD Card Access.
2. Open `AM-Grain-0.1.1-mpc-arm64.zip`. Copy the complete `Am MOD - VST - AM Grain` folder into `VST2 Plugins` at the root of your SD card. If the card has no `VST2 Plugins` folder, copy it from the ZIP. The final path is `SD:/VST2 Plugins/Am MOD - VST - AM Grain/VST/am-grain-arm64.so`.
3. Safely eject the card or end SD Card Access. Restart the MPC and boot Am MOD.
4. In **Am MOD Mixer → FX**, open the desired chain, select an empty slot and add **AM Grain** from the external effects list. Open the effect editor. **B3** switches between the parameter and graphic views. **DATA** changes the control bank.
5. Play audio through the chain and adjust **K3 (Mix)** in the first bank. **K1 (Freeze)** in the second bank freezes captured audio. The project saves the effect settings. The Freeze audio buffer is cleared on restart.

If AM Grain is missing, verify that Am MOD is running and that the binary is at the path above without an extra enclosing ZIP folder. Restart the MPC after correcting the path.


| Bank | K1 | K2 | K3 |
| --- | --- | --- | --- |
| 1 | Size (12–240 ms) | Density (2–32 grains/s) | Mix |
| 1 + Shift | Pitch (-12 to +12 semitones) | Spray | Position |
| 2 | Freeze | Reverse probability | Width |
| 2 + Shift | Feedback | — | — |

DATA changes the knob bank. Freeze captures up to the last four seconds of stereo audio and stops writing the history; tap its switch using the host's Loop+pad plugin action map, or turn K1 in the second bank. Unfreeze resumes capture. The teal waveform is the captured signal, the tinted zone is the potential start range, and moving coloured markers are actual grain positions and panorama. Amber grains play forward; blue grains play backward. No displayed waveform or grains are generated for decoration.
