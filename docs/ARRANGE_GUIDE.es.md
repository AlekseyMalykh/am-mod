> **r32e:** use the [current guide](USER_GUIDE-r32e.md). The older guide below is retained for reference; r32e instructions take precedence.

# Arrange — r32c

En Song, con el transporte detenido, **Shift+B1** abre Arrange. DATA elige tiempo, el fader elige pista; pulsar un pad de secuencia inserta un patrón independiente inmediatamente. Los bloques vinculados de proyectos antiguos conservan su vínculo.

Play reproduce desde el inicio; **Shift+Play** desde el cursor amarillo. Con Loop activado, el inicio lo determina la ventana del bucle. Sin selección explícita, Loop abarca del primer al último bloque. Shift+Note Repeat alterna Blocks/Tracks. En Tracks, DATA selecciona pista y el último elemento **+ Add track** crea una al pulsarlo. Erase elimina inmediatamente la pista y sus bloques; Shift− deshace.

Note Repeat + DATA/fader mueve bloques; Shift+Erase duplica después del original o en pistas nuevas debajo si hay colisión. Actions → Block → Colour ofrece colores con muestras visuales para patrones MIDI. Un clic DATA tras Range cambia o elimina la selección. Los pads silenciados aparecen grises con PM.

Seq Rec arma la grabación conjunta de Synth MIDI y Mic/Rear/USB. Play inicia, Stop/Seq Rec termina; B3 minimiza. Shift+B2 abre Routing. Espere a que se guarden los WAV. El conjunto de bloques comparte una operación Undo. Sample/Seq conserva su grabador Auto/Button con destinos de pads; termine una toma activa de Arrange antes de cambiar de grabador.

Detenga el transporte antes de abrir otro bloque; Knob FX permite el Mixer durante reproducción. Los cambios de mute y regiones se aplican sin reiniciar después de preparar el nuevo plan. El audio usa regiones WAV y Mixer FX sin crear muestras en otros pads. Guarde los WAV con el proyecto. Shift+B1 exporta mezcla/stems.

Límites: 32 pistas/patrones de biblioteca, 512 bloques, 128 compases, 256 MiB de audio decodificado sin streaming. Arrange sigue en beta; haga una copia del proyecto. La validación final en MPC está pendiente.

[Manual completo en inglés](ARRANGE_GUIDE.md) · [Cambios r32c](RELEASE_NOTES-r32c.es.md)
