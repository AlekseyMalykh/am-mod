# Am MOD r32c

2 de diciembre de 2026. Arrange y su grabación siguen en beta; conserve una copia de sus proyectos. La validación final en hardware está pendiente.

- Nuevas inserciones/copias MIDI independientes, Synth directamente melódico y miniaturas con altura/duración.
- Shift+Play desde el cursor amarillo; con Loop de Arrange, desde el inicio de su ventana.
- Foco Blocks/Tracks, + Add track, borrado inmediato de pista con Undo, duplicado en pistas inferiores cuando no cabe, colores MIDI con muestras visuales, PM para filas silenciadas y selección Range corregida.
- Grabación simultánea Synth MIDI + Mic/Rear/USB, Count-in, punch-in, destinos separados y un Undo para toda la toma. Sample/Seq recupera su contexto Auto/Button/pads.
- Monitor físico compartido con Input Config; Synth deja de silenciar temporalmente el micrófono.
- Reproductor WAV independiente mediante Mixer FX, cambios en vivo y exportación sin crear muestras en otros pads. Límite de audio decodificado: 256 MiB, sin streaming.
- Controles musicales K de 16 Levels en panel turquesa, incluso en Arrange; Caps Lock en pad 12 y correcciones de transporte/espectros.
- Dynamic EQ, Multiband Compressor, Space Verb y De-esser con DSP y pantallas propias.
- Los 16 FX de Henry Skillz incluidos; controles duplicados eliminados y seis pantallas diferenciadas, sin cambiar el DSP del autor.

**¡Gracias a Henry Skillz por permitir el uso de sus efectos en Am MOD!** [Autor](https://github.com/Holla-Back-Entertainment/hs-mpc-plugins). Los componentes del autor conservan sus condiciones; sus fuentes privadas no se publican. [NOTICE](../NOTICE.md).

![Los 16 FX de Henry Skillz](media/r32c/henry-skillz-fx.png)

Renderizadores de producción con PCM de prueba y fuente sustituida; no es una fotografía del dispositivo.

Pruebas host/ARM/QEMU/UBSan y carga completa del preload. Pendiente: overdub en bloques existentes, varios Synth independientes, automatización, streaming y VST. [Lista completa en inglés](RELEASE_NOTES-r32c.md) · [Arrange](ARRANGE_GUIDE.es.md) · [Planes](ROADMAP.md).
