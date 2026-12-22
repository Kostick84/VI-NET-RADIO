#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
d=build-host-0623; mkdir -p "$d" build-host-0.6.4-ui build-host-0.6.8-ui
f=(-DVINET_RELEASE_100=1 -DVINET_MEM5_EXPERIMENT=1 -std=c11 -Wall -Wextra -Werror -g -fsanitize=address,undefined -fno-pie -no-pie -Iinclude -Itests/mock_sdk)
for v in 060 061 062 063 064 065 066 067 068 069 0610 0611 0612 0615 0617 0618 0619 0620 0621 0622 0623; do f+=(-DVINET_UI_${v}_RELEASE=1); done
run(){ local name=$1;shift;gcc "${f[@]}" "$@" -o "$d/$name"; ASAN_OPTIONS=detect_leaks=0 "$d/$name"; }
run quick_control tests/quick_control_test.c
run quick_text ../quickcontrol/quick_text_test.c
run stream_ring tests/stream_ring_tests.c src/data/settings.c
run manager_frame -DVINET_HOST_HELP_LAYOUT=1 -DVINET_BG_CLIENT=1 -DVINET_MANAGER_UI=1 tests/manager_frame_tests.c src/ui/diagnostic.c src/ui/manager.c src/data/playlist.c src/data/groups.c src/data/settings.c
run bg_client -DVINET_BG_CLIENT=1 tests/bg_client_mock.c src/bg/client.c
gcc "${f[@]}" -UVINET_UI_060_RELEASE -DVINET_POWER_PROBE=1 -DVINET_OWNER_EXIT_PROBE=1 -Dmain=bg_service_main -c src/bg/service.c -o "$d/service.o"
gcc "${f[@]}" -UVINET_UI_060_RELEASE -DVINET_POWER_PROBE=1 -DVINET_OWNER_EXIT_PROBE=1 tests/bg_service_mock.c src/data/settings.c "$d/service.o" -o "$d/bg_service"
for i in {0..16}; do ASAN_OPTIONS=detect_leaks=0 "$d/bg_service" "$i"; done

gcc "${f[@]}" tests/radio_network_mock.c src/net/radio_mp3.c src/net/icy_metadata.c src/audio/mp3_stream.c src/audio/aac_stream.c -o "$d/retry_interval"
ASAN_OPTIONS=detect_leaks=0 "$d/retry_interval" interval

gcc "${f[@]}" -Wno-deprecated-declarations -DVINET_MODERN_TLS=1 -DVINET_TEST_MODERN_OOM=1 tests/radio_network_mock.c src/net/radio_mp3.c src/net/icy_metadata.c src/audio/mp3_stream.c src/audio/aac_stream.c -o "$d/compressed_oom"
ASAN_OPTIONS=detect_leaks=0 "$d/compressed_oom" oom
ASAN_OPTIONS=detect_leaks=0 "$d/compressed_oom" reuse

gcc "${f[@]}" tests/bg_memory_probe_test.c src/bg/memory_probe.c -o "$d/bg_memory_probe"
for i in {0..7}; do ASAN_OPTIONS=detect_leaks=0 "$d/bg_memory_probe" "$i"; done
