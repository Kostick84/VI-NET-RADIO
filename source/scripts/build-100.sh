#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
: "${VITASDK:?}"
export PATH="$VITASDK/bin:$PATH"
root=$PWD
# Reuse the pinned, previously tested static dependencies and unchanged
# decoder/service objects in the release archive. Recompile all changed code.
relink="$root/../relink"
mkdir -p build-tls-src build-100
[[ -d build-tls-src/curl-8.24.0 ]] || tar -xf third_party/tls/upstream/curl-8.24.0.tar.xz -C build-tls-src
[[ -d build-tls-src/mbedtls-3.6.8 ]] || tar -xf third_party/tls/upstream/mbedtls-3.6.8.tar.bz2 -C build-tls-src
cd build-100
flags=(-DVINET_RELEASE_100=1 -DVINET_MEM5_EXPERIMENT=1 -DVINET_SYSTEM_TEST=1 -DVINET_GROUPS_RELEASE=1 -DVINET_IME_LIVE_RELEASE=1 -DVINET_TLS_RECOVERY_RELEASE=1 -DVINET_POWER_PROBE=1 -DVINET_BGM_RECOVERY_PROBE=1 -DVINET_LOCAL_ADOPT_PROBE=1 -DVINET_REPEAT_ADOPT_PROBE=1)
for v in 060 061 062 063 064 065 066 067 068 069 0610 0611 0612 0615 0617 0618 0619 0620 0621 0622 0623; do flags+=(-DVINET_UI_${v}_RELEASE=1); done
common=(-I"$root/include" -std=gnu11 -Wall -Wextra -Wformat=2 -g -ffunction-sections -fdata-sections)
base=(-lSceBgAppUtil_stub -lSceSysmodule_stub -lSceAppMgr_stub -lSceSysmem_stub -lSceAudio_stub -lSceProcessmgr_stub -lScePower_stub -lSceDisplay_stub -lSceCtrl_stub -lSceIofilemgr_stub -lSceLibKernel_stub)
ld=(-Wl,--defsym=__sce_headroom=0x2000 -Wl,-q -Wl,-z,nocopyreloc -Wl,--gc-sections -Wl,--undefined=sceUserMainThreadCpuAffinityMask -Wl,--undefined=sceUserMainThreadPriority -Wl,--undefined=sceUserMainThreadStackSize -Wl,--undefined=_newlib_heap_size_user)
for src in src/system_main.c src/sys/log.c src/sys/lifecycle.c src/ui/diagnostic.c src/ui/shared_guard.c src/bg/client.c src/bg/quick_loader.c src/bg/protocol.c src/bg/quick_queue.c src/data/playlist.c src/data/playlist_io.c src/data/groups.c src/data/settings.c src/data/store.c src/ui/manager.c src/ui/ime_input.c src/sys/ui_network.c; do
  opt=-Os; [[ $src != src/ui/diagnostic.c ]] || opt=-O2
  arm-vita-eabi-gcc "${flags[@]}" -DVINET_BG_CLIENT=1 -DVINET_MANAGER_UI=1 "${common[@]}" "$opt" -c "$root/$src" -o "eboot.${src//\//_}.obj"
done
arm-vita-eabi-gcc -c "$root/src/bg/quick_pipe.S" -o eboot.quick_pipe.obj
arm-vita-eabi-gcc -c "$root/src/bg/quick_load_stub.S" -o eboot.quick_load_stub.obj
arm-vita-eabi-gcc "${ld[@]}" -Wl,-Map=eboot.map eboot.*.obj -o eboot.elf "${base[@]}" -lSceKernelDmacMgr_stub -lSceIme_stub -lSceAppUtil_stub -lSceNetCtl_stub -lSceNet_stub -lSceTouch_stub -lSceRtc_stub
cp "$relink"/eboot2.*.obj .
for src in src/bg/service.c src/bg/quick_queue.c src/bg/memory_probe.c src/bg/protocol.c src/sys/log.c src/audio/audio_probe.c src/audio/pcm_probe.c src/net/radio_mp3.c src/audio/mp3_stream.c src/audio/mp3_decoder.c src/audio/aac_stream.c src/net/https_transport.c src/net/icy_metadata.c src/data/settings.c src/data/store.c; do
  opt=-Os; [[ $src != src/audio/mp3_decoder.c ]] || opt=-O2
  extra=()
  if [[ $src == src/net/https_transport.c ]]; then
    extra=(-fno-short-enums -I"$root/build-tls-src/mbedtls-3.6.8/include" -I"$root/build-tls-src/curl-8.24.0/include" "-DMBEDTLS_USER_CONFIG_FILE=\"$root/third_party/tls/vita_config.h\"")
  fi
  arm-vita-eabi-gcc "${flags[@]}" -DVINET_BG_SERVICE=1 -DVINET_OWNER_EXIT_PROBE=1 -DVINET_RADIO_SERVICE=1 -DVINET_MODERN_TLS=1 "${common[@]}" -I"$root/third_party/minimp3" "${extra[@]}" "$opt" -c "$root/$src" -o "eboot2.${src//\//_}.obj"
done
arm-vita-eabi-gcc -c "$root/src/bg/quick_pipe.S" -o eboot2.quick_pipe.obj
arm-vita-eabi-gcc "${ld[@]}" -Wl,--no-enum-size-warning -Wl,-Map=eboot2.map eboot2.*.obj -o eboot2.elf "${base[@]}" -lSceNet_stub -lSceNetCtl_stub -lSceHttp_stub -lSceSsl_stub "$relink/libavcodec.a" "$relink/libavutil.a" "$relink/libcurl.a" "$relink/libmbedtls.a" "$relink/libmbedx509.a" "$relink/libmbedcrypto.a" "$relink/vita_entropy.o" -lSceRtc_stub -lSceNet_stub -lSceNetCtl_stub -lSceSysmodule_stub -lSceLibKernel_stub -lSceProcessmgr_stub -lSceIofilemgr_stub -lSceSysmem_stub -lm
vita-elf-create eboot.elf eboot.velf
vita-make-fself -c -at 0x0E -m 0x2000 eboot.velf eboot.bin
vita-elf-create eboot2.elf eboot2.velf
vita-make-fself -c -at 0x03 -m 0x1000 eboot2.velf eboot2.bin
python3 "$root/scripts/check-imports.py" eboot.elf "$VITASDK/share/vita-headers/db/360"
python3 "$root/scripts/check-imports.py" eboot2.elf "$VITASDK/share/vita-headers/db/360"
vita-mksfoex -s APP_VER=01.00 -s TITLE_ID=VINET0004 -s CATEGORY=gdc -d ATTRIBUTE=32768 -s PUBTOOLINFO=has_bg=1 "VI-NET RADIO" param.sfo
vita-mksfoex -s APP_VER=01.00 -s TITLE_ID=VINET0005 -s CATEGORY=gdd -d ATTRIBUTE=4096 -s INSTALL_DIR_ADDCONT=VINET0004 -s INSTALL_DIR_SAVEDATA=VINET0004 "VI-NET RADIO BG SERVICE" param2.sfo
python3 "$root/scripts/make-ca-roots.py" "$root/third_party/tls/upstream/cacert.pem" ca-roots.bin
live="$root/assets/system/sce_sys"
vita-pack-vpk -a "$live/icon0.png=sce_sys/icon0.png" -a "$live/livearea/contents/bg0.png=sce_sys/livearea/contents/bg0.png" \
  -a "$live/livearea/contents/startup.png=sce_sys/livearea/contents/startup.png" -a "$live/livearea/contents/template.xml=sce_sys/livearea/contents/template.xml" \
  -a "$root/assets/system/default_playlist.m3u=default_playlist.m3u" -a "$root/assets/system/record_radio.m3u=record_radio.m3u" -a "$root/assets/system/dfm_radio.m3u=dfm_radio.m3u" -a "$root/assets/system/custom_default.m3u=custom_default.m3u" \
  -a "$root/docs/licenses/LIBERATION_FONT_OFL.txt=licenses/LIBERATION_FONT_OFL.txt" -a "$root/docs/licenses/CURL_COPYING=licenses/CURL_COPYING.txt" -a "$root/docs/licenses/MBEDTLS_LICENSE=licenses/MBEDTLS_LICENSE.txt" -a "$root/docs/licenses/CA_ROOTS_NOTICE.txt=licenses/CA_ROOTS_NOTICE.txt" \
  -a "$root/../quickcontrol/prebuilt/vinet_quickcontrol.suprx=vinet_quickcontrol.suprx" -a "$root/../quickcontrol/assets/stop.png=stop.png" \
  -a "$root/../quickcontrol/LICENSE=licenses/QUICK_CONTROL_GPL-3.0.txt" -a "$root/../quickcontrol/UPSTREAM-NOTICE.txt=licenses/QUICK_CONTROL_NOTICE.txt" -a "$root/../quickcontrol/CLIENT-LICENSE.txt=licenses/QUICK_CONTROL_APACHE-2.0.txt" \
  -a "$root/docs/licenses/FFMPEG_COPYING.LGPLv2.1=licenses/FFMPEG_COPYING.LGPLv2.1.txt" \
  -a "$root/docs/licenses/FFMPEG_LICENSE.md=licenses/FFMPEG_LICENSE.md" \
  -a "$root/docs/licenses/COPYING.NEWLIB=licenses/COPYING.NEWLIB.txt" \
  -a "$root/docs/licenses/COPYING3=licenses/GCC_COPYING3.txt" \
  -a "$root/docs/licenses/COPYING.RUNTIME=licenses/GCC_COPYING.RUNTIME.txt" \
  -a "$root/docs/licenses/VITA_HEADERS_LICENSE=licenses/VITA_HEADERS_LICENSE.txt" \
  -a "$root/third_party/minimp3/LICENSE=licenses/MINIMP3_CC0.txt" \
  -a "$root/LICENSE=licenses/VI_NET_RADIO_MIT.txt" \
  -a "$root/THIRD_PARTY_NOTICES.md=licenses/THIRD_PARTY_NOTICES.md" \
  -a "ca-roots.bin=ca-roots.bin" -a "eboot2.bin=eboot2.bin" -a "param2.sfo=sce_sys/param2.sfo" -s param.sfo -b eboot.bin VI-NET-RADIO-1.0.0.vpk
python3 "$root/scripts/check-vpk.py" --bg-ui-0612-probe --version-100 VI-NET-RADIO-1.0.0.vpk
