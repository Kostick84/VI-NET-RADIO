# 1.0.0 verification — 22 December 2026

The owner tested 0.6.23 beta on physical PS Vita firmware 3.65 and reported
that everything worked. For 1.0.0, the only displayed change beyond the new
version is horizontal and vertical text centering on the Statistics Back
button in both languages. The UI, service, network and playback policies
are unchanged; log filenames identify the new version.

The host test suite passed (ASan/UBSan), including the new pixel-centering
regression check. The VitaSDK compiler and linker produced both executables.
The static package and import checks passed. The SDK's `crtn.o` generated a
nonfatal missing `.note.GNU-stack` warning, as in the previous build.

Both SFO files specify APP_VER 01.00; IDs VINET0004 and VINET0005 remain.
Byte comparison against the verified 0.6.23 VPK confirmed that all existing
non-executable assets, including playlists, LiveArea images and the Quick
Control module, are identical. Extra entries contain license notices only.
Foreground and background BSS sizes are unchanged. No physical-device run
of the 1.0.0 VPK was performed by the builder; the owner confirmed the base
beta and did not request another beta test cycle.

Diagnostic logs when enabled:
`ux0:/data/VINETRADIO/log-bg-client-100.txt`,
`log-bg-service-100.txt`, `log-network-buffer.txt`;
optional helper: `ux0:/data/VINETQUICK/quickcontrol.log`.

See the matching host and build report files.
