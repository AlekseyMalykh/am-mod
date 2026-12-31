# Am MOD r35c-fix3

Akai MPC Sample · [English](README.md) · [Русский](README.ru.md) · [Español](README.es.md)

[Descargar r35c-fix3 para FW 1.4.0.8 Legacy](https://github.com/AlekseyMalykh/am-mod/releases/download/r35c-fix3/am-mod-r35c-fix3_1.4.zip) · [SampleBoot ZIP](https://github.com/AlekseyMalykh/am-mod/releases/download/r35c-fix3/sampleboot-r35c-fix3_1.4.zip) · [Instalador](https://github.com/AlekseyMalykh/am-mod/releases/download/r35c-fix3/MPC-Sample-Mod-Installer.exe) · [Versión](https://github.com/AlekseyMalykh/am-mod/releases/tag/r35c-fix3)

Se necesita tu copia local de la aplicación Akai 1.3.0.12. Haz una copia de seguridad de tus proyectos. Las pruebas en el dispositivo siguen pendientes. Para firmware 1.3.0.12 usa [r34c](https://github.com/AlekseyMalykh/am-mod/releases/tag/r34c).

[AM Grain 0.4.0](https://github.com/AlekseyMalykh/am-mod/releases/download/r35c-fix3/AM-Grain-0.4.0-mpc-arm64.zip) · [AM Grain RU / EN](docs/AM-Grain-INSTALL.md) · [Практикум r35c-fix3](docs/PRACTICE.ru.md) · [PDF r35a](https://github.com/AlekseyMalykh/am-mod/releases/tag/r35a)

En **Steps y Events**, pulsa **Shift + Knob FX** para los controles rápidos de Am MOD. B1 cierra el panel. Knob FX abre Piano Roll. Note Length muestra los pasos en una cuadrícula 4×4. Steps → 16 Levels conserva el estado de Write. Pulsa Seq Rec para escribir y Sample Record para alternar notas.

## Efectos y pantallas

Vistas de efectos y afinador generadas por software para r35b.

Graphic EQ | Tape Delay | Amp Sim
:---:|:---:|:---:
![Graphic EQ](docs/media/r35b/eq.png) | ![Tape Delay](docs/media/r35b/tape-delay.png) | ![Amp Sim](docs/media/r35b/amp.png)

OptoCat Comp | Radio | Drum Color
:---:|:---:|:---:
![OptoCat Comp](docs/media/r35b/opto.png) | ![Radio](docs/media/r35b/radio.png) | ![Drum Color](docs/media/r35b/drum.png)

Arrange | WAV | Mixer
:---:|:---:|:---:
![Arrange](docs/media/r34-rc1/arrange-timeline.png) | ![WAV](docs/media/r34-rc1/audio-editor.png) | ![Mixer](docs/media/r34-rc1/mixer-overview.png)

Synth | Note | Key
:---:|:---:|:---:
![Synth](docs/media/r34b/synth-k-panel.png) | ![Note](docs/media/r35b/note.png) | ![Key](docs/media/r35b/key.png)


- Arrange independiente, edición de audio, superposiciones/crossfades, Combine de WAV, exportación de muestras y Freeze de Pads/Synth.
- AM Synth e instrumentos externos ARM64 VST2/CLAP de [SampleMods](https://samplemods.com/). Elegir instrumento: Shift+DATA. B3: Hold note; Shift+B3: interfaz/parámetros del instrumento.
- Mantener Loop en el editor de un plugin abre una matriz 4×4: pads para acciones, DATA para páginas, Shift+pad para la opción anterior. Soltar Loop para volver.
- Vigilar DSP mediante CPU/AUD/RAM/DV/SV, Developer Info, Late y Synth load.
- Instalación universal con autorun normal, SampleBoot, D.S.B Boot y mpc-boot-thingy. Usar el instalador para conservar el menú y otros módulos.
- MPC Mix: gracias a [orrpunk-art](https://github.com/orrpunk-art), [aplicación e instrucciones](https://github.com/orrpunk-art/altstore). Efectos Henry Skillz: gracias a [Henry Skillz](https://github.com/Holla-Back-Entertainment/hs-mpc-plugins).

[Descripción completa en inglés](docs/RELEASE_NOTES-r35c-fix3.md) · [Descripción en ruso](docs/RELEASE_NOTES-r35c-fix3.ru.md). Audio completo en RAM, presupuesto Arrange 256 MiB; streaming y ampliaciones MIDI/automatización siguen en el plan. La versión 1.4 utiliza la aplicación 1.3 Legacy.
