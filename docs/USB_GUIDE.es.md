# Audio USB y MPC Mix — r33a

**MPC Mix:** muchísimas gracias a [orrpunk-art](https://github.com/orrpunk-art). [Aplicación, descargas e instrucciones del autor](https://github.com/orrpunk-art/altstore).

1. Instala la aplicación iPhone/iPad siguiendo la guía del autor.
2. En Am MOD abre **Project → Mod Settings → Quick**. Selecciona **USB Stereo**, activa **MPC Mix** y reinicia el MPC.
3. Conecta un cable USB de datos y permite el acceso a la red local. Abre **Sample** y mueve **MAIN VOLUME** una vez para inicializar el nivel.
4. Si aparece «Waiting for MPC», comprueba el cable, el permiso de red local, Mix activado y el reinicio después de cambiar perfiles. Guarda el proyecto antes de reiniciar.

Hay tres perfiles: Stereo / Mix Off, Stereo / Mix On, USB18 / Mix Off. USB18 y MPC Mix no funcionan a la vez. El puente usa USB IPv4 192.168.155.1 y puerto 8787; no hay servicio 8789. OS 1.3 usa el módulo USB18 correspondiente; OS 1.4 usa su perfil UAC2 nativo. Quedan pendientes mejoras en los nombres de canales. No intercambies módulos del kernel entre firmwares.

**SD Card Access:** conecta el ordenador, guarda y abre **Project → SD Card Access → Connect**. Espera la unidad, copia, expulsa en el sistema del ordenador y pulsa **B3 Disconnect → B3 Return**. La pantalla de transferencia es normal mientras se comparte la tarjeta. Esto suspende temporalmente la aplicación y el puente de audio; detén la reproducción antes de transferir. Después vuelve a conectar/reinicia la aplicación si es necesario. Conserva copias de los proyectos.

[Instalación](INSTALL.es.md) · [Manual](USER_GUIDE-r33a.es.md) · [English](USB_GUIDE.md) · [Русский](USB_GUIDE.ru.md)
