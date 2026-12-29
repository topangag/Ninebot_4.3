#!/bin/bash
# Rebuild Asuka-OS3-OS3919-SAFE-SLOT.bin on macOS without the Windows kit:
# compile os3_v51/frontend.c, then splice the module into the OS3.9.18 SAFE-SLOT
# (same stock 1945 base, hooks and asuka_os26.rfs resource partition).
#
# Requires: Homebrew llvm (clang with RISC-V target), ld.lld (e.g. conda-forge lld),
# python3 with numpy, and the ninebot-43-emulator checkout (container/FIT readers).
#   LLVM_BIN=/usr/local/opt/llvm/bin LLD=/path/to/ld.lld \
#   EMULATOR=/path/to/ninebot-43-emulator ./rebuild.sh
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
FW="$(cd "$HERE/../.." && pwd)"
REPO="$(cd "$FW/.." && pwd)"
LLVM_BIN="${LLVM_BIN:-$(brew --prefix llvm)/bin}"
LLD="${LLD:-ld.lld}"
PY="${PYTHON:-python3}"
export EMULATOR="${EMULATOR:-$REPO/../ninebot-43-emulator}"
BASE="${BASE:-$REPO/assets/Asuka-OS3-OS3918-SAFE-SLOT.bin}"
OUT="${OUT:-$REPO/assets/Asuka-OS3-OS3919-SAFE-SLOT.bin}"
B="$(mktemp -d)"
trap 'rm -rf "$B"' EXIT

# Same layout as the Windows kit: os3_v51 includes ../os2_v35/*.h and n3_api.h.
# OS3.9.19/os2_v35 carries the OS3.9.18 tile_xy (silver ring tiles hud068-075);
# V38/os2_v35 is an older snapshot and misplaces them by ~8 px.
mkdir -p "$B/kit"
cp -R "$FW/OS3.9.19/os3_v51" "$B/kit/os3_v51"
cp -R "$FW/OS3.9.19/os2_v35" "$B/kit/os2_v35"
cp -R "$FW/V38/custom_c_sdk" "$B/kit/custom_c_sdk"

CC=("$LLVM_BIN/clang" --target=riscv32-unknown-elf -march=rv32imac -mabi=ilp32)
"${CC[@]}" -c "$HERE/save_restore.S" -o "$B/sr.o"
"${CC[@]}" -Oz -ffreestanding -fno-builtin -ffunction-sections -c "$HERE/shifts.c" -o "$B/sh.o"
"${CC[@]}" -Oz -mrelax -msave-restore -fomit-frame-pointer -fno-unwind-tables \
    -fno-asynchronous-unwind-tables -fmerge-all-constants -mllvm -enable-machine-outliner=always \
    -Wall -Wextra -ffreestanding -fno-builtin -fno-common -fdata-sections -ffunction-sections \
    -I"$B/kit/custom_c_sdk" -c "$B/kit/os3_v51/frontend.c" -o "$B/m.o"
"$LLD" --relax --gc-sections --icf=all -T"$B/kit/custom_c_sdk/linker.ld" \
    "$B/m.o" "$B/sr.o" "$B/sh.o" -o "$B/m.elf"
"$LLVM_BIN/llvm-objcopy" -O binary "$B/m.elf" "$B/m.bin"
"$LLVM_BIN/llvm-size" "$B/m.elf"
"$LLVM_BIN/llvm-nm" -n "$B/m.elf" > "$B/m.nm"
grep -q "^40660000 T custom_lvgl_hook$" "$B/m.nm" || { echo "custom_lvgl_hook is not at 0x40660000" >&2; exit 1; }

cc -O2 "$HERE/tea_enc.c" -o "$B/tea_enc"
TEA="$B/tea_enc" "$PY" "$HERE/splice.py" "$BASE" "$B/m.bin" "$OUT"
