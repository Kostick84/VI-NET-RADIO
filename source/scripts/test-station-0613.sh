#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build-host-0.6.12-ui
f=(-std=c11 -Wall -Wextra -Werror -g -fsanitize=address,undefined -fno-pie -no-pie -Iinclude -Itests/mock_sdk)
d=build-host-0.6.12-ui
run(){ local name=$1; shift; gcc "${f[@]}" "$@" -o "$d/$name"; echo "==== $name"; ASAN_OPTIONS=detect_leaks=0 "$d/$name"; }
run playlist_io -DVINET_UI_066_RELEASE=1 -DVINET_UI_067_RELEASE=1 -DVINET_UI_068_RELEASE=1 -DVINET_UI_069_RELEASE=1 -DVINET_UI_0610_RELEASE=1 -DVINET_UI_0611_RELEASE=1 -DVINET_UI_0612_RELEASE=1 -DVINET_UI_063_RELEASE=1 tests/playlist_io_mock.c src/data/playlist.c src/data/playlist_io.c src/data/groups.c src/data/settings.c src/data/store.c src/ui/manager.c
run manager_frame -DVINET_UI_064_RELEASE=1 -DVINET_UI_065_RELEASE=1 -DVINET_UI_066_RELEASE=1 -DVINET_UI_067_RELEASE=1 -DVINET_UI_068_RELEASE=1 -DVINET_UI_069_RELEASE=1 -DVINET_UI_0610_RELEASE=1 -DVINET_UI_0611_RELEASE=1 -DVINET_UI_0612_RELEASE=1 -DVINET_UI_063_RELEASE=1 -DVINET_HOST_HELP_LAYOUT=1 -DVINET_UI_060_RELEASE=1 -DVINET_UI_061_RELEASE=1 -DVINET_UI_062_RELEASE=1 -DVINET_BG_CLIENT=1 -DVINET_MANAGER_UI=1 tests/manager_frame_tests.c src/ui/diagnostic.c src/ui/manager.c src/data/playlist.c src/data/groups.c
