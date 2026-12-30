#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 Lorenzo Morelli
# Test key map for 8 players on one (virtual) keyboard: rewrites only the left stick and X of players 1-8 in Eden's qt-config.ini.
# Run tools/debug/eden-state.sh backup first; Eden must be closed. Usage: EDEN_DIR=... tools/debug/eden-testkeys.py
#   shared by all players (unchanged):  A = c, B = x, L/R = q/e, + = m      stick up / right = w / d
#   per player                P1  P2  P3  P4  P5  P6  P7  P8
#     stick down              s   b   f   g   h   o   u   y
#     stick left              a   ,   .   /   ;   '   [   ]
#     X (rear view in race)   v   2   3   4   5   6   7   8
import os, re, subprocess, sys
DOWN, LEFT, X = "SBFGHOUY", "A,./;'[]", "V2345678"
if subprocess.run(["pgrep", "-x", "eden"], capture_output=True).returncode == 0: sys.exit("Eden is running: close it first")
if not os.path.isdir(os.path.expanduser(os.environ.get("EDEN_TEST_BACKUP", "~/.local/share/mk8dx-8p-test/backup"))):
    sys.exit("no backup: run tools/debug/eden-state.sh backup first")
p = os.path.join(os.environ["EDEN_DIR"], "user/config/qt-config.ini")
s = open(p, encoding="utf-8", newline="").read()
def key(c): return f"engine$0keyboard$1code$0{ord(c)}$1toggle$00"
def put(k, v):
    global s
    for name, val in ((k + "\\default", "false"), (k, f'"{v}"')):
        s, n = re.subn(rf"(?m)^{re.escape(name)}=[^\r\n]*", lambda m: f"{name}={val}", s)
        if n != 1: sys.exit(f"{name}: {n} lines, nothing written")
for i in range(8):
    put(f"player_{i}_lstick", f"engine:analog_from_button,up:{key('W')},down:{key(DOWN[i])},left:{key(LEFT[i])},right:{key('D')},"
        "modifier:engine$0keyboard$1code$016777248$1toggle$00,modifier_scale:0.500000")
    put(f"player_{i}_button_x", f"engine:keyboard,code:{ord(X[i])},toggle:0")
open(p, "w", encoding="utf-8", newline="").write(s); print("test key map written")
