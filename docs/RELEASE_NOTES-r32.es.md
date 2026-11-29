# Am MOD r32 — notas de la versión

[English](RELEASE_NOTES-r32.md) · [Русский](RELEASE_NOTES-r32.ru.md) · **Español**

Para el **firmware original de Akai MPC Sample 1.3.0.12**. Continúa r31a; el firmware instalado nunca se reescribe. **Arrange y la grabación en Arrange son funciones beta**: haz una copia de tus proyectos antes de arreglarlos o grabar en ellos.

![Arrange en r32](media/r32/arrange-r32.png)

## r32a — corrección del límite de la biblioteca de patrones

- **Corregido:** añadir una secuencia a Arrange podía fallar con *Pattern library limit* en proyectos usados durante un tiempo. Cada toque de un pad de secuencia ocupaba un hueco nuevo de la biblioteca de 32 patrones y borrar el bloque no lo liberaba. Ahora todos los bloques de una secuencia comparten una entrada, y las entradas que ningún bloque usa (y los patrones vacíos sin uso) se eliminan solas cuando hace falta sitio. Los proyectos existentes se reparan la próxima vez que añadas un bloque.
- Mensajes más claros cuando Arrange está realmente lleno: *Pattern library full (32)*, *Arrange: 32 rows max*, *Arrange: 512 blocks max*.
- La pantalla de arranque y About muestran r32a.

## Resumen

- **Varias entradas a la vez.** El sintetizador y las entradas externas (Mic, Rear, USB) son ahora fuentes separadas con su propio nivel, panorama, monitorización, efectos y salida. Sample Record puede grabarlas juntas.
- **Graba audio directamente en Arrange.** Las tomas se convierten en bloques de audio en la línea de tiempo y muestran su forma de onda. Seq Rec arma la grabación, Play la inicia; puedes grabar nuevos fragmentos mientras la canción sigue sonando.
- **Mezclador durante la reproducción.** El mezclador se abre desde Song o Arrange en reproducción y B1 vuelve sin detener la música.
- **Arrange más ordenado:** los bloques de patrón muestran sus notas, el menú Actions está agrupado en carpetas, nueva distribución de botones, Mute para bloques y una fila de título fina con la posición y el tempo.
- **Efectos adicionales (add-on)** opcionales desde la tarjeta (`AmMod/Addons/`). Los efectos HS integrados ya no forman parte de Am MOD.

## Entradas y mezclador

- **Fuentes independientes.** El sintetizador y la entrada externa elegida (Mic, Rear o USB) tienen cada uno su página en el mezclador: nivel, panorama o balance, mute, monitorización y medidores de entrada. Rear funciona como un par **estéreo** o como dos entradas mono separadas (**Split**).
- **Efectos y enrutamiento por fuente.** Cada fuente tiene su cadena de efectos y su salida: Master o una de las pistas A–H. Varias fuentes pueden compartir una pista. Los ajustes se guardan con el proyecto.
- **16 Levels en la página Synth** abre el sintetizador con su teclado en los pads.
- **Mezclador durante la reproducción.** Knob FX abre el mezclador mientras suena Song o Arrange, y **B1 (ahora rotulado Exit)** vuelve a la pantalla Song / Arrange sin detener la música.
- **Lista Add Effect:** el filtro K3 se mantiene al volver a abrir la lista o al pulsar de nuevo el pad del slot.

## Sample Record con varias fuentes

- Un solo Start / Stop graba todas las fuentes armadas a la vez: un WAV por pad o una mezcla en un solo pad.
- Cada fuente puede grabarse **Dry**, después de sus **Source FX** o después de todo el **Track FX**.
- **B2 To Seq** sigue colocando la toma en la secuencia.
- Ajustes: clic en DATA para editar una fila, girar para cambiar, otro clic para guardar.

## Grabación en Arrange (beta)

En Arrange, la grabadora se abre con **Seq Rec** (armada) o con **Sample Record** (sin armar). La ventana muestra las fuentes y las pistas de destino.

| Control | Resultado |
|---|---|
| **Seq Rec** | Armar / desarmar. La luz de Seq Rec parpadea mientras está armada |
| **Play** / **Shift+Play** | Reproducir y grabar desde el inicio / desde el cursor |
| **Stop** o **Seq Rec** durante una toma | Terminar la toma; la reproducción continúa |
| **Seq Rec** durante la reproducción | Pinchar: grabar un nuevo fragmento desde la posición actual |
| **Stop**, **Stop** | Detener; el segundo Stop silencia todo |
| **B1** | Volver a la línea de tiempo de Arrange (la reproducción continúa) |
| **B2** | Ajustes de la grabadora |
| **B3** | Minimizar: se sigue grabando con la vista normal de Arrange, medidores en las filas grabadas y un clip que crece |

- Las tomas se convierten en **bloques de audio** en la posición donde se grabaron. Si una toma se solaparía con un bloque de su fila, va a una fila nueva.
- Los bloques de audio muestran su **forma de onda**. Se pueden recortar (punto de entrada y longitud), cortar con **Chop**, unir fragmentos contiguos de la misma toma y empezar la reproducción dentro de un bloque con Shift+Play.
- Si se borró el sonido de un pad grabado, su bloque se omite al reproducir con un aviso (*Missing audio*). Recupera el sonido con Undo o cargando el WAV original en ese pad.
- La grabación termina al final de la canción.

## Arrange

- **Nueva distribución de botones.** **B2** Follow sí / no (la vista sigue el cabezal), **B3** Actions. Con Shift: **Shift+B1** Export, **Shift+B2** Range, **Shift+B3** bloque nuevo. Abre un bloque con **Shift+DATA**; edita su posición y longitud manteniendo **Note Repeat**.
- **Actions en carpetas.** Pattern, Block, Track y Song son carpetas: pulsa para abrir, pulsa otra vez para cerrar. Se recuerdan las carpetas abiertas.
- **Mute** silencia los bloques seleccionados o el bloque bajo el cursor; otra pulsación los reactiva. Los bloques silenciados se ven grises y no suenan.
- **Los bloques de patrón muestran sus notas** como pequeños cuadrados, una fila por pad. Los bloques de audio muestran su forma de onda.
- **El pad de una secuencia añade su bloque al instante**, sin ventana de confirmación.
- **Empty pattern** ocupa el espacio libre hasta el siguiente bloque de la fila. Si el lugar está ocupado, Arrange lo indica en vez de fallar.
- **Play durante la reproducción** reinicia desde el principio, **Shift+Play** desde el cursor.
- **Fila de título fina** con la posición del cabezal (o del cursor) y el tempo; el espacio ganado es para las filas.
- **Renombrar:** Shift+Erase borra el nombre entero; al elegir una letra con DATA, los pads cambian al teclado correspondiente (mayúsculas, minúsculas o cifras).

## Efectos adicionales y efectos HS

- Am MOD puede cargar **efectos adicionales (add-on)** opcionales desde la tarjeta: `AmMod/Addons/<nombre>/addon.so`. Aparecen en la lista Add Effect junto a los integrados. Sin esa carpeta no cambia nada. El formato se describe en `SOURCE/sd-mod-session/src/am_fx_addon.h`.
- **HS Saturator, HS Bass Focus y HS Heat ya no vienen integrados en Am MOD.** Los proyectos que los usan siguen abriéndose; esos slots dejan pasar el sonido sin procesar. Los efectos de Henry Skillz los distribuye su autor por separado.

## Correcciones

- La grabación en Arrange no se podía detener, y el final de una toma detenía toda la canción.
- Sample Record seguido de Stop en Arrange llevaba a la pantalla Sample.
- Play y Shift+Play no hacían nada durante la reproducción; el segundo Stop no silenciaba los sonidos.
- Al final de la canción Arrange se detiene ahora igual que con Stop: los pasos de Song se restauran solo cuando el transporte se ha parado.
- La ventana Arrange Record abierta detrás del mezclador retenía B1–B3, DATA, Seq Rec, los knobs y el fader, y la pantalla Sample dejaba de responder.
- Pulsar el pad del slot FX libre reiniciaba el filtro de Add Effect; HS Saturator aparecía dos veces con el add-on HS instalado.
- 16 Levels no hacía nada en la página Synth del mezclador.
- Un patrón vacío en el cursor fallaba (*Invalid pattern operation*) si chocaba con el siguiente bloque.
- Shift+B3 con la grabadora minimizada abría la grabadora en vez de Actions.
- De Input Test 5d–5f: un cierre tras guardar una grabación en Arrange (el Undo original leía información de tipo inexistente), el diálogo de apagado no aceptaba los botones con una ventana del mod abierta, y la grabación no empezaba tras borrar el sonido de un pad grabado.

## Estado

Probado en el laboratorio QEMU de MPC Sample (ARM, aplicación original 1.3.0.12): grabación, pinchado, reinicio, doble Stop, mezclador durante la reproducción, los nuevos botones de Arrange, Mute, Actions en carpetas, renombrar y la carga de efectos adicionales. Las funciones de grabación también se usaron en un MPC físico en las versiones Input Test hasta la 5f. **El paquete final r32 aún no se ha probado en un MPC físico.** La forma de onda de grabaciones reales (el micrófono del laboratorio está en silencio) y los colores de los pads al escribir texto necesitan comprobarse en el aparato.

## Límites

- La grabación termina al final de la canción; aún no se admiten canciones de más de 128 compases.
- Los bloques de audio recortados o reproducidos desde dentro se preparan en pads libres (aparecen como samples `Arrange-…`) y ocupan memoria del proyecto; todavía no se limpian automáticamente.
- No se puede abrir un bloque mientras suena la canción.
- Seq 128 es el slot de servicio de Arrange.
- El firmware original y versiones antiguas de Am MOD pueden perder los datos de Arrange al volver a guardar un proyecto.

[Guía de Arrange](ARRANGE_GUIDE.es.md) · [Limitaciones conocidas](KNOWN_ISSUES.md) · [Instalación](INSTALL.es.md) · [Historial de cambios](../CHANGELOG.md)
