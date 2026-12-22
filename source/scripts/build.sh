#!/usr/bin/env bash
set -eu
set -o pipefail
cd "$(dirname "$0")/.."
: "${VITASDK:?Set VITASDK to your installed VitaSDK root first}"
export PATH="$VITASDK/bin:$PATH"
# A new directory per clean build, to avoid deleting your previous results.
build="${1:-build-0.2.3}"
if [[ -e "$build" ]]; then
  echo "Build directory already exists; choose a fresh name: bash scripts/build.sh build-0.2.3-retry" >&2
  exit 2
fi
mkdir -p "$build"
{
  bash scripts/check-env.sh
  cmake -S . -B "$build" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$VITASDK/share/vita.toolchain.cmake" -DCMAKE_BUILD_TYPE=Release -DVINET_SYSTEM_TEST=ON
  cmake --build "$build" --verbose
  python3 scripts/check-vpk.py --system "$build/VI-NET-RADIO-0.2.3-bgm.vpk"
  if [[ -d "$VITASDK/share/vita-headers/db/360" ]]; then
    python3 scripts/check-imports.py "$build/vi-net-radio" "$VITASDK/share/vita-headers/db/360"
  fi
} 2>&1 | tee "$build/build.log"
