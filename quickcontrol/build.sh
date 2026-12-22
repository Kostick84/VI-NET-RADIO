#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
: "${VITASDK:?Set VITASDK}"
: "${PAF_HEADERS:?Set PAF_HEADERS to patched include directory}"
export PATH="$VITASDK/bin:$PATH"
mkdir -p out
arm-vita-eabi-g++ -c quickprobe.cpp -o out/quickprobe.o -I"$PAF_HEADERS" -O2 -fno-rtti -fno-exceptions -fno-builtin -fshort-wchar -fno-threadsafe-statics -fno-sized-deallocation -Wno-unused-function -Wno-sign-compare -Wno-template-body '-D__declspec(x)='
arm-vita-eabi-gcc -c paf_stubs.S -o out/paf_stubs.o
arm-vita-eabi-g++ -nostartfiles -nostdlib -Wl,-q -Wl,-Map=out/plugin.map out/quickprobe.o out/paf_stubs.o -o out/plugin.elf -lSceLibKernel_stub -lSceAppMgr_stub -lSceIofilemgr_stub -lSceKernelThreadMgr_stub -lSceRtc_stub -lSceSysmem_stub -lgcc
if arm-vita-eabi-objdump -h out/plugin.elf | grep -Eq '\.(init_array|ctors)'; then echo 'Unexpected static constructors'; exit 1; fi
vita-elf-create -e exports.yml -s out/plugin.elf out/plugin.velf
vita-make-fself -c out/plugin.velf out/vinet_quickcontrol.suprx
arm-vita-eabi-gcc -Os -Wall -Wextra -c loader.c -o out/loader.o
arm-vita-eabi-gcc -c sc_link_stub.S -o out/sc_link_stub.o
arm-vita-eabi-gcc -Wl,-q -Wl,--defsym=__sce_headroom=0x2000 out/loader.o out/sc_link_stub.o -o out/loader.elf -lSceAppMgr_stub -lSceIofilemgr_stub -lSceLibKernel_stub -lSceProcessmgr_stub
vita-elf-create out/loader.elf out/loader.velf
vita-make-fself -c out/loader.velf out/eboot.bin
vita-mksfoex -s TITLE_ID=VINET0020 -s APP_VER=00.03 'VI-NET Quick Control' out/param.sfo
vita-pack-vpk -s out/param.sfo -b out/eboot.bin -a out/vinet_quickcontrol.suprx=vinet_quickcontrol.suprx -a assets/stop.png=stop.png -a assets/icon0.png=sce_sys/icon0.png -a assets/bg0.png=sce_sys/livearea/contents/bg0.png -a assets/startup.png=sce_sys/livearea/contents/startup.png -a assets/template.xml=sce_sys/livearea/contents/template.xml -a LICENSE=licenses/GPL-3.0.txt -a CLIENT-LICENSE.txt=licenses/Apache-2.0.txt -a UPSTREAM-NOTICE.txt=licenses/UPSTREAM-NOTICE.txt out/VI-NET-RADIO-Quick-Control-0.3.vpk
arm-vita-eabi-size out/plugin.elf out/loader.elf
