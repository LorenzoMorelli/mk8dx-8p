#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 Lorenzo Morelli
# Virtual keyboard (uinput, python-evdev) for automated Eden tests. Every event is sent only while the active window is Eden:
# otherwise all keys are released and the script stops, so nothing is ever typed into another window.
# Usage: vkbd.py "c c w:2 s*3:0.4 hold:c:30 c+5:1 shot"      US layout; one step per word, executed in order:
#   KEY[+KEY..][:SECONDS]   press for 0.12 s (or SECONDS), then pause 0.35 s        KEY*N[:PAUSE]  N presses
#   down:KEY / up:KEY       keep pressed across steps (everything is released at the end)
#   applet                  if Eden's "Controller Applet" window opens within 6 s, confirm it with Enter (game keys do nothing there)
#   w:SECONDS               wait (to hold the key W use hold:w:SECONDS)            focus  only check the active window
#   grab:FILE               save the Eden window to FILE with ImageMagick          shot   Ctrl+P (Eden screenshot, slower)
# Menu sequences and timings: docs/notes/eden_autotest.md. Needs write access to /dev/uinput and an X11/XWayland Eden window (xprop).
import subprocess, sys, time
from evdev import UInput, ecodes as e

NAMES = {"up": e.KEY_UP, "down": e.KEY_DOWN, "left": e.KEY_LEFT, "right": e.KEY_RIGHT, "ctrl": e.KEY_LEFTCTRL,
         "shift": e.KEY_LEFTSHIFT, "esc": e.KEY_ESC, "enter": e.KEY_ENTER, "space": e.KEY_SPACE,
         ",": e.KEY_COMMA, ".": e.KEY_DOT, "/": e.KEY_SLASH, ";": e.KEY_SEMICOLON, "'": e.KEY_APOSTROPHE,
         "[": e.KEY_LEFTBRACE, "]": e.KEY_RIGHTBRACE}

def code(k):
    return NAMES.get(k) or getattr(e, "KEY_" + k.upper())

def active():
    try:
        r = subprocess.run(["xprop", "-root", "_NET_ACTIVE_WINDOW"], capture_output=True, text=True, timeout=3).stdout
        wid = r.split("#")[-1].strip().split(",")[0]
        return subprocess.run(["xprop", "-id", wid, "WM_CLASS", "_NET_WM_NAME"], capture_output=True, text=True, timeout=3).stdout
    except Exception as x:
        return f"error {x}"

def main():
    steps = " ".join(sys.argv[1:]).split()
    codes = sorted({c for n, c in e.ecodes.items() if n.startswith("KEY_") and isinstance(c, int) and c < 128 and c > 0})
    held = set()
    with UInput({e.EV_KEY: codes}, name="mk8dx-test-keyboard") as ui:
        def send(c, v):
            ui.write(e.EV_KEY, c, v); ui.syn()
            (held.add if v else held.discard)(c)
        def guard():
            a = active()
            cls = next((l for l in a.splitlines() if l.startswith("WM_CLASS")), "")
            if "eden" not in cls.lower():
                for c in list(held): send(c, 0)
                sys.exit(f"STOP: the active window is not Eden: {a.strip()!r}")
        def sleep(t):
            end = time.time() + t
            while (left := end - time.time()) > 0:
                if held: guard()
                time.sleep(min(left, 0.5))
        def press(ks, t):
            guard()
            for c in ks: send(c, 1); time.sleep(0.02)
            sleep(t)
            for c in reversed(ks): send(c, 0)
        time.sleep(0.8)                       # the compositor needs time to pick up the new device
        try:
            for s in steps:
                if s == "focus": guard(); print(active().strip()); continue
                if s == "shot": press([code("ctrl"), code("p")], 0.12); time.sleep(1); continue
                if s == "applet":
                    for _ in range(12):
                        if "Controller Applet" in active(): time.sleep(0.5); press([code("enter")], 0.12); time.sleep(1.5); break
                        time.sleep(0.5)
                    print("applet still open" if "Controller Applet" in active() else "applet closed or absent"); continue
                if s.startswith("grab:"):
                    guard(); wid = subprocess.run(["xprop", "-root", "_NET_ACTIVE_WINDOW"], capture_output=True, text=True).stdout
                    subprocess.run(["magick", "import", "-window", wid.split("#")[-1].strip().split(",")[0], s[5:]], check=True); continue
                if s.startswith("w:"): sleep(float(s[2:])); continue
                if s.startswith("down:") and s[5:]: guard(); send(code(s[5:]), 1); continue
                if s.startswith("up:") and s[3:]: send(code(s[3:]), 0); continue
                if s.startswith("hold:"): s = s[5:]
                k, _, t = s.partition(":")
                if "*" in k:
                    k, n = k.split("*")
                    for _ in range(int(n)): press([code(k)], 0.12); time.sleep(float(t or 0.35))
                else:
                    press([code(x) for x in k.split("+")], float(t or 0.12)); time.sleep(0.35)
        finally:
            for c in list(held): send(c, 0)

main()
