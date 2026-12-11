# Am MOD r32e1

Para MPC Sample con firmware **1.3.0.12**. Se ejecuta desde SD en RAM, sin flashear el firmware.

Añade cuatro pedales a Guitar: **Tide** (chorus estéreo), **Orbit** (phaser de seis etapas), **Echo** (delay con ping-pong) y **Coil** (reverb de muelles). Los seis pedales anteriores conservan sus identificadores y parámetros. Echo usa milisegundos, sin sincronización al tempo.

**Radio**, en Emulator, ofrece **Telephone**, **Walkie** y **Radio**, con distinto filtrado, saturación e ilustración. Controles: Mode, Tone, Drive, Noise, Mix, Output. Noise está apagado por defecto; la señal procesada es mono y la parte seca conserva el estéreo. Los efectos se guardan en el proyecto y usan los controles habituales de bypass y copy/paste.

El metrónomo empieza al **80%** en proyectos nuevos o antiguos sin este ajuste. Cambia Project → Mod Settings → Quick → Metronome Volume y **guarda el proyecto** para restaurar su nivel al cargarlo, incluidos 0% y 100%.

La grabación MIDI/audio, Count-in y Loop Record de canciones compatibles Pads/Synth/WAV utilizan el reloj propio de Arrange y su mapa de tempo Step/Linear. Los pases de audio se cortan por fotogramas PCM sin acumular errores de redondeo.

Arrange sigue en beta: **los pases nuevos, Overdub/Replace y Undo de grabación se oyen después de Stop y un nuevo Play**. Loop MIDI+audio combinado no está habilitado. La exportación usa la ruta anterior y bloquea el tempo variable. No incluye el puente MPC Mix, el port a 1.4, VST ni Freeze/Bounce. No se declaran resueltos los crujidos Linear ni Save/USB EIO.

Las pruebas de software incluyen ARM/QEMU, sanitizadores, DSP, grabación, archivo nativo y preload/input routes. La validación física de esta versión sigue pendiente. Conserva copias del proyecto y sus WAV antes de usar firmware o mods antiguos.

[English](RELEASE_NOTES-r32e1.md) · [Русский](RELEASE_NOTES-r32e1.ru.md) · [Guía](USER_GUIDE-r32e1.es.md)
