# Am MOD r33a

**Compatibilidad con firmware 1.4 e integración de MPC Mix, manteniendo el soporte para firmware 1.3.**

Mezclador, efectos, Synth, herramientas de grabación y arreglador para **Akai MPC Sample**. Am MOD se inicia desde la tarjeta SD y ejecuta la aplicación en RAM; no flashea el MPC.

[English](README.md) · [Español](README.es.md) · [Русский](README.ru.md)

| Firmware del MPC | Versión correspondiente | Nombre en el menú de arranque |
|---|---|---|
| 1.3.0.12 | [r33a_1.3](https://github.com/AlekseyMalykh/am-mod/releases/tag/r33a_1.3) | Am MOD r33a · FW 1.3 |
| 1.4.0.8 | [r33a_1.4](https://github.com/AlekseyMalykh/am-mod/releases/tag/r33a_1.4) | Am MOD r33a · FW 1.4 |

**r33a es una versión preliminar.** Ambas compilaciones tienen pruebas automáticas; la versión 1.3 también inicia la aplicación real en una máquina virtual con el sistema 1.3 completo. La conexión, el audio y el control de MPC Mix se confirmaron en un MPC físico con OS 1.4 y la integración FIX3. Los últimos cambios de escritura de nombres en r33a aún necesitan confirmación física. [Notas y verificación](docs/RELEASE_NOTES-r33a.es.md).

## Novedades

- **Compatibilidad con OS 1.4:** perfiles propios de arranque y USB, conservando una compilación separada para OS 1.3. En OS 1.4 se utiliza por ahora la aplicación compatible 1.3 dentro de un entorno Legacy.
- **MPC Mix para iPhone/iPad:** el puente integrado conecta el MPC con la aplicación de mezcla y efectos del autor. Selecciona USB Stereo, activa MPC Mix en Mod Settings y reinicia el MPC.
- **Edición de bloques Arrange:** vista previa de la duración MIDI sobre la cuadrícula, unión de patrones MIDI adyacentes, ampliación del bloque al pegar y edición de su ventana trim/repeat/offset en Piano Roll.
- **Grabación:** asignaciones independientes de fuentes a las pistas preparadas y grabación simultánea compatible de Pads MIDI + audio físico, incluidos Rear L/R separados.
- **Exportación y nombres:** menú con barra de desplazamiento, etiqueta visible **Input (K1)** para **DATA / Pads**, prioridad de DATA en el diálogo de nombre y redibujado completo del campo para el cursor de Pads.
- **Arranque:** transferencia más temprana, gestión de la pantalla inicial y menos comprobaciones repetidas de archivos que no han cambiado durante el mismo inicio.

## MPC Mix — agradecimiento especial a orrpunk-art

**Muchísimas gracias a [orrpunk-art](https://github.com/orrpunk-art) por MPC Mix, el puente y el permiso para integrar y publicar este trabajo con Am MOD. Esta integración no existiría sin el trabajo y la generosidad del autor. Apoya el proyecto original y sigue sus novedades.**

**[MPC Mix: aplicación, descargas de AltStore e instrucciones](https://github.com/orrpunk-art/altstore)**

1. Instala MPC Mix siguiendo las instrucciones del autor.
2. En Am MOD abre **Project → Mod Settings → Quick**, selecciona **USB Stereo** y activa **MPC Mix**.
3. Reinicia el MPC, conecta el iPhone/iPad mediante un cable USB de datos y permite el acceso a la red local en la aplicación.
4. Abre **Sample** en el MPC y mueve **MAIN VOLUME** una vez para inicializar el nivel observado por el puente.

USB18 y MPC Mix son perfiles separados: USB18 desactiva el puente. Los cambios se aplican tras reiniciar la aplicación. La aplicación iOS la distribuye su autor y no se incluye en Am MOD.

[![Ver el vídeo](https://img.youtube.com/vi/jNHb4EHNuc0/hqdefault.jpg)](https://www.youtube.com/shorts/jNHb4EHNuc0)

[Ver en YouTube](https://www.youtube.com/shorts/jNHb4EHNuc0)

## Mezclador y efectos propios

A–H y Master, canales de Synth/entradas, rutas, envíos, medidores y hasta cuatro efectos por cadena. Abre el mezclador con **Knob FX** y sigue las etiquetas del canal y efecto seleccionados.

![Mezclador Am MOD](docs/media/r32e/mixer-r32e.png)

**Dynamic EQ · Multiband Compressor · Space Verb · De-esser**

![Efectos propios de Am MOD](docs/media/r32e/own-fx-r32e.png)

**Guitar:** AM Hush · Squeeze · Lift · Copper · Gravel · Wool · Tide · Orbit · Echo · Coil. También hay procesamiento de amplificador y pantalla/cabina.

![Tide, Orbit, Echo y Coil](docs/media/r32e1/pedals-r32e1.png)

**Radio:** modos Telephone / Walkie / Radio.

![Efecto Radio](docs/media/r32e1/radio-r32e1.png)

## Efectos Henry Skillz

**Muchísimas gracias a [Henry Skillz](https://github.com/Holla-Back-Entertainment/hs-mpc-plugins) por permitir incluir sus 16 efectos.** Su DSP no se ha modificado; se mantienen los créditos y no se publican las fuentes privadas del autor. [Avisos de terceros](NOTICE.md).

![16 efectos Henry Skillz](docs/media/r32c/henry-skillz-fx.png)

## Arrange, Synth y herramientas de muestreo

Crea arreglos con patrones MIDI y bloques WAV, utiliza instrumentos Synth independientes, edita bloques en Piano Roll y trabaja con Loop, Continue y un mapa de tempo Step/Linear. La grabación de Pads, Synth y audio utiliza los flujos compatibles de Arrange; los pases nuevos se oyen después de Stop y un nuevo Play.

Se conservan las herramientas de Step Edit/Events, acordes y escalas, búsqueda/preescucha del Browser, pad EQ, resampling, monitorización de entradas, USB SD Card Access y Screen Mirror.

![Arrange](docs/media/r32/arrange-r32.png)

Las imágenes proceden de versiones anteriores y de los renderizadores de la interfaz con datos de prueba; no son fotografías de todos los flujos de r33a.

## Instalación

1. Haz una copia de seguridad de proyectos y tarjeta. Elige el paquete para **el sistema que ya está instalado en el MPC**.
2. Recomendado: utiliza el instalador actualizado y un ZIP r33a local. Conserva el gestor de arranque y otros mods; no sustituyas manualmente el autorun raíz del gestor.
3. Para **OS 1.4**, proporciona tu propio archivo local de **firmware/aplicación 1.3.0.12** cuando se solicite. El instalador comprueba y prepara la aplicación compatible localmente. Los ZIP públicos no contienen firmware ni aplicación de Akai.
4. Expulsa la tarjeta de forma segura y reinicia el MPC. Selecciona **Am MOD r33a · FW 1.3** o **Am MOD r33a · FW 1.4** y comprueba la versión en **Mod Settings → About**.

[Instalación completa](docs/INSTALL.es.md) · [Audio USB y MPC Mix](docs/USB_GUIDE.es.md) · [Manual](docs/USER_GUIDE-r33a.es.md)

## Correcciones y límites actuales

Se incluyen las correcciones de confirmación B3 en Step Edit, bloques/pegado y ventana de Piano Roll, recuperación de la red USB para MPC Mix y manejo de entrada/nombres. El informe del dispositivo también identificó por qué faltaba la etiqueta K1: ahora se reconoce la pantalla Export como propietaria de ese pie.

Mixdown y ambos modos Stems siguen siendo las opciones activas. **Sequence, MIDI song y MIDI sequence están al final, desactivados y marcados “Available in future releases”.**

Arrange y su grabación siguen en beta. No se incluyen la exportación de audio con tempo variable, la reproducción inmediata de nuevos pases grabados, el port completo a la aplicación nativa 1.4, project-store/8789 ni la navegación remota de Chop. Los nombres de canales USB18 y la matriz completa de pruebas físicas siguen pendientes. Conserva una versión que funcione y copias independientes de tus proyectos.

[CHANGELOG](CHANGELOG.md) · [Notas](docs/RELEASE_NOTES-r33a.es.md) · [Compilación](docs/BUILD.md) · [LICENSE](LICENSE) · [NOTICE](NOTICE.md)

Proyecto comunitario no oficial, sin afiliación con Akai/inMusic. Gracias a orrpunk-art, Henry Skillz, Leusha, los autores del SDK y de los gestores de arranque, Virtual MPC Sample y todas las personas que prueban Am MOD.
