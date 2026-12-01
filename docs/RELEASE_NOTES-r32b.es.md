# Am MOD r32b — grabación, mezclador y Piano Roll

1 de diciembre de 2026. Reúne Piano Test 1–5 sobre r32a para MPC Sample 1.3.0.12. Mismo código de funciones que Piano Test 5, recompilado con la versión r32b.

- **Sample Record:** K3 Auto/Button (Auto por defecto), K1/fader Level, K2 Balance/Pan. Selecciona destinos para todas las fuentes. Auto espera Threshold (−60 dB si está desactivado); Button graba inmediatamente, incluido el silencio. Los pads de grabación parpadean en rojo. Pulsar uno guarda sólo su grupo; los demás siguen grabando. Varias fuentes en un pad producen un WAV. Un pad libre inicia la siguiente toma del grupo. Stop, Sample Record y cerrar guardan las tomas iniciadas; la espera vacía no crea muestras.
- **Mixer Input/Synth:** panel FX Chain existente a la izquierda, medidores L/R grandes a la derecha; K1 Balance/Pan, K2 Output, K3 Monitor. Erase + pads 13–16 pide confirmar la eliminación del FX. Pad Bank + control restablece su parámetro.
- **Piano Roll:** Seq Record activa Write en el cursor, con velocity del pad y duración Grid. Gestos comunes de movimiento, copia/pegado, borrado, selección y Undo/Redo. Shift+pad selecciona la nota más cercana; B2 + pads selecciona filas completas.
- **Arrange:** panel K1–K3, cuadrícula según Grid, regreso desde Sample sin Stop. Corregidos los controles del Recorder oculto, la distribución de pads del Mixer y la entrada Synth Record al cambiar de modo. La secuencia normal se restaura después de Stop.

## Limitaciones

**Al salir de Arrange durante la reproducción, Step Edit puede seguir en la secuencia de servicio 128. Sus cambios no actualizan los bloques y pueden perderse al reconstruir Arrange. No edites Seq 128.** Para editar, detén Arrange y abre el bloque deseado o selecciona una secuencia normal. Abrir el Piano Roll de un bloque durante Play sigue bloqueado.

No se incluyen la separación de selección de reproducción/edición, la barra de transporte de colores ni la grabación independiente de otra secuencia mientras suena Arrange. Siguen pendientes Count In, destinos manuales de tomas Arrange, Route independiente hacia Mixer, menú de Piano Roll, nombres de secciones y Length/Bars con ampliación al pegar. Puede haber una pausa al guardar entre tomas del mismo grupo. Sin corrección independiente confirmada de Screen Mirror.

Los 16 informes de pruebas Test 5 coinciden con los hashes del código. r32b tiene una compilación y comprobación ARM/QEMU de carga y rutas de entrada nuevas. Falta validar la versión final en el MPC físico.

`am-mod-r32b.zip`: instalador. `am-mod-r32b-sampleboot.zip`: estructura `autorun/mods/AM-Mod/` para SampleBoot. Instala sólo una; ambas contienen la misma biblioteca. Instalador sin cambios desde r32a. Fuentes e informes en `SOURCE/`.

[Instalación](INSTALL.es.md) · [Notas completas en inglés](RELEASE_NOTES-r32b.md)
