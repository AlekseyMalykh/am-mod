# Am MOD r32b

**Arrange, mezclador, sintetizador integrado, efectos ilustrados, Piano Roll y herramientas MIDI para Akai MPC Sample.**

[English](README.md) · [Русский](README.ru.md) · **Español** · [Descargar r32b](https://github.com/AlekseyMalykh/am-mod/releases/tag/r32b)

> **r32b — Arrange y la grabación en Arrange son funciones beta.** El arreglo se guarda dentro del proyecto, y el firmware original o las versiones anteriores de Am MOD pueden perderlo si vuelven a guardar ese proyecto. Haz antes una copia de tus proyectos y de la tarjeta, y por favor informa de los problemas.

Am MOD arranca desde una tarjeta SD con el firmware **1.3.0.12**. La aplicación se ejecuta en RAM; el firmware instalado no se reescribe. Arranca sin la tarjeta del mod para usar el firmware original.

![Arrange r32: recording into Arrange, waveforms, pattern notes, grouped Actions, Mixer during playback](docs/media/r32/arrange-r32.png)


## Cambios de r32b

Sample Record Auto/Button con grupos de pads independientes, controles Input/Synth del Mixer, gestos comunes y Write del Piano Roll, paneles K/Grid de Arrange y correcciones al cambiar de modo. [Cambios y limitaciones](docs/RELEASE_NOTES-r32b.es.md).

**Problema conocido:** al salir de Arrange durante Play, Step Edit puede seguir en la secuencia de servicio 128. Sus cambios no actualizan la canción y pueden sobrescribirse. Detén Arrange antes de abrir un bloque o elegir una secuencia normal para editar.

## Novedades de r32

- **Varias entradas a la vez** — el sintetizador y la entrada elegida Mic / Rear / USB son fuentes independientes con sus propias páginas en el mezclador (nivel, panorama, mute, monitor, medidores), cadena FX y salida (Master o A–H). Rear puede ser un par estéreo o dos entradas mono. **Sample Record** graba varias fuentes en una toma (un WAV por pad o una mezcla), en seco, tras Source FX o tras Track FX.
- **Grabar audio en Arrange (beta)** — **Seq Rec** arma, **Play / Shift+Play** inician la toma, **Stop** o **Seq Rec** la terminan mientras la canción sigue sonando, **Seq Rec** durante la reproducción hace punch-in. Las tomas son bloques de audio con su **forma de onda**; se pueden recortar, cortar con Chop y unir. B1 atrás, B2 ajustes, B3 minimizar.
- **Mezclador durante la reproducción** — Knob FX abre el mezclador mientras suena Song o Arrange; **B1 (Exit)** vuelve sin parar.
- **Arrange más ordenado** — **B2** Follow, **B3** Actions, **Shift+B1** exportar, **Shift+B2** Range, **Shift+B3** New; Actions agrupado en carpetas que se abren y cierran; **Mute** silencia los bloques seleccionados; los bloques de patrón muestran sus notas; un pad de secuencia añade su bloque sin confirmar; Empty pattern llena el hueco libre; fila de título fina con posición y tempo.
- **Complementos FX opcionales** desde `AmMod/Addons/` en la tarjeta. **Los efectos HS integrados ya no se incluyen**; los proyectos que los usaban se abren y esas ranuras dejan pasar el sonido.
- **Correcciones:** la grabación en Arrange no se podía parar, Sample Record + Stop salía de Arrange, Play / doble Stop durante la reproducción, botones atrapados detrás del mezclador, el filtro de Add Effect se reiniciaba, 16 Levels en la página Synth, Empty pattern junto a un bloque, un fallo tras guardar una grabación en Arrange. [Todos los cambios](docs/RELEASE_NOTES-r32.es.md).
- Se mantiene de r31a: Arrange con bloques Seq y patrones, Piano Roll dentro de un bloque, renombrar, carpeta `Logs/`, menú del botón de encendido; mezclador con 8 pistas, Input y Master, sintetizador de cinco módulos, Input ROUTE, herramientas MIDI, importación PGM/XPM, Sample Swap, compatibilidad con D.S.B, SampleBoot y mpc-boot-thingy.

[Notas de la versión](docs/RELEASE_NOTES-r32.es.md) · [Guía de Arrange](docs/ARRANGE_GUIDE.es.md) · [Instalación](docs/INSTALL.es.md) · [Guía de uso](docs/USER_GUIDE.es.md) · [Sintetizador](docs/SYNTH_GUIDE.es.md) · [Menús de arranque](docs/BOOTLOADERS.es.md)

## Instalar y arrancar

1. Haz copia de tus proyectos, samples y ajustes de la tarjeta.
2. Descarga `am-mod-r32a.zip` y `MPC-Sample-Mod-Installer.exe` de la versión indicada arriba. En macOS/Linux usa el instalador en Python.
3. Conecta la tarjeta con un lector o SD Card Access, elige el ZIP y la tarjeta y pulsa Install. El instalador detecta el tipo de arranque (tarjeta simple, D.S.B, SampleBoot, mpc-boot-thingy); no sustituyas a mano la carpeta raíz `autorun` de un menú de arranque.
4. Expulsa la unidad con seguridad, sal de SD Card Access y apaga y enciende el MPC. En una tarjeta con menú elige **AM Mod**. La pantalla de arranque y **Project → Mod Settings → About** muestran la versión.

Usa exFAT y una etiqueta de volumen ASCII como `MPC`, sin espacios. FAT32 sigue siendo experimental. El instalador copia `autorun/`; no copia tus proyectos. [Instalación y recuperación](docs/INSTALL.es.md).

## Orientación rápida

| Desde | Acción |
|---|---|
| Song, transporte parado: **Shift+B1** | **Arrange**; B1 atrás, Shift+B1 exportar el arreglo |
| Arrange: tocar un pad de secuencia | Añadir esa secuencia en el cursor al instante |
| Arrange: mantener **Note Repeat** + DATA / fader | Mover el bloque o la selección |
| Arrange: **B3** / **B2** / **Mute** | Actions (carpetas Pattern / Block / Track / Song) / Follow / silenciar los bloques seleccionados |
| Arrange: **Shift+B2** / **Shift+B3** | Range / bloque nuevo |
| Arrange: **Seq Rec** y luego **Play** | Grabar audio en el arreglo; Stop o Seq Rec terminan la toma, Seq Rec durante la reproducción hace punch-in |
| Arrange: Play / **Shift+Play** / **Loop** | Desde el inicio / desde el cursor / bucle |
| Piano Roll del bloque: **Shift+pads**, **Shift+Erase** | Seleccionar filas / copiar y pegar |
| Knob FX | Mezclador; pads 1–8 = A–H, 13 = Synth, 15 = Input, 16 = Master (también mientras suena Song o Arrange; **B1 Exit** vuelve) |
| Pad 13 del mezclador, luego Loop + pad / + − / DATA | Módulos y páginas del sintetizador |
| Shift+Sample (cualquier pantalla) | Lista Input ROUTE |
| Pads 9–12 del mezclador | Cuatro ranuras de inserción en serie |
| FX: Shift+Erase / Shift+B2 / Shift+B3 | Copiar / Pegar / Chain Bypass |
| Piano Roll: mantener DATA + encoder + fader | Seleccionar un área |
| Mantener Stop y luego Chop | Afinador de samples |
| Step Edit → Events/Steps → Knob FX | Piano Roll; B1 vuelve |
| Shift+Pad8 → B2 Map / Log | MIDI Monitor y mapas MIDI |
| Browser → Shift+B1 / Shift+B2 | Sample Swap / importar programas |
| Shift+Pad16 → Mod Settings → About | Modo, audio USB, paleta, pantalla, **Exit to bootloader** |
| Botón de encendido | B1 Cancel / B2 Bootloader / B3 Power off |

## Arrange en cinco pasos

1. Graba unas secuencias como siempre en Seq.
2. Abre **Song → Shift+B1**. Elige una fila con el fader, coloca el cursor con DATA, **toca un pad de secuencia** y confirma con B3. Repite en otras filas.
3. **Play** (o **Shift+Play** desde el cursor). Activa **Loop** para repetir un rango, una selección o un bloque.
4. Abre un bloque (**B3 Open**) para editarlo en el Piano Roll. En un bloque Seq editas la propia secuencia; mantén **B2 + pads y luego B3** para separar filas en un patrón propio para variaciones.
5. **Shift+B1** exporta el arreglo con el Song Export original (mezcla o stems). Guarda el proyecto.

## Mezclador y efectos

![Mezclador: vista general, cadena FX, envíos, Input ROUTE y efectos ilustrados](docs/media/r31a/mixer-es.png)

Las ocho pistas A–H, Master e Input tienen cuatro ranuras de inserción en serie. Las pistas tienen envíos, el compresor tiene sidechain y cada efecto tiene su propia ilustración que reacciona a la señal. Amp Sim tiene voces adicionales de guitarra y bajo; son presets originales de AIR Amp Sim, no capturas medidas de amplificadores. [Galería](docs/FX_GALLERY.md) · [Referencia de mandos](docs/FX_KNOB_LAYOUT.ru.md).

<table><tr><td><img src="docs/media/fx/tape-delay.gif" alt="Tape Delay" width="100%"></td><td><img src="docs/media/fx/amp-models.gif" alt="Voces de amplificador" width="100%"></td></tr><tr><td><img src="docs/media/fx/shimmer-reverb.gif" alt="Shimmer" width="100%"></td><td><img src="docs/media/fx/vinyl.gif" alt="Vinyl" width="100%"></td></tr></table>

Las imágenes salen de los pintores de producción con datos de prueba y una fuente sustituta (`docs/media/r31a/build_images.py`); son ilustraciones, no fotos de un MPC físico.

El USB empieza en Stereo Master. **Mod Settings → Quick → USB audio → Master + A–H** y reiniciar activa **18 canales**: Master 1/2, A 3/4 … H 17/18. Desactiva la monitorización de entrada en la DAW si su reproducción vuelve al MPC, para evitar realimentación. SD Card Access detiene la reproducción y el audio mientras la tarjeta está compartida. [Guía USB](docs/USB_GUIDE.md).

## Menús de arranque

Am MOD puede estar en una tarjeta simple, bajo **D.S.B Boot** (`autorun/os/AM-Mod/`), **SampleBoot** (`autorun/mods/AM-Mod/`) o **mpc-boot-thingy**. **Exit to bootloader** (Mod Settings → About, o **B2** en el diálogo del botón de encendido) guarda una copia del proyecto y vuelve al menú de D.S.B o SampleBoot; con otros cargadores arranca el firmware original. [Menús de arranque](docs/BOOTLOADERS.es.md).

## Registros e informes de error

El mod escribe sus registros en **`Logs/`** dentro de su carpeta: `autorun/Logs/` en una tarjeta simple, `autorun/mods/AM-Mod/Logs/` con SampleBoot, `autorun/os/AM-Mod/Logs/` con D.S.B. Cada arranque sobrescribe la sesión anterior. **Report a bug** del instalador los reúne (y las ubicaciones antiguas) en un ZIP. [Informar de un error](docs/FEEDBACK.md).

## Estado y planes

r32 se probó en el laboratorio QEMU de MPC Sample (ARM, aplicación original 1.3.0.12): grabación en Arrange, punch-in, el mezclador durante la reproducción, los nuevos botones de Arrange, Mute, Actions por carpetas y el cargador de complementos FX. Las entradas y la grabación se usaron en un MPC físico con las versiones Input Test; **el paquete r32 final aún necesita una prueba en el equipo**. Las comprobaciones automáticas host/ARM/QEMU no sustituyen la prueba en un MPC físico.

Próximo en Arrange: secciones con nombre, canciones de más de 128 compases, grabación MIDI en patrones, importación de archivos MIDI y limpieza de los pads de audio preparados `Arrange-…`. SampQOL, D.S.B, SampleBoot y los complementos FX de terceros se descargan aparte y no se incluyen aquí.

[Limitaciones conocidas](docs/KNOWN_ISSUES.md) · [Informar de un error](docs/FEEDBACK.md) · [Compilación](docs/BUILD.md) · [Registro de cambios](CHANGELOG.md) · [Licencia](LICENSE)

Proyecto no oficial, sin relación con Akai/inMusic. Gracias a Leusha, Henry Skillz (D.S.B), a los autores de SampleBoot y Virtual MPC Sample y a la comunidad. Los componentes de terceros mantienen sus licencias; ver [NOTICE](NOTICE.md).
