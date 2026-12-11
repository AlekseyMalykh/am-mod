> **r32e:** use the [current guide](USER_GUIDE-r32e.md). The older guide below is retained for reference; r32e instructions take precedence.

# Guía de usuario de Am MOD r31a

[README](../README.es.md) · [USB](USB_GUIDE.md) · [English](USER_GUIDE.md) · [Русский](USER_GUIDE.ru.md)

La guía completa y detallada está en [inglés](USER_GUIDE.md) y [ruso](USER_GUIDE.ru.md); este resumen cubre lo esencial.

## Mezclador

En Am MOD pulsa **Knob FX**. Desde Sample, **Shift+Knob FX** abre los FX de la pista del último pad tocado (o Master si es Direct). Los pads 1–8 eligen A–H, 16 Master, 15 Input, 13 Synth. Mantén un pad de pista y toca otros (o usa Shift) para agrupar. B1 vuelve a Sample.

El fader cambia el nivel; K1 es Pan, K2 Send (Shift: Send To), K3 Colour. DATA alterna Level / Pan / Send / Colour. Mute / Shift+Mute silencia / borra todos los mutes; B3 / Shift+B3 del resumen hace solo / lo borra. Pads 9–12: cuatro ranuras insert en serie. FX: Shift+Erase / Shift+B2 / Shift+B3 = Copy / Paste / Chain Bypass.

## Sintetizador, Input y Piano Roll (r30d)

Detalles: [guía del sintetizador](SYNTH_GUIDE.es.md). El pad 13 del mezclador abre el sintetizador; Loop + pad (13–16, 9) o + / − eligen el módulo, DATA pasa las páginas y Shift+K edita el parámetro oculto. K1 en Keys es Transpose16 y Shift+K1 es Layout. Shift+Sample abre Input ROUTE desde cualquier pantalla. En Piano Roll mantén DATA, gira el encoder y mueve el fader para seleccionar un área. **Mod Settings → About → Exit to bootloader** guarda una copia del proyecto y vuelve al menú de D.S.B (o al firmware original); véase [menús de arranque](BOOTLOADERS.es.md).

## Otras funciones

Mute+B3 / Mute+B2: modo mute de secuencias / borrar mutes locales. Mantén Stop y pulsa Chop: afinador. Step Edit → Events/Steps → Knob FX: Piano Roll (B1 vuelve). Shift+Pad8 → B2: Map / Log MIDI. Browser → Shift+B1 / Shift+B2: Sample Swap / importar programas. Shift+Pad16 → Mod Settings: modo, audio USB, paleta, pantalla.

## Arrange (r31a, beta)

**Song → Shift+B1** abre Arrange: pistas libres con bloques Seq en vivo y tus propios patrones. Toca un pad de secuencia para añadirla en el cursor, mantén Note Repeat + DATA / fader para mover bloques, Play / Shift+Play / Loop, Shift+B3 para Actions (incluido renombrar), Shift+B1 para exportar el arreglo. Abre un bloque (B3) para editarlo en el Piano Roll con el cursor de la canción, Follow (Shift+B2), selección de filas con Shift+pads y copiar / pegar con Shift+Erase. El mezclador no se abre mientras suena Song o Arrange. Instrucciones completas: [guía de Arrange](ARRANGE_GUIDE.es.md).
