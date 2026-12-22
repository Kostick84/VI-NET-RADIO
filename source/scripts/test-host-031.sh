#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build-host-0.3.1
f=(-std=c11 -Wall -Wextra -Werror -g -fsanitize=address,undefined -fno-pie -no-pie -Iinclude -Itests/mock_sdk)
d=build-host-0.3.1
run(){ local name=$1; shift; gcc "${f[@]}" "$@" -o "$d/$name"; echo "==== $name"; ASAN_OPTIONS=detect_leaks=0 "$d/$name"; }
run audio_worker tests/audio_worker_mock.c src/audio/audio_probe.c src/audio/pcm_probe.c -pthread
run audio_worker_bg -DVINET_BG_SERVICE=1 tests/audio_worker_mock.c src/audio/audio_probe.c src/audio/pcm_probe.c -pthread
run audio_worker_radio -DVINET_BG_SERVICE=1 -DVINET_RADIO_SERVICE=1 tests/audio_worker_mock.c src/audio/audio_probe.c src/audio/pcm_probe.c -pthread
run bg_client tests/bg_client_mock.c src/bg/client.c
run frame -DVINET_BG_CLIENT=1 tests/frame_tests.c src/ui/diagnostic.c
run log_worker -DVINET_SYSTEM_TEST=1 tests/log_worker_mock.c src/sys/log.c -pthread
run log_batch -DVINET_SYSTEM_TEST=1 -DVINET_BG_SERVICE=1 tests/log_worker_mock.c src/sys/log.c -pthread
run pcm tests/pcm_tests.c src/audio/pcm_probe.c
run pcm_bg -DVINET_BG_SERVICE=1 tests/pcm_tests.c src/audio/pcm_probe.c
run system tests/system_tests.c src/sys/lifecycle.c src/ui/shared_guard.c src/ui/diagnostic.c
run mp3_stream tests/mp3_stream_tests.c src/audio/mp3_stream.c
run radio_network tests/radio_network_mock.c src/net/radio_mp3.c src/audio/mp3_stream.c
gcc "${f[@]}" -Dmain=bg_service_main -c src/bg/service.c -o "$d/service.o"
gcc "${f[@]}" tests/bg_service_mock.c "$d/service.o" -o "$d/bg_service"
for i in 0 1 2 3 4 5 6; do ASAN_OPTIONS=detect_leaks=0 "$d/bg_service" "$i"; done
