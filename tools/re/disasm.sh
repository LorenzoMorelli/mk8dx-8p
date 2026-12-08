#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 Lorenzo Morelli
# main NSO (decompressed or not) -> main.bin + main.syms + main.ann.asm (llvm-objdump annotated with the PLT import names).
# Usage: tools/re/disasm.sh <main (NSO from the exefs of the 4.0.1 update)> <output folder>
# Needs: python3 (with the lz4 module or lz4block.py next to it), llvm-objcopy, llvm-objdump.
# To extract the exefs from the update NCA: tools/re/exefs.py <prod.keys> <nca> <titlekey> <outdir> (your own keys, not included).
set -e
D="$(cd "$(dirname "$0")" && pwd)"; IN="$1"; OUT="${2:-.}"
[ -f "$IN" ] || { echo "usage: $0 <main.nso> <folder>" >&2; exit 1; }
mkdir -p "$OUT"
python3 -I "$D/nso.py" "$IN" "$OUT/main"                      # -> main.bin, main.syms
llvm-objcopy -I binary -O elf64-littleaarch64 --rename-section=.data=.text,code "$OUT/main.bin" "$OUT/main.elf"
llvm-objdump -d --triple=aarch64 "$OUT/main.elf" > "$OUT/main.asm"
python3 -I "$D/plt.py" "$OUT/main.bin" "$OUT/main.asm" "$OUT/main.ann.asm"
echo "ok: $OUT/main.bin, $OUT/main.ann.asm (address = offset in main; IPS = offset + 0x100)"
