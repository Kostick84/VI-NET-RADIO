#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
: "${VITASDK:?}"
export PATH="$VITASDK/bin:$PATH"
root=$PWD
mkdir -p build-0613; cd build-0613
flags=(-DVINET_SYSTEM_TEST=1 -DVINET_GROUPS_RELEASE=1 -DVINET_IME_LIVE_RELEASE=1 -DVINET_TLS_RECOVERY_RELEASE=1 -DVINET_POWER_PROBE=1 -DVINET_BGM_RECOVERY_PROBE=1 -DVINET_LOCAL_ADOPT_PROBE=1 -DVINET_REPEAT_ADOPT_PROBE=1 -DVINET_BG_CLIENT=1 -DVINET_MANAGER_UI=1)
for v in 060 061 062 063 064 065 066 067 068 069 0610 0611 0612; do flags+=(-DVINET_UI_${v}_RELEASE=1); done
for src in src/system_main.c src/sys/log.c src/sys/lifecycle.c src/ui/diagnostic.c src/ui/shared_guard.c src/bg/client.c src/bg/protocol.c src/data/playlist.c src/data/playlist_io.c src/data/groups.c src/data/settings.c src/data/store.c src/ui/manager.c src/ui/ime_input.c src/sys/ui_network.c; do
 opt=-Os; [[ $src != src/ui/diagnostic.c ]] || opt=-O2
 arm-vita-eabi-gcc "${flags[@]}" -I"$root/include" -std=gnu11 -Wall -Wextra -Wformat=2 "$opt" -g -ffunction-sections -fdata-sections -c "$root/$src" -o "eboot.${src//\//_}.obj"
done
arm-vita-eabi-gcc -Wl,--defsym=__sce_headroom=0x2000 -Wl,-q -Wl,-z,nocopyreloc -Wl,--gc-sections -Wl,-Map=eboot.map -Wl,--undefined=sceUserMainThreadCpuAffinityMask -Wl,--undefined=sceUserMainThreadPriority -Wl,--undefined=sceUserMainThreadStackSize -Wl,--undefined=_newlib_heap_size_user eboot.*.obj -o eboot.elf -lSceBgAppUtil_stub -lSceSysmodule_stub -lSceAppMgr_stub -lSceSysmem_stub -lSceAudio_stub -lSceProcessmgr_stub -lScePower_stub -lSceDisplay_stub -lSceCtrl_stub -lSceIofilemgr_stub -lSceLibKernel_stub -lSceKernelDmacMgr_stub -lSceIme_stub -lSceAppUtil_stub -lSceNetCtl_stub -lSceNet_stub -lSceTouch_stub
vita-elf-create eboot.elf eboot.velf
vita-make-fself -c -at 0x0E -m 0x2000 eboot.velf eboot.bin
python3 "$root/scripts/check-imports.py" eboot.elf "$VITASDK/share/vita-headers/db/360"
