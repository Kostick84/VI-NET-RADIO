#!/usr/bin/env bash
# Read-only inventory; does not install or modify the SDK.
set -u
printf 'VITASDK=%s\n' "${VITASDK:-UNSET}"
for t in arm-vita-eabi-gcc vita-elf-create vita-make-fself vita-mksfoex vita-pack-vpk cmake ninja python3; do
  printf '%s: ' "$t"; command -v "$t" || echo "MISSING"
done
arm-vita-eabi-gcc --version 2>&1 | head -n 2
cmake --version 2>&1 | head -n 2
ninja --version 2>&1 || true
if [[ -n "${VITASDK:-}" ]]; then
  ls "$VITASDK/share/" 2>&1
  ls "$VITASDK/arm-vita-eabi/lib/" 2>/dev/null | grep -Ei 'curl|ssl|crypto|mpg123|faad|audio|netctl|vita2d|sharedfb|display_stub|ctrl_stub|iofilemgr_stub|libkernel_stub' || true
fi
vita-make-fself --help 2>&1 || true
