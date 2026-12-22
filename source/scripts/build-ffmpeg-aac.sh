#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
archive="$(realpath "${1:?Pass original ffmpeg-7.1.5.tar.xz}")"
mode="${2:-vita}"
[[ "$(sha256sum "$archive" | cut -d' ' -f1)" == de668509caf9e35e3cd162473441fdb29538c6d96ed080292b3cf9e6fc5d558f ]] || { echo "Archive digest mismatch"; exit 2; }
root="$PWD"
src="$root/build-ffmpeg-src/ffmpeg-7.1.5"
if [[ ! -d "$src" ]]; then
  mkdir -p "$(dirname "$src")"; tar -xJf "$archive" -C "$(dirname "$src")"
  patch -d "$src" -p1 < "$root/third_party/ffmpeg/0001-aac-only-transform-limit.patch"
fi
grep -q "VI-NET RADIO: cap transform tables" "$src/libavutil/tx_template.c" || { echo "Unpatched FFmpeg source; use fresh extraction"; exit 2; }
extra=()
case "$mode" in
  vita)
    : "${VITASDK:?Set VITASDK}"; export PATH="$VITASDK/bin:$PATH"
    build="$root/build-ffmpeg-vita-final"
    extra=(--target-os=none --arch=arm --cpu=cortex-a9 --enable-cross-compile --cross-prefix=arm-vita-eabi-
       "--extra-cflags=-ffunction-sections -fdata-sections -fno-strict-aliasing -fno-short-enums -Wno-error=incompatible-pointer-types")
    ;;
  host) build="$root/build-ffmpeg-host"; extra=("--extra-cflags=-ffunction-sections -fdata-sections");;
  *) exit 2;;
esac
[[ ! -e "$build" ]] || { echo "Use fresh FFmpeg build directory: $build"; exit 2; }
mkdir "$build"; cd "$build"
"$src/configure" "${extra[@]}" --disable-all --enable-avcodec --enable-avutil --enable-decoder=aac \
  --disable-autodetect --disable-network --disable-pthreads --disable-asm --enable-small --disable-doc \
  --disable-debug --disable-programs --disable-gpl --disable-nonfree --disable-version3 \
  --disable-iconv --disable-lzma --disable-zlib 2>&1 | tee configure.log
make -j"${JOBS:-4}" 2>&1 | tee make.log
