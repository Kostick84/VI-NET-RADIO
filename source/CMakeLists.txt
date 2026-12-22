cmake_minimum_required(VERSION 3.16)
if(NOT DEFINED CMAKE_TOOLCHAIN_FILE AND DEFINED ENV{VITASDK})
    set(CMAKE_TOOLCHAIN_FILE "$ENV{VITASDK}/share/vita.toolchain.cmake" CACHE FILEPATH "VitaSDK toolchain")
endif()
project(vi_net_radio VERSION 0.2.8 LANGUAGES C)
if(NOT VITA OR NOT CMAKE_CROSSCOMPILING)
    message(FATAL_ERROR "Select the VitaSDK ARM toolchain; a host binary cannot make a VPK.")
endif()
include("${VITASDK}/share/vita.cmake" REQUIRED)
option(VINET_SYSTEM_TEST "Build separate experimental system application (0.2.8)" ON)
if(VINET_SYSTEM_TEST)
    add_executable(vi-net-radio src/system_main.c src/sys/log.c src/sys/lifecycle.c
                   src/ui/diagnostic.c src/ui/shared_guard.c src/audio/audio_probe.c src/audio/pcm_probe.c)
    target_compile_definitions(vi-net-radio PRIVATE VINET_SYSTEM_TEST=1)
    # Keep boot-time parameters and fixed newlib heap through garbage collection.
    target_link_options(vi-net-radio PRIVATE
        -Wl,--undefined=sceUserMainThreadCpuAffinityMask
        -Wl,--undefined=sceUserMainThreadPriority
        -Wl,--undefined=sceUserMainThreadStackSize
        -Wl,--undefined=_newlib_heap_size_user)
    target_link_libraries(vi-net-radio PRIVATE SceAppMgr_stub SceSysmem_stub SceAudio_stub SceProcessmgr_stub)
    # System app: documented fself switches; private/system APIs require UNSAFE.
    # 8 MiB experimental budget, no physcont, no ASLR change, no kernel module.
    vita_create_self(eboot.bin vi-net-radio UNSAFE ATTRIBUTE 0x0E MEMSIZE 0x2000)
    set(VPK "VI-NET-RADIO-0.2.8-bgm.vpk")
    set(TITLE_ID VINET0003)
    set(APP_VER "00.28")
    set(APP_NAME "VI-NET RADIO BGM")
    set(LIVE "${CMAKE_CURRENT_SOURCE_DIR}/assets/system/sce_sys")
else()
    add_executable(vi-net-radio src/main.c src/sys/log.c src/ui/diagnostic.c)
    vita_create_self(eboot.bin vi-net-radio)
    set(VPK VI-NET-RADIO-0.1.0.vpk)
    set(TITLE_ID VINET0001)
    set(APP_VER "00.10")
    set(APP_NAME "VI-NET RADIO")
    set(LIVE "${CMAKE_CURRENT_SOURCE_DIR}/assets/sce_sys")
endif()
target_include_directories(vi-net-radio PRIVATE include)
set_target_properties(vi-net-radio PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED YES C_EXTENSIONS YES)
target_compile_options(vi-net-radio PRIVATE -Wall -Wextra -Wformat=2 -Os -g -ffunction-sections -fdata-sections)
target_link_options(vi-net-radio PRIVATE -Wl,--gc-sections -Wl,-Map=vi-net-radio.map)
target_link_libraries(vi-net-radio PRIVATE SceDisplay_stub SceCtrl_stub SceIofilemgr_stub SceLibKernel_stub)
vita_create_vpk("${VPK}" "${TITLE_ID}" eboot.bin
    VERSION "${APP_VER}"
    NAME "${APP_NAME}"
    FILE "${LIVE}/icon0.png" sce_sys/icon0.png
    FILE "${LIVE}/livearea/contents/bg0.png" sce_sys/livearea/contents/bg0.png
    FILE "${LIVE}/livearea/contents/startup.png" sce_sys/livearea/contents/startup.png
    FILE "${LIVE}/livearea/contents/template.xml" sce_sys/livearea/contents/template.xml
)
