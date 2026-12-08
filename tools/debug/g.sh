#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 Lorenzo Morelli
# Sends commands to the start.sh session (one per argument) and prints the new output. Examples:
#   tools/debug/g.sh "interrupt" ; tools/debug/g.sh "monitor get info" "x/4gx 0x..." ; tools/debug/g.sh "continue &"
# WAIT = maximum wait in half seconds (default 60). With the target running, "interrupt" is needed before and "stepi" + "continue &" after.
R="$(cd "$(dirname "$0")" && pwd)/run"
n=$(wc -c < "$R/gdb.out")
for c in "$@"; do echo "$c" > "$R/in"; done
echo "echo @@DONE@@\\n" > "$R/in"
for i in $(seq 1 "${WAIT:-60}"); do tail -c +$((n+1)) "$R/gdb.out" | grep -q "@@DONE@@" && break; sleep 0.5; done
tail -c +$((n+1)) "$R/gdb.out" | grep -v "@@DONE@@"
