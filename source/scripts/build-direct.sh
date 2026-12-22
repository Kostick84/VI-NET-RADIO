#!/usr/bin/env bash
# Alternative build path using the same commands as the recorded CMake/Ninja
# 0.2.2 release. Requires full modern VitaSDK and Python3, not CMake/Ninja.
set -euo pipefail
cd "$(dirname "$0")/.."
: "${VITASDK:?Set VITASDK to the modern VitaSDK root}"
export PATH="$VITASDK/bin:$PATH"
root="$PWD"
build="${1:-build-0.2.8-direct}"
if [[ -e "$build" ]]; then echo "Use a fresh build directory" >&2; exit 2; fi
mkdir -p "$build"
cd "$build"
{
  arm-vita-eabi-gcc --version
  sources=(src/system_main.c src/sys/log.c src/sys/lifecycle.c src/ui/diagnostic.c src/ui/shared_guard.c src/audio/audio_probe.c src/audio/pcm_probe.c)
  objs=()
  for src in "${sources[@]}"; do
    obj="${src//\//_}.obj"
    arm-vita-eabi-gcc -DVINET_SYSTEM_TEST=1 -I"$root/include" -std=gnu11 -DNDEBUG -Wall -Wextra -Wformat=2 -Os -g -ffunction-sections -fdata-sections -c "$root/$src" -o "$obj"
    objs+=("$obj")
  done
  arm-vita-eabi-gcc -Wl,-q -O3 -DNDEBUG -Wl,-z,nocopyreloc \
    -Wl,--undefined=sceUserMainThreadCpuAffinityMask -Wl,--undefined=sceUserMainThreadPriority \
    -Wl,--undefined=sceUserMainThreadStackSize -Wl,--undefined=_newlib_heap_size_user \
    -Wl,--gc-sections -Wl,-Map=vi-net-radio.map "${objs[@]}" -o vi-net-radio \
    -lSceAppMgr_stub -lSceSysmem_stub -lSceAudio_stub -lSceProcessmgr_stub \
    -lSceDisplay_stub -lSceCtrl_stub -lSceIofilemgr_stub -lSceLibKernel_stub
  vita-elf-create vi-net-radio vi-net-radio.velf
  vita-make-fself -c -at 0x0E -m 0x2000 vi-net-radio.velf eboot.bin
  vita-mksfoex -s APP_VER=00.28 -s TITLE_ID=VINET0003 "VI-NET RADIO BGM" param.sfo
  live="$root/assets/system/sce_sys"
  vita-pack-vpk -a "$live/icon0.png=sce_sys/icon0.png" \
    -a "$live/livearea/contents/bg0.png=sce_sys/livearea/contents/bg0.png" \
    -a "$live/livearea/contents/startup.png=sce_sys/livearea/contents/startup.png" \
    -a "$live/livearea/contents/template.xml=sce_sys/livearea/contents/template.xml" \
    -s param.sfo -b eboot.bin VI-NET-RADIO-0.2.8-bgm.vpk
  python3 "$root/scripts/check-vpk.py" --system VI-NET-RADIO-0.2.8-bgm.vpk
  if [[ -d "$VITASDK/share/vita-headers/db/360" ]]; then
    python3 "$root/scripts/check-imports.py" vi-net-radio "$VITASDK/share/vita-headers/db/360"
  fi
} 2>&1 | tee build.log
