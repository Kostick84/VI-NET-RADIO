#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build-host-0.4.0
f=(-std=c11 -Wall -Wextra -Werror -g -fsanitize=address,undefined -fno-pie -no-pie -Iinclude -Itests/mock_sdk)
d=build-host-0.4.0
run(){ local name=$1; shift; gcc "${f[@]}" "$@" -o "$d/$name"; echo "==== $name"; ASAN_OPTIONS=detect_leaks=0 "$d/$name"; }
run audio_worker tests/audio_worker_mock.c src/audio/audio_probe.c src/audio/pcm_probe.c -pthread
run audio_worker_bg -DVINET_BG_SERVICE=1 tests/audio_worker_mock.c src/audio/audio_probe.c src/audio/pcm_probe.c -pthread
run audio_worker_radio -DVINET_BG_SERVICE=1 -DVINET_RADIO_SERVICE=1 tests/audio_worker_mock.c src/audio/audio_probe.c src/audio/pcm_probe.c -pthread
run playlist tests/playlist_tests.c src/data/playlist.c
run playlist_io tests/playlist_io_mock.c src/data/playlist.c src/data/playlist_io.c
run bg_client -DVINET_BG_CLIENT=1 tests/bg_client_mock.c src/bg/client.c
run frame -DVINET_BG_CLIENT=1 tests/frame_tests.c src/ui/diagnostic.c
run log_worker -DVINET_SYSTEM_TEST=1 tests/log_worker_mock.c src/sys/log.c -pthread
run log_batch -DVINET_SYSTEM_TEST=1 -DVINET_BG_SERVICE=1 tests/log_worker_mock.c src/sys/log.c -pthread
run pcm tests/pcm_tests.c src/audio/pcm_probe.c
run pcm_bg -DVINET_BG_SERVICE=1 tests/pcm_tests.c src/audio/pcm_probe.c
run system tests/system_tests.c src/sys/lifecycle.c src/ui/shared_guard.c src/ui/diagnostic.c
run mp3_stream tests/mp3_stream_tests.c src/audio/mp3_stream.c
run aac_stream tests/aac_stream_tests.c src/audio/aac_stream.c
run aac_decoder tests/aac_decoder_mock.c src/audio/aac_decoder.c src/audio/aac_stream.c
run radio_network tests/radio_network_mock.c src/net/radio_mp3.c src/audio/mp3_stream.c src/audio/aac_stream.c
gcc "${f[@]}" -Dmain=bg_service_main -c src/bg/service.c -o "$d/service.o"
gcc "${f[@]}" tests/bg_service_mock.c "$d/service.o" -o "$d/bg_service"
for i in 0 1 2 3 4 5 6; do ASAN_OPTIONS=detect_leaks=0 "$d/bg_service" "$i"; done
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
gcc "${f[@]}" -DVINET_TEST_REAL_DECODER -Ithird_party/minimp3 tests/radio_network_mock.c src/net/radio_mp3.c src/audio/mp3_decoder.c src/audio/mp3_stream.c src/audio/aac_stream.c -lm -o "$d/real_network"
ASAN_OPTIONS=detect_leaks=0 "$d/real_network" "$fixture"

ASAN_OPTIONS=detect_leaks=0 "$d/mp3_decoder" assets/system/diagnostic.mp3 44100 2
