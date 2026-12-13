# Am MOD r33a — notas

**Dos compilaciones: r33a_1.3 para OS 1.3.0.12 y r33a_1.4 para OS 1.4.0.8.** Se conservan el mezclador, los efectos propios y los 16 efectos de Henry Skillz.

- Inicio y USB en OS 1.4 mediante la aplicación compatible 1.3 Legacy; se mantiene OS 1.3 por separado.
- MPC Mix: configuración/recuperación IPv4 USB, datos de Sample y MAIN VOLUME, sandbox conservado y exclusión con USB18. ¡Muchísimas gracias a [orrpunk-art](https://github.com/orrpunk-art)! [Aplicación MPC Mix y guía](https://github.com/orrpunk-art/altstore).
- Arrange: vista previa de duración MIDI, unión de patrones adyacentes, extensión al pegar, trim/repeat/offset en Piano Roll; fuentes independientes y grabación compatible de Pads/audio.
- Export: Mixdown y Stems without/with FX primero. Sequence, MIDI song y MIDI sequence al final, desactivados, con **Available in future releases**.
- Nombres: Pads por defecto, etiqueta **Input (K1): Pads / DATA**, prioridad de DATA y redibujado completo para quitar restos del cursor original.
- Confirmación B3 en Step Edit, transferencia de inicio y pantalla inicial.
- ZIP públicos sin aplicación Akai; instalador **1.7.0** con extracción verificada del archivo local del propietario. Títulos **Am MOD r33a · FW 1.3 / FW 1.4**.

**Pruebas:** seis comprobaciones ARM naming/Song con UBSan, cuatro suites Arrange, preload completo con ambos rootfs, aceptación/rechazo de OS/kernel/perfiles USB, HTTP/WebSocket y systemd. La VM OS 1.3 ejecuta la aplicación MPC real; se comprobaron Pads por defecto, K1 DATA/Pads y estabilidad dry/wet con el diálogo de nombre visible. El usuario confirmó conexión, audio y control de FIX3 en OS 1.4 físico. Los últimos cambios de cursor r33a y la regresión física completa siguen pendientes; la prueba VM no incluyó guardar/cargar. Se adjunta verificación de paquetes públicos e instalador.

**Límites:** versión preliminar; Arrange/grabación beta. Sin exportación con tempo variable, reproducción continua de pases nuevos, port nativo de aplicación 1.4, 8789/project-store ni navegación remota Chop. Conserva la versión anterior y copias de proyectos.

[Instalación](INSTALL.es.md) · [USB / MPC Mix](USB_GUIDE.es.md) · [Descripción completa](../README.es.md) · [Henry Skillz](https://github.com/Holla-Back-Entertainment/hs-mpc-plugins) · [Vídeo](https://www.youtube.com/shorts/jNHb4EHNuc0)

[Detailed mixer, effects, Arrange and sampling reference](USER_GUIDE-r32e.md) — r33a changes above take precedence.
