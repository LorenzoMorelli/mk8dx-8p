#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 Lorenzo Morelli
# Starts a persistent gdb session connected to Eden's GDB stub (use_gdbstub=true, port 6543, ONE connection only).
# Commands come from the run/in fifo (see g.sh), output goes to run/gdb.out. Usage: tools/debug/start.sh [port]
D="$(cd "$(dirname "$0")" && pwd)"; R="$D/run"; PORT="${1:-6543}"
mkdir -p "$R"
pkill -x gdb 2>/dev/null; sleep 0.5
rm -f "$R/in" "$R/gdb.out"; mkfifo "$R/in"; : > "$R/gdb.out"
( exec 3>"$R/in"; while kill -0 $$ 2>/dev/null; do sleep 3600; done ) &   # keeps the fifo open for writing
echo $! > "$R/keeper.pid"
gdb -q -nx -x "$D/fp.py" -ex "set pagination off" -ex "set confirm off" -ex "set architecture aarch64" \
    -ex "target remote 127.0.0.1:$PORT" < "$R/in" > "$R/gdb.out" 2>&1 &
echo $! > "$R/gdb.pid"
sleep 2; tail -5 "$R/gdb.out"
