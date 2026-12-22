# VI-NET RADIO 1.0.0

First stable public release of VI-NET RADIO, an internet radio player for PS Vita.

- MP3/AAC streaming via HTTP and HTTPS, including background playback.
- Built-in M3U playlists, station search and management, and custom playlists.
- Optional system quick-menu player, included in the main VPK.
- Adjustable buffer (128 KiB to 1 MiB) and reconnection settings.
- Dark/light themes, Russian/English interface, optional touch controls and clock.
- Statistics, help and diagnostic logging.

The final beta 0.6.23 was verified on a physical PS Vita. The 1.0.0 changes are limited to release identification, centered Statistics Back button, versioned diagnostic log filenames and bundled license notices. The host tests and packaging checks passed. Compatibility with games and apps depends on available memory.

**Installation:** Download and install `VI-NET-RADIO-1.0.0.vpk` using VitaShell on a homebrew-enabled PS Vita. Updating over the previous version is supported; back up data beforehand. Enable Quick menu player in Settings and restart the radio if desired. No separate plugin installer is needed.

**Source:** Download `VI-NET-RADIO-1.0.0-source.zip` for the complete source, licenses, build recipes and exact relink inputs. This software uses [FFmpeg](https://ffmpeg.org/) under LGPL-2.1-or-later; corresponding source and patch are included in this ZIP. The separate Quick Control module remains GPL-3.0.

---

Первый стабильный релиз VI-NET RADIO — карманного интернет-радиоплеера для PS Vita. Поддержка MP3 и AAC, фонового воспроизведения, быстрого меню, групп M3U, гибких настроек буфера и переподключений, управления станциями, двух языков и двух тем оформления.

Установите VPK через VitaShell. Отдельный плагин устанавливать не требуется. Исходники, лицензии и инструкции по сборке находятся в архиве source.zip.
