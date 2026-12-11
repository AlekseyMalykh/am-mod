# Am MOD r32e1

Cuatro pedales nuevos (Tide, Orbit, Echo, Coil), Radio con modos Telephone/Walkie/Radio, nivel del metrónomo por proyecto (80% inicial) y grabación con el reloj de Arrange. Los pases nuevos se oyen tras Stop y un nuevo Play. [Cambios y límites](docs/RELEASE_NOTES-r32e1.es.md).

**Mezclador, efectos, Synth y arreglador para Akai MPC Sample.**

[English](README.md) · [Русский](README.ru.md) · [Español](README.es.md) · [Descargar r32e1](https://github.com/AlekseyMalykh/am-mod/releases/tag/r32e1)

Firmware **1.3.0.12**. Desde SD en RAM, sin modificar firmware. Sin la tarjeta del mod se inicia el sistema original.

Mapa de tempo Step/Linear, reproducción independiente de Arrange, inicio dentro de Loop y seis pedales. Correcciones de colores, navegación circular y chops en Steps; ajuste exacto de compases y nuevos atajos.

[Cambios (EN)](docs/RELEASE_NOTES-r32e1.md) · [Manual r32e1 (EN)](docs/USER_GUIDE-r32e1.md)

| Control | r32e1 |
|---|---|
| Steps K1 / Shift+K1 | 1, 2, 4, 8…128 compases / exacto 1…128 |
| Steps/Events Stop+DATA | Izquierda: inicio; derecha: último paso |
| Steps/Events Stop+Play | Escuchar sin iniciar transporte |
| Seq Shift+K1 / Shift+K3 | Bars original / color |
| Mod Settings → Quick | Metronome volume 0…100% |
| Arrange: mantener Tempo | Mapa de tempo |

## Mixer

![Mixer r32e](docs/media/r32e/mixer-r32e.png)

## Am MOD FX + Guitar

Dynamic EQ · Multiband Compressor · Space Verb · De-esser.

**AM Hush · Squeeze · Lift · Copper · Gravel · Wool · Tide · Orbit · Echo · Coil**.

![Am MOD DSP and pedals](docs/media/r32e/own-fx-r32e.png)

![Tide, Orbit, Echo, Coil](docs/media/r32e1/pedals-r32e1.png)

![Telephone, Walkie, Radio](docs/media/r32e1/radio-r32e1.png)

## Henry Skillz FX

**¡Gracias Henry Skillz por permitir incluir los 16 efectos!** DSP original sin cambios; fuentes privadas no publicadas. [Henry Skillz](https://github.com/Holla-Back-Entertainment/hs-mpc-plugins). [NOTICE](NOTICE.md).

![16 Henry Skillz effects](docs/media/r32c/henry-skillz-fx.png)

## Arrange

![Arrange](docs/media/r32/arrange-r32.png)

Knob FX abre el mezclador, B1 Exit vuelve. Arrange: **Song detenido → Shift+B1**. Fader: pista; DATA: tiempo; pad de secuencia: insertar. Play: inicio/borde izquierdo de Loop. Shift+Play: cursor, también dentro de Loop.

Imágenes de los dibujantes reales con datos de prueba y fuente sustituida, no fotografías. Mezclador/FX propios regenerados con código actual; Henry Skillz/Arrange conservados de versiones anteriores, sin el nuevo editor de tempo. [Procedencia](docs/media/r32e/provenance.json).

## Instalación y estado

Haz una copia de proyectos y tarjeta. Usa el ZIP r32e1 y el instalador, expulsa la tarjeta con seguridad y reinicia. No reemplaces el autorun raíz de un menú de arranque. [Instalación](docs/INSTALL.es.md).

Arrange y su grabación siguen en beta; no hay exportación con tempo variable. [Límites (EN)](docs/RELEASE_NOTES-r32e1.md#limits).

[CHANGELOG](CHANGELOG.md) · [LICENSE](LICENSE) · [NOTICE](NOTICE.md)

Proyecto no oficial, sin afiliación con Akai/inMusic. Gracias a Leusha, Henry Skillz, autores de los cargadores, Virtual MPC Sample y la comunidad.
