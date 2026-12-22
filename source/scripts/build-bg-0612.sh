#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
: "${VITASDK:?Set VITASDK}"
export PATH="$VITASDK/bin:$PATH"
root="$PWD"
[[ -s "$root/third_party/minimp3/minimp3.h" && -s "$root/third_party/minimp3/LICENSE" ]] || {
    echo "Missing upstream minimp3.h and LICENSE in third_party/minimp3; do not build a release without them." >&2; exit 2;
}
ffsrc="$root/build-ffmpeg-src/ffmpeg-7.1.5"
ffbuild="$root/build-ffmpeg-vita-final"
[[ -f "$ffbuild/libavcodec/libavcodec.a" && -f "$ffbuild/libavutil/libavutil.a" ]] || {
    echo "Build pinned FFmpeg first with scripts/build-ffmpeg-aac.sh." >&2; exit 2;
}
tls="$root/build-tls-vita"
curlsrc="$root/build-tls-src/curl-8.24.0"
[[ -s "$tls/curl/lib/.libs/libcurl.a" && -s "$tls/install/lib/libmbedtls.a" && -s "$tls/ca-roots.bin" ]]
build="${1:-build-0.6.12-bg-probe}"
[[ ! -e "$build" ]] || { echo "Use fresh build directory"; exit 2; }
mkdir "$build"; cd "$build"
build_elf(){
  local name=$1 macro=$2 attr=$3 mem=$4; shift 4
  local objs=() extra=() libs=() ldextra=()
  if [[ "$macro" == VINET_BG_SERVICE ]]; then
    extra=(-DVINET_OWNER_EXIT_PROBE=1 -DVINET_RADIO_SERVICE=1 -DVINET_MODERN_TLS=1)
    # SDK armvita linker script reserves this headroom before aligning the
    # writable segment. The larger decoder put RX within 1068 bytes of RW
    # in the initial build, too little for vita-elf-create's SCE metadata.
    ldextra=(-Wl,--defsym=__sce_headroom=0x2000 -Wl,--no-enum-size-warning)
    libs=(-lSceNet_stub -lSceNetCtl_stub -lSceHttp_stub -lSceSsl_stub "$ffbuild/libavcodec/libavcodec.a" "$ffbuild/libavutil/libavutil.a" "$tls/curl/lib/.libs/libcurl.a" "$tls/install/lib/libmbedtls.a" "$tls/install/lib/libmbedx509.a" "$tls/install/lib/libmbedcrypto.a" "$tls/install/lib/vita_entropy.o" -lSceRtc_stub -lSceNet_stub -lSceNetCtl_stub -lSceSysmodule_stub -lSceLibKernel_stub -lSceProcessmgr_stub -lSceIofilemgr_stub -lSceSysmem_stub -lm)
  fi
  if [[ "$macro" == VINET_BG_CLIENT ]]; then extra=(-DVINET_MANAGER_UI=1); libs=(-lSceKernelDmacMgr_stub -lSceIme_stub -lSceAppUtil_stub -lSceNetCtl_stub -lSceNet_stub -lSceTouch_stub); ldextra=(-Wl,--defsym=__sce_headroom=0x2000); fi
  for src in "$@"; do
    local obj="$name.${src//\//_}.obj"
    local opt=-Os
    local ffextra=()
    if [[ "$src" == src/audio/aac_decoder.c ]]; then
      opt=-O2
      ffextra=(-fno-short-enums -I"$ffbuild" -I"$ffsrc")
    fi
    if [[ "$src" == src/net/https_* ]]; then
      ffextra=(-fno-short-enums -I"$tls/install/include" -I"$curlsrc/include" "-DMBEDTLS_USER_CONFIG_FILE=\"$root/third_party/tls/vita_config.h\"")
    fi
    [[ "$src" == src/audio/mp3_decoder.c || "$src" == src/ui/diagnostic.c ]] && opt=-O2
    arm-vita-eabi-gcc -DVINET_SYSTEM_TEST=1 -DVINET_GROUPS_RELEASE=1 -DVINET_IME_LIVE_RELEASE=1 -DVINET_TLS_RECOVERY_RELEASE=1 -DVINET_UI_060_RELEASE=1 -DVINET_UI_061_RELEASE=1 -DVINET_UI_062_RELEASE=1 -DVINET_UI_063_RELEASE=1 -DVINET_UI_064_RELEASE=1 -DVINET_UI_065_RELEASE=1 -DVINET_UI_066_RELEASE=1 -DVINET_UI_067_RELEASE=1 -DVINET_UI_068_RELEASE=1 -DVINET_UI_069_RELEASE=1 -DVINET_UI_0610_RELEASE=1 -DVINET_UI_0611_RELEASE=1 -DVINET_UI_0612_RELEASE=1 -DVINET_POWER_PROBE=1 -DVINET_BGM_RECOVERY_PROBE=1 -DVINET_LOCAL_ADOPT_PROBE=1 -DVINET_REPEAT_ADOPT_PROBE=1 -D"$macro" "${extra[@]}" -I"$root/include" -I"$root/third_party/minimp3" -std=gnu11 -Wall -Wextra -Wformat=2 "$opt" "${ffextra[@]}" -g -ffunction-sections -fdata-sections -c "$root/$src" -o "$obj"
    objs+=("$obj")
  done
  arm-vita-eabi-gcc "${ldextra[@]}" -Wl,-q -Wl,-z,nocopyreloc -Wl,--gc-sections -Wl,-Map="$name.map" \
    -Wl,--undefined=sceUserMainThreadCpuAffinityMask -Wl,--undefined=sceUserMainThreadPriority \
    -Wl,--undefined=sceUserMainThreadStackSize -Wl,--undefined=_newlib_heap_size_user \
    "${objs[@]}" -o "$name.elf" -lSceBgAppUtil_stub -lSceSysmodule_stub -lSceAppMgr_stub -lSceSysmem_stub -lSceAudio_stub -lSceProcessmgr_stub -lScePower_stub -lSceDisplay_stub -lSceCtrl_stub -lSceIofilemgr_stub -lSceLibKernel_stub "${libs[@]}"
  vita-elf-create "$name.elf" "$name.velf"
  vita-make-fself -c -at "$attr" -m "$mem" "$name.velf" "$name.bin"
  python3 "$root/scripts/check-imports.py" "$name.elf" "$VITASDK/share/vita-headers/db/360"
}
{
build_elf eboot VINET_BG_CLIENT 0x0E 0x2000 src/system_main.c src/sys/log.c src/sys/lifecycle.c src/ui/diagnostic.c src/ui/shared_guard.c src/bg/client.c src/bg/protocol.c src/data/playlist.c src/data/playlist_io.c src/data/groups.c src/data/settings.c src/data/store.c src/ui/manager.c src/ui/ime_input.c src/sys/ui_network.c
build_elf eboot2 VINET_BG_SERVICE 0x03 0x1000 src/bg/service.c src/bg/protocol.c src/sys/log.c src/audio/audio_probe.c src/audio/pcm_probe.c src/net/radio_mp3.c src/audio/mp3_stream.c src/audio/mp3_decoder.c src/audio/aac_stream.c src/audio/aac_decoder.c src/net/https_transport.c src/net/https_roots.c src/net/icy_metadata.c src/data/settings.c src/data/store.c
if [[ "${VINET_COMPILE_ONLY:-0}" == 1 ]]; then echo "PASS: ARM client and service compiled and linked; no VPK produced."; exit 0; fi
vita-mksfoex -s APP_VER=00.75 -s TITLE_ID=VINET0004 -s CATEGORY=gdc -d ATTRIBUTE=32768 -s PUBTOOLINFO=has_bg=1 "VI-NET RADIO" param.sfo
vita-mksfoex -s APP_VER=00.75 -s TITLE_ID=VINET0005 -s CATEGORY=gdd -d ATTRIBUTE=4096 -s INSTALL_DIR_ADDCONT=VINET0004 -s INSTALL_DIR_SAVEDATA=VINET0004 "VI-NET RADIO BG SERVICE" param2.sfo
live="$root/assets/system/sce_sys"
vita-pack-vpk -a "$live/icon0.png=sce_sys/icon0.png" -a "$live/livearea/contents/bg0.png=sce_sys/livearea/contents/bg0.png" \
  -a "$live/livearea/contents/startup.png=sce_sys/livearea/contents/startup.png" -a "$live/livearea/contents/template.xml=sce_sys/livearea/contents/template.xml" \
  -a "$root/assets/system/default_playlist.m3u=default_playlist.m3u" -a "$root/assets/system/record_radio.m3u=record_radio.m3u" -a "$root/assets/system/dfm_radio.m3u=dfm_radio.m3u" -a "$root/assets/system/custom_default.m3u=custom_default.m3u" -a "$root/docs/licenses/LIBERATION_FONT_OFL.txt=licenses/LIBERATION_FONT_OFL.txt" -a "$root/docs/licenses/CURL_COPYING=licenses/CURL_COPYING.txt" -a "$root/docs/licenses/MBEDTLS_LICENSE=licenses/MBEDTLS_LICENSE.txt" -a "$root/docs/licenses/CA_ROOTS_NOTICE.txt=licenses/CA_ROOTS_NOTICE.txt" -a "$tls/ca-roots.bin=ca-roots.bin" -a "eboot2.bin=eboot2.bin" -a "param2.sfo=sce_sys/param2.sfo" -s param.sfo -b eboot.bin VI-NET-RADIO-0.6.12-bg-probe.vpk
  python3 "$root/scripts/check-vpk.py" --bg-ui-0612-probe VI-NET-RADIO-0.6.12-bg-probe.vpk
} 2>&1 | tee build.log
