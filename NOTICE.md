# Notice / Правовая информация

**English.** Am MOD is an unofficial community project. It is not affiliated
with, endorsed by or supported by inMusic Brands, Inc. or Akai Professional. Akai
Professional and MPC are trademarks of inMusic Brands, Inc.; they are used here only to
name the device the mod runs on.

- This repository and the release packages contain **no firmware, no proprietary Akai application code, no
  factory content and no Akai artwork**. The mod copies the stock app that is already on
  your MPC Sample (OS 1.3), or the owner’s locally supplied verified 1.3 application (OS 1.4 Legacy), into RAM and applies its own small patches to that copy each time it
  starts. The installed firmware and boot loader are never written.
- Addresses, structure layouts and protocol notes in the documents were found by
  examining a lawfully obtained copy of firmware 1.3.0.12, for interoperability of the
  mod with that firmware.
- The release packages include `xdg-dbus-proxy` (LGPL-2.1-or-later), unmodified Debian
  binaries, together with their copyright file and full source under `licenses/`.
- r30b also includes a RAM-only named USB audio function derived from the official
  inMusic GPL Linux kernel source. Its corresponding source, kernel config, build
  transformation and licence are included in `SOURCE/usb-audio-names/` in the ZIP.
  The complete matching upstream kernel source is published at
  https://github.com/inmusic-software/az0x-open-source/tree/mpc-sample/1.3.0; see
  [build inputs and exact hashes](docs/BUILD.md). This GPL component is separate
  from the MIT-licensed mod code and does not contain the proprietary MPC app.
- Screenshots and GIFs show the stock app with the mod running, for documentation.
- Use at your own risk; see the warranty disclaimer in [LICENSE](LICENSE).

**Русский.** Am MOD — неофициальный проект сообщества. Он не связан с
inMusic Brands, Inc. и Akai Professional, не одобрен и не поддерживается ими. Akai
Professional и MPC — товарные знаки inMusic Brands, Inc.; здесь они используются только
для указания устройства, на котором работает мод.

- В репозитории и пакетах релизов **нет прошивки, проприетарного кода приложения Akai, заводского контента и
  графики Akai**. Мод при каждом запуске копирует в RAM штатное приложение, уже
  установленное на MPC с ОС 1.3, либо проверенное приложение 1.3 из локального файла владельца для ОС 1.4 Legacy, и вносит в эту копию собственные небольшие патчи.
  Установленная прошивка и загрузчик не перезаписываются.
- Адреса, структуры и описания протоколов в документах получены изучением законно
  полученной копии прошивки 1.3.0.12 для совместимости мода с этой прошивкой.
- Пакеты релизов содержат `xdg-dbus-proxy` (LGPL-2.1-or-later) — неизменённые бинарные
  файлы Debian, вместе с файлом авторских прав и полными исходниками в `licenses/`.
- В r30b также включена RAM-функция имён USB-аудио на основе официального
  GPL-ядра inMusic. Соответствующие исходники, конфигурация, преобразование
  сборки и лицензия находятся в `SOURCE/usb-audio-names/` ZIP. Полное исходное
  дерево ядра публикуется inMusic; [точные входы и хэши](docs/BUILD.md). Этот
  GPL-компонент отделён от MIT-кода мода и не содержит проприетарного приложения MPC.
- Снимки экрана и GIF показывают штатное приложение с работающим модом и служат
  документацией.
- Используйте на свой риск; см. отказ от гарантий в [LICENSE](LICENSE).

## Henry Skillz effects / Эффекты Henry Skillz

- **EN:** The published r32/r32a/r32b packages kept Henry Skillz effects separate. On 1 December 2026 the project owner confirmed the author's permission and requested their inclusion in the candidate and the next release. The candidate bundles all sixteen Henry Skillz effects, built from the author source snapshot with an Am MOD LADSPA adapter. These third-party binaries remain separate from Am MOD's MIT source. Author: [Henry Skillz / hs-mpc-plugins](https://github.com/Holla-Back-Entertainment/hs-mpc-plugins). See the bundle notice and hashes in the package.
- **RU:** В опубликованных r32/r32a/r32b эффекты Henry Skillz поставлялись отдельно. 1 декабря 2026 владелец проекта подтвердил разрешение автора и поручил включить их в тестовую сборку и следующий релиз. В пакет включены все шестнадцать эффектов Henry Skillz, собранные по авторским исходникам с LADSPA-адаптером Am MOD. Эти сторонние бинарные файлы отделены от MIT-исходников Am MOD. Автор: [Henry Skillz / hs-mpc-plugins](https://github.com/Holla-Back-Entertainment/hs-mpc-plugins). Уведомление и хеши приложены к пакету.
- **ES:** Los paquetes publicados r32/r32a/r32b mantenían los efectos HS separados. El 1 de diciembre de 2026 el responsable del proyecto confirmó el permiso del autor para incluir la biblioteca LADSPA de Henry Skillz y su adaptador en la versión de prueba y la próxima publicación. Los binarios de terceros se identifican por separado y conservan sus propios créditos.

## r32c — Henry Skillz acknowledgement

Thank you Henry Skillz for permission to include your 16 effects in Am MOD. Спасибо Henry Skillz за разрешение использовать его эффекты в Am MOD. ¡Gracias a Henry Skillz por permitir el uso de sus efectos!

[Henry Skillz / hs-mpc-plugins](https://github.com/Holla-Back-Entertainment/hs-mpc-plugins). r32c includes the permitted binary components and Am MOD integration; author DSP is unchanged. The Am MOD MIT licence does not relicense third-party binaries. Private author source snapshots and reference artwork are excluded from the public source repository.

## MPC Mix / orrpunk-art

# MPC Mix — attribution and distribution permission

A huge thank-you to [orrpunk-art](https://github.com/orrpunk-art) for MPC Mix and its bridge.
[Original app, AltStore downloads and instructions](https://github.com/orrpunk-art/altstore).

On 13 December 2026 the Am MOD project owner explicitly confirmed that the author permits public distribution of the modified bridge binaries and sources with Am MOD. This records permission for this integration; it does not place the upstream bridge under Am MOD's MIT licence or grant a general third-party sublicence. The iPhone/iPad app is not included.

The vendored mpc-sample-sdk by Jakub Kolcar retains its own MIT licence in vendor/mpc-sample-sdk/LICENSE. Its licence applies to the SDK dependency.

Огромное спасибо orrpunk-art за MPC Mix и разрешение публиковать изменённые бинарники и исходники моста в составе Am MOD. Подтверждение владельца проекта получено 13 декабря 2026. Лицензия MIT проекта Am MOD не распространяется автоматически на сторонний мост.

Muchísimas gracias a orrpunk-art por MPC Mix y por permitir distribuir los binarios y las fuentes del puente modificado con Am MOD. Permiso confirmado por el responsable del proyecto el 13 de diciembre de 2026. La licencia MIT de Am MOD no cambia la licencia del puente.
