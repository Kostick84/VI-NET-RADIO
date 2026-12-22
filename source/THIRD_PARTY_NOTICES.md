# Сторонние компоненты и происхождение

Исходники собственного приложения и временные пиктограммы написаны заново. Код, музыка и ресурсы Vita-Webradios / ElevenMPV и других плееров не переносились. В 0.1.0 не используются FFmpeg, curl, mpg123, FAAD2, vita2d, vitaGL и сторонние плагины.

Использован официальный VitaSDK core `0.20261213.332-1` (x86_64-linux-gnu), release tag `sdk-snapshot-20261213.1005.1`:
https://github.com/vitasdk/autobuilds/releases/tag/sdk-snapshot-20261213.1005.1
Historical SDK package SHA-256: b5cd322636f9f362f5dbee38bd17ef71a3e3c3b39819b9908de83ec07f0b3826. The supplied Linux tarball used for 1.0.0 is vitasdk-x86_64-linux-gnu-2026-12-13_17-09-39.tar.bz2, SHA-256 2b4140236ee5376986a9a76c929906216ff877d7905316e665a9c34a68ae3f06; version_info.txt reports the same pinned source revisions.
Полный upstream lock: docs/sdk-lock.json.

- VitaSDK headers/stubs, commit c00157c2abd6dfa05c126e7f2f4efb29e8431ba6: https://github.com/vitasdk/vita-headers/tree/c00157c2abd6dfa05c126e7f2f4efb29e8431ba6 ; см. docs/licenses/VITA_HEADERS_LICENSE.
- VitaSDK newlib (действительно статически линкуется как часть C runtime): https://github.com/vitasdk/newlib/tree/2e428297c0b6aefd830c5a75a7daa7e774562a42 ; полный сводный текст COPYING.NEWLIB в docs/licenses. Отдельные файлы могут содержать дополнительные условия.
- GCC 15.2.0 / libgcc: https://gcc.gnu.org/releases.html ; GPLv3 с GCC Runtime Library Exception для применимых runtime-файлов, см. COPYING3 и COPYING.RUNTIME. Сборочные инструменты/SDK не входят в архив проекта.
- Python Pillow использован только для генерации PNG LiveArea; библиотека не включена в VPK.

The release includes the original VI-NET RADIO code under MIT, with separate licenses for dependencies and the optional Quick Control module. The matching source archive, dependency sources, patches, build scripts, relinkable objects and license notices accompany the VPK. The MIT license does not replace any third-party license.

## Добавлено в 0.3.2
- minimp3, lieff, upstream https://github.com/lieff/minimp3,
  commit eeac2cfdd459f29581132419f870c55cb76c1ddc (из комментария
  оригинального ZIP пользователя). CC0 1.0; исходный minimp3.h не изменён,
  LICENSE и хеши зафиксированы в third_party/minimp3/.
  В VPK включена scalar MP3-only реализация; original archive's music,
  fixtures and other files are not included. FFmpeg использован только
  на host для генерации собственных тестовых сигналов.

## 0.4.1: FFmpeg AAC software decoder
- FFmpeg 7.1.5, from the user's original upstream source archive:
  https://ffmpeg.org/releases/ffmpeg-7.1.5.tar.xz
  SHA-256 de668509caf9e35e3cd162473441fdb29538c6d96ed080292b3cf9e6fc5d558f.
- Statically linked libavcodec/libavutil with only the native software AAC
  decoder enabled; LGPL-2.1-or-later (GPL, nonfree, version3 disabled).
  Upstream copyrights, COPYING and LICENSE.md preserved. No patent grant
  is asserted. Terms are in docs/licenses/FFMPEG_COPYING.LGPLv2.1 and
  docs/licenses/FFMPEG_LICENSE.md.
- Local modification: third_party/ffmpeg/0001-aac-only-transform-limit.patch
  bounds transform size to 4096 and removes unused larger static FFT tables
  to meet Vita BG memory constraints. No AAC coding algorithm changed.
  Build configuration is scripts/build-ffmpeg-aac.sh. The original archive,
  patch, corresponding app source and relinkable application object files
  are supplied alongside the VPK; rebuild using the locked VitaSDK.

## 0.4.4: HTTPS trial
- curl 8.24.0, https://curl.se/download/curl-8.24.0.tar.xz,
  supplied archive SHA-256 fc2186817a3966cc99567da5d7284bcd5ed0538d654a634f666ebeeeebe4b174;
  curl license see docs/licenses/CURL_COPYING.
- Mbed TLS 3.6.8 (Apache-2.0 option of dual license), official release
  https://github.com/Mbed-TLS/mbedtls/releases/tag/mbedtls-3.6.8,
  supplied archive hash bc54b818e87f49c0b3281dd85d24adaede0e63b4e822e3fbd49c005a38b9595b;
  docs/licenses/MBEDTLS_LICENSE plus original archive notices.
  Vita config and entropy/time hooks in third_party/tls; libraries statically linked.
- Mozilla CA root bundle (2026-12-03), source and conversion notices in
  docs/licenses/CA_ROOTS_NOTICE.txt; original PEM included in companion source archive.

## 0.6.0: raster UI font
- Liberation Sans Regular, Liberation Fonts, Red Hat / Google, SIL Open Font License 1.1.
  Original unmodified TTF: assets/fonts/LiberationSans-Regular.ttf.
  Original copyright and OFL text: docs/licenses/LIBERATION_FONT_OFL.txt.
  The application embeds only a generated antialiased glyph raster, not a font engine
  or the TTF. The generator is scripts/generate-ui-font.py.
- Network device numeric mapping independently implemented using the SDL_net
  Vita interface example (0 wlan0, 1 eth0, 2 phone0):
  https://discourse.libsdl.org/t/sdl-net-ps-vita-support/68551
  The numeric IDs are not documented in the pinned VitaSDK header; verify on hardware.

## 0.6.1: bold raster UI font
- Liberation Sans Bold, same source and OFL license as Regular; original
  unmodified TTF included as assets/fonts/LiberationSans-Bold.ttf.
- The generator produces static 2-bit glyph coverage; no dynamic font engine.

## 0.6.2: group text raster font
- The 20px bold glyph raster uses the same unmodified Liberation Sans Bold font under the existing OFL notice.
- Original gear and Wi-Fi outline rasters are generated by scripts/generate-status-icons.py.


## 1.0.0 — optional Quick Control
- Bundled VI-NET Quick Control 0.3 is a separate system-shell module
  (`vinet_quickcontrol.suprx`), derived from VitaPlex's GPL-3.0 quick-menu plugin
  (upstream commit e2b56a35bbba8140eb959260e97a10e4a9074528) and ultimately
  ElevenMPV-A by GrapheneCt. It communicates with the radio using bounded IPC;
  it is not statically linked into the main app. The module and modifications
  remain GPL-3.0. See `../quickcontrol/LICENSE`,
  `../quickcontrol/UPSTREAM-NOTICE.txt`, pinned source and build scripts.
  Any Apache-2.0 client-side upstream material retains that license; see
  `../quickcontrol/CLIENT-LICENSE.txt`. Build-only PAF headers are fetched by
  the pinned script; they are not redistributed in the archive.
- FFmpeg source and modified AAC patch are provided in `third_party/ffmpeg/`,
  together with its license and configure/build recipe. The exact link inputs
  are in `../relink/`. Users may modify and relink the LGPL libraries; nothing
  in the project license restricts reverse engineering for debugging such
  modifications.
- The VPK includes MIT and third-party license texts under `licenses/`.
- PlayStation and PS Vita are trademarks of their respective owners. VI-NET
  RADIO is an unofficial homebrew application; no affiliation or endorsement
  is claimed. Stream contents belong to their respective broadcasters.
