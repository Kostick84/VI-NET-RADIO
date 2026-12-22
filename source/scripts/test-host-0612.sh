#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build-host-0.6.12-ui
f=(-std=c11 -Wall -Wextra -Werror -g -fsanitize=address,undefined -fno-pie -no-pie -Iinclude -Itests/mock_sdk)
d=build-host-0.6.12-ui
run(){ local name=$1; shift; gcc "${f[@]}" "$@" -o "$d/$name"; echo "==== $name"; ASAN_OPTIONS=detect_leaks=0 "$d/$name"; }
run audio_worker tests/audio_worker_mock.c src/audio/audio_probe.c src/audio/pcm_probe.c -pthread
run audio_worker_bg -DVINET_BG_SERVICE=1 tests/audio_worker_mock.c src/audio/audio_probe.c src/audio/pcm_probe.c -pthread
run audio_worker_power -DVINET_BG_SERVICE=1 -DVINET_POWER_PROBE=1 -DVINET_POWER_ONLY_TEST=1 tests/audio_worker_mock.c src/audio/audio_probe.c src/audio/pcm_probe.c -pthread
run tls_endpoint_policy tests/tls_endpoint_policy_test.c
run bgm_recovery_policy tests/bgm_recovery_policy_test.c
run audio_worker_adoption -DVINET_BG_SERVICE=1 -DVINET_POWER_PROBE=1 -DVINET_BGM_RECOVERY_PROBE=1 -DVINET_LOCAL_ADOPT_PROBE=1 -DVINET_REPEAT_ADOPT_PROBE=1 -DVINET_ADOPTION_ONLY_TEST=1 tests/audio_worker_mock.c src/audio/audio_probe.c src/audio/pcm_probe.c -pthread
gcc "${f[@]}" -DVINET_BG_SERVICE=1 -DVINET_POWER_PROBE=1 -DVINET_BGM_RECOVERY_PROBE=1 -DVINET_LOCAL_ADOPT_PROBE=1 -DVINET_REPEAT_ADOPT_PROBE=1 -DVINET_OWNER_EXIT_PROBE=1 -DVINET_OWNER_EXIT_TEST=1 tests/audio_worker_mock.c src/audio/audio_probe.c src/audio/pcm_probe.c -pthread -o "$d/audio_worker_owner_exit"
for mode in 0 1 2; do ASAN_OPTIONS=detect_leaks=0 "$d/audio_worker_owner_exit" "$mode"; done
run audio_worker_radio -DVINET_BG_SERVICE=1 -DVINET_POWER_PROBE=1 -DVINET_BGM_RECOVERY_PROBE=1 -DVINET_LOCAL_ADOPT_PROBE=1 -DVINET_REPEAT_ADOPT_PROBE=1 -DVINET_RADIO_SERVICE=1 tests/audio_worker_mock.c src/audio/audio_probe.c src/audio/pcm_probe.c -pthread
run playlist tests/playlist_tests.c src/data/playlist.c
run playlist_io -DVINET_UI_066_RELEASE=1 -DVINET_UI_067_RELEASE=1 -DVINET_UI_068_RELEASE=1 -DVINET_UI_069_RELEASE=1 -DVINET_UI_0610_RELEASE=1 -DVINET_UI_0611_RELEASE=1 -DVINET_UI_0612_RELEASE=1 -DVINET_UI_063_RELEASE=1 tests/playlist_io_mock.c src/data/playlist.c src/data/playlist_io.c src/data/groups.c src/data/settings.c src/data/store.c src/ui/manager.c
run ime_input tests/ime_input_mock.c src/ui/ime_input.c
run manager_frame -DVINET_UI_064_RELEASE=1 -DVINET_UI_065_RELEASE=1 -DVINET_UI_066_RELEASE=1 -DVINET_UI_067_RELEASE=1 -DVINET_UI_068_RELEASE=1 -DVINET_UI_069_RELEASE=1 -DVINET_UI_0610_RELEASE=1 -DVINET_UI_0611_RELEASE=1 -DVINET_UI_0612_RELEASE=1 -DVINET_UI_063_RELEASE=1 -DVINET_HOST_HELP_LAYOUT=1 -DVINET_UI_060_RELEASE=1 -DVINET_UI_061_RELEASE=1 -DVINET_UI_062_RELEASE=1 -DVINET_BG_CLIENT=1 -DVINET_MANAGER_UI=1 tests/manager_frame_tests.c src/ui/diagnostic.c src/ui/manager.c src/data/playlist.c src/data/groups.c
run net_status tests/net_status_tests.c
run ui_network tests/ui_network_tests.c src/sys/ui_network.c
run touch_gesture tests/touch_gesture_tests.c
run bg_client -DVINET_UI_066_RELEASE=1 -DVINET_UI_067_RELEASE=1 -DVINET_UI_068_RELEASE=1 -DVINET_UI_069_RELEASE=1 -DVINET_UI_0610_RELEASE=1 -DVINET_UI_0611_RELEASE=1 -DVINET_UI_0612_RELEASE=1 -DVINET_BG_CLIENT=1 tests/bg_client_mock.c src/bg/client.c
run frame -DVINET_UI_065_RELEASE=1 -DVINET_UI_066_RELEASE=1 -DVINET_UI_067_RELEASE=1 -DVINET_UI_068_RELEASE=1 -DVINET_UI_069_RELEASE=1 -DVINET_UI_0610_RELEASE=1 -DVINET_UI_0611_RELEASE=1 -DVINET_UI_0612_RELEASE=1 -DVINET_BG_CLIENT=1 -DVINET_POWER_PROBE=1 -DVINET_BGM_RECOVERY_PROBE=1 -DVINET_LOCAL_ADOPT_PROBE=1 -DVINET_REPEAT_ADOPT_PROBE=1 tests/frame_tests.c src/ui/diagnostic.c
run log_worker -DVINET_UI_064_RELEASE=1 -DVINET_UI_065_RELEASE=1 -DVINET_UI_066_RELEASE=1 -DVINET_UI_067_RELEASE=1 -DVINET_UI_068_RELEASE=1 -DVINET_UI_069_RELEASE=1 -DVINET_UI_0610_RELEASE=1 -DVINET_UI_0611_RELEASE=1 -DVINET_UI_0612_RELEASE=1 -DVINET_SYSTEM_TEST=1 tests/log_worker_mock.c src/sys/log.c -pthread
run log_batch -DVINET_UI_064_RELEASE=1 -DVINET_UI_065_RELEASE=1 -DVINET_UI_066_RELEASE=1 -DVINET_UI_067_RELEASE=1 -DVINET_UI_068_RELEASE=1 -DVINET_UI_069_RELEASE=1 -DVINET_UI_0610_RELEASE=1 -DVINET_UI_0611_RELEASE=1 -DVINET_UI_0612_RELEASE=1 -DVINET_SYSTEM_TEST=1 -DVINET_BG_SERVICE=1 tests/log_worker_mock.c src/sys/log.c -pthread
run icy_metadata tests/icy_metadata_tests.c src/net/icy_metadata.c
run pcm tests/pcm_tests.c src/audio/pcm_probe.c
run pcm_bg -DVINET_BG_SERVICE=1 tests/pcm_tests.c src/audio/pcm_probe.c
run system tests/system_tests.c src/sys/lifecycle.c src/ui/shared_guard.c src/ui/diagnostic.c
run mp3_stream tests/mp3_stream_tests.c src/audio/mp3_stream.c
run aac_stream tests/aac_stream_tests.c src/audio/aac_stream.c
ffsrc="$PWD/build-ffmpeg-src/ffmpeg-7.1.5"
ffbuild="$PWD/build-ffmpeg-host"
[[ -f "$ffbuild/libavcodec/libavcodec.a" && -f "$ffbuild/libavutil/libavutil.a" ]]
ff=(-I"$ffbuild" -I"$ffsrc")
fflibs=("$ffbuild/libavcodec/libavcodec.a" "$ffbuild/libavutil/libavutil.a" -lm)
gcc "${f[@]}" "${ff[@]}" tests/aac_decoder_tests.c src/audio/aac_decoder.c src/audio/aac_stream.c "${fflibs[@]}" -o "$d/aac_decoder"
ASAN_OPTIONS=detect_leaks=0 "$d/aac_decoder" assets/system/diagnostic.aac 44100 2
for cfg in '24000 1' '48000 2' '22050 2' '96000 2'; do
    read -r rate channels <<< "$cfg"
    af="$d/original-aac-$rate-$channels.aac"
    ffmpeg -hide_banner -loglevel error -y -f lavfi -i "sine=frequency=523:sample_rate=$rate:duration=0.6" -ac "$channels" -c:a aac -b:a 64k -f adts "$af"
    ASAN_OPTIONS=detect_leaks=0 "$d/aac_decoder" "$af" "$rate" "$channels"
done
run radio_network -DVINET_UI_068_RELEASE=1 -DVINET_UI_069_RELEASE=1 -DVINET_UI_0610_RELEASE=1 -DVINET_UI_0611_RELEASE=1 -DVINET_UI_0612_RELEASE=1 tests/radio_network_mock.c src/net/radio_mp3.c src/net/icy_metadata.c src/audio/mp3_stream.c src/audio/aac_stream.c
gcc "${f[@]}" -DVINET_POWER_PROBE=1 -DVINET_OWNER_EXIT_PROBE=1 -DVINET_UI_063_RELEASE=1 -DVINET_UI_066_RELEASE=1 -DVINET_UI_067_RELEASE=1 -DVINET_UI_068_RELEASE=1 -DVINET_UI_069_RELEASE=1 -DVINET_UI_0610_RELEASE=1 -DVINET_UI_0611_RELEASE=1 -DVINET_UI_0612_RELEASE=1 -Dmain=bg_service_main -c src/bg/service.c -o "$d/service.o"
gcc "${f[@]}" -DVINET_POWER_PROBE=1 -DVINET_OWNER_EXIT_PROBE=1 -DVINET_UI_063_RELEASE=1 -DVINET_UI_066_RELEASE=1 -DVINET_UI_067_RELEASE=1 -DVINET_UI_068_RELEASE=1 -DVINET_UI_069_RELEASE=1 -DVINET_UI_0610_RELEASE=1 -DVINET_UI_0611_RELEASE=1 -DVINET_UI_0612_RELEASE=1 tests/bg_service_mock.c src/data/settings.c "$d/service.o" -o "$d/bg_service"
for i in 0 1 2 3 4 5 6 7 8 9 10 11 12 13 14; do ASAN_OPTIONS=detect_leaks=0 "$d/bg_service" "$i"; done
# Test the real, unmodified upstream decoder, not a decoder stub. Generate
# original signals locally; ffmpeg is a host fixture tool, not a Vita dependency.
if [[ ! -s third_party/minimp3/minimp3.h ]]; then
    echo "BLOCKED: real decoder tests and ARM release need upstream minimp3.h."
    exit 2
fi
gcc "${f[@]}" -Ithird_party/minimp3 tests/mp3_decoder_tests.c src/audio/mp3_decoder.c src/audio/mp3_stream.c -lm -o "$d/mp3_decoder"
for config in '44100 2 128k' '44100 2 256k' '32000 1 96k' '48000 2 128k'; do
    read -r rate channels bitrate <<< "$config"
    fixture="$d/original-tone-$rate-$channels-$bitrate.mp3"
    ffmpeg -hide_banner -loglevel error -y -f lavfi -i "sine=frequency=523:sample_rate=$rate:duration=1.5" \
      -ac "$channels" -codec:a libmp3lame -b:a "$bitrate" -write_xing 0 -id3v2_version 0 -map_metadata -1 "$fixture"
    ASAN_OPTIONS=detect_leaks=0 "$d/mp3_decoder" "$fixture" "$rate" "$channels"
done
# The production network producer + decoder + PCM queue, with HTTP split
# at deliberately awkward 73-byte boundaries. Short fixture fits the
# bounded queue without a second consumer thread.
fixture="$d/original-short-network.mp3"
ffmpeg -hide_banner -loglevel error -y -f lavfi -i "sine=frequency=523:sample_rate=44100:duration=0.36" \
    -ac 2 -codec:a libmp3lame -b:a 128k -write_xing 0 -id3v2_version 0 -map_metadata -1 "$fixture"
aacfixture="$d/original-short-network.aac"
ffmpeg -hide_banner -loglevel error -y -f lavfi -i "sine=frequency=523:sample_rate=44100:duration=0.18" -ac 2 -c:a aac -b:a 96k -f adts "$aacfixture"
gcc "${f[@]}" "${ff[@]}" -DVINET_UI_068_RELEASE=1 -DVINET_UI_069_RELEASE=1 -DVINET_UI_0610_RELEASE=1 -DVINET_UI_0611_RELEASE=1 -DVINET_UI_0612_RELEASE=1 -DVINET_TEST_REAL_DECODER -DVINET_TEST_REAL_AAC -Ithird_party/minimp3 tests/radio_network_mock.c src/net/radio_mp3.c src/net/icy_metadata.c src/audio/mp3_decoder.c src/audio/mp3_stream.c src/audio/aac_stream.c src/audio/aac_decoder.c "${fflibs[@]}" -o "$d/real_network"
ASAN_OPTIONS=detect_leaks=0 "$d/real_network" "$fixture" "$aacfixture"

ASAN_OPTIONS=detect_leaks=0 "$d/mp3_decoder" assets/system/diagnostic.mp3 44100 2
