# Instalación de Am MOD r33a

[English](INSTALL.md) · [Español](INSTALL.es.md) · [Русский](INSTALL.ru.md)

Elige el paquete para el firmware que ya está instalado en tu MPC Sample. El mod no actualiza el firmware.

1. Guarda una copia de toda la tarjeta, proyectos y muestras. Se recomienda exFAT; FAT32 es experimental y limita los archivos a menos de 4 GiB. Usa una etiqueta ASCII sin espacios, por ejemplo `MPC`.
2. Descarga `am-mod-r33a_1.3.zip` para OS **1.3.0.12**, o `am-mod-r33a_1.4.zip` para OS **1.4.0.8**. Usa el **instalador 1.7.0** y un ZIP local; la descarga automática latest puede seleccionar la versión estable anterior mientras r33a sea preliminar.
3. Conecta el lector, o activa **Project → SD Card Access** y espera a que aparezca la unidad. Selecciona la tarjeta correcta, el ZIP e Install.
4. En OS 1.4, proporciona tu propio **`update.img` de 1.3.0.12, sistema ext4 extraído o aplicación `MPC Sample`**. Se puede leer un actualizador EXE de Windows con 7-Zip instalado; nunca se ejecuta. También puedes extraer primero `update.img` con 7-Zip. Debe coincidir la huella exacta de la aplicación. No se descarga ni flashea firmware. Los ZIP públicos no contienen la aplicación de Akai. En OS 1.3 se usa la aplicación verificada del MPC.
5. El instalador guarda una copia de autorun en el ordenador, conserva el gestor y otros mods, copia y verifica los archivos. Esa copia no sustituye la de los proyectos. No desconectes durante la escritura.
6. Expulsa la unidad en el sistema del ordenador. Con SD Card Access, después pulsa **B3 Disconnect → B3 Return**. Reinicia y selecciona **Am MOD r33a · FW 1.3 / FW 1.4**. Comprueba **Project → Mod Settings → About**.

| Card / Карта / Tarjeta | Destination |
|---|---|
| Direct autorun | `autorun/` |
| SampleBoot | `autorun/mods/AM-Mod-r33a_1.x/` |
| D.S.B Boot | `autorun/os/AM-Mod/` |
| mpc-boot-thingy | `autorun/apps/am-mod/autorun/` |

OS 1.4 utiliza la aplicación compatible 1.3 en un entorno Legacy. Un paquete para otro sistema/kernel rechaza el inicio. Conserva el mod anterior y copias independientes: el firmware original y mods antiguos pueden perder campos nuevos al guardar.

**Instalación manual:** `sampleboot-r33a_1.x.zip` requiere una tarjeta que ya tenga SampleBoot. Copia el módulo de `autorun/mods/` conservando el gestor. En OS 1.4 también necesitas la aplicación local verificada con el nombre `MPC-Sample-1.3.0.12` dentro del módulo. Se recomienda el instalador. No extraigas un ZIP normal encima del autorun raíz del gestor.

```sh
python mpc_mod_installer.py install am-mod-r33a_1.4.zip --card E: --legacy-app /path/to/update.img
```

Application 1.3.0.12 SHA-256: `b6584cba76e416e432ad202509099d34373dc2c3d6a8fb625f5678bf0193b508`.

[USB / MPC Mix](USB_GUIDE.es.md) · [Am MOD r33a](../README.es.md)
