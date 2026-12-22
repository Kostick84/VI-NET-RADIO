# VI-NET RADIO

**Internet radio for PlayStation Vita.** Listen to live radio while using other applications or playing compatible games, with a compact native interface and adjustable network buffering.

[Русская версия](README.ru.md) · [Installation](#installation) · [Building](BUILD.md) · [Latest release](../../releases/latest)

![VI-NET RADIO 1.0.0 — main screen](screenshots/main.png)

## Features

- MP3 and AAC internet streams, over HTTP and HTTPS.
- Background playback, including when the screen is locked; compatibility with other apps and games depends on available system resources.
- Built-in M3U station groups, import of additional playlists, station search, and add/edit/delete tools.
- Previous / next station controls; optional integrated system quick-menu player with station name and playback status.
- Compressed buffers of 128, 256, 512 KiB or 1 MiB, adjustable reconnection attempts and a 3/5/10-second retry interval.
- Touch and physical controls, Russian and English, dark/light themes, optional clock, playback statistics and diagnostic logging.

| Settings | Help |
| --- | --- |
| ![Settings](screenshots/settings.png) | ![Help](screenshots/help.png) |

*Images are 960 × 544 previews rendered by the actual application UI code with example data, not photographs or device screenshots.*

## Installation

You need a homebrew-enabled PS Vita and a VPK installer such as VitaShell. The final beta (0.6.23) was tested on a real Vita with firmware 3.65. Version 1.0.0 retains that playback engine and changes only the release identification and Back-button alignment in Statistics.

1. Download `VI-NET-RADIO-1.0.0.vpk` from the [release page](../../releases/latest).
2. Transfer the VPK to the Vita and install it using VitaShell.
3. Launch VI-NET RADIO from the home screen and select a radio station.
4. To update an earlier version, stop playback and close the app before installing over it. Back up the data folder first.

Your settings and playlists are stored in `ux0:/data/VINETRADIO/`. An update does not intentionally overwrite existing user playlists.

No separate Quick Control installer is necessary. The optional integrated module is **off by default**. Enable **Quick menu player** in Settings, restart the radio, then use the Music section of the system quick menu. The feature relies on the homebrew/taiHEN environment.

## Controls

| Button | Action |
| --- | --- |
| D-pad | Navigate stations and controls |
| X | Play / open / confirm |
| Square | Stop playback |
| Start | Play / stop |
| Circle | Back without stopping playback |
| Triangle | Statistics |
| Select | Settings |
| L / R | Change settings values or move the text caret in the keyboard |

Tap the previous/next controls to immediately switch the station. Touch can be disabled in Settings.

## Network and memory

Start with the default 256 KiB buffer. Select a larger buffer if reception is unstable. Changing to or from 1 MiB requires restarting the application; switching between smaller sizes applies on the next playback. Keep 1 MiB for when it is useful, especially when running other memory-intensive software. Stations and networks can become unavailable independently of the player.

## Project and licenses

VI-NET RADIO is an independent homebrew project by Konstantin Fyodorov. The original application code is [MIT licensed](LICENSE). Third-party components retain their individual licenses: FFmpeg AAC decoder (LGPL-2.1-or-later), minimp3 (CC0), curl, Mbed TLS, Liberation Sans, CA roots, VitaSDK runtime, and the separate Quick Control module (GPL-3.0; applicable client materials retain Apache-2.0).

The [third-party notices](source/THIRD_PARTY_NOTICES.md), [license texts](source/docs/licenses/), original FFmpeg source archive and patch, exact relink inputs, and [build instructions](BUILD.md) are supplied with the release. This application uses [FFmpeg](https://ffmpeg.org/) under LGPL-2.1-or-later; the corresponding source and relink files are included in the companion source ZIP on the same release page.

The application does not distribute radio recordings. Included playlist entries are stream references; content belongs to the broadcasters. No affiliation with or endorsement by Sony Interactive Entertainment or any broadcaster is implied.

[Changelog](source/CHANGELOG.md) · [Verification](source/docs/TEST-1.0.0.md)
