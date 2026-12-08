#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 Lorenzo Morelli
# Launch Eden (portable) with MK8D and tail its log. Usage: scripts/run-eden.sh
HERE="$(cd "$(dirname "$0")/.." && pwd)"
# EDEN_DIR = folder of a portable Eden (contains eden.AppImage and user/)
EDEN="${EDEN_DIR:-}"
[ -n "$EDEN" ] && [ -x "$EDEN/eden.AppImage" ] || { echo "set EDEN_DIR to the folder of a portable Eden (with eden.AppImage and user/)" >&2; exit 1; }
# MK8D_GAME = base game file (.xci/.nsp); by default the first "Mario Kart 8 Deluxe*.xci" in $EDEN/../games
GAME="${MK8D_GAME:-$(ls "$EDEN/../games/Mario Kart 8 Deluxe"*.xci 2>/dev/null | head -1)}"
[ -f "$GAME" ] || { echo "game not found: set MK8D_GAME" >&2; exit 1; }
cd "$EDEN" || exit 1
mkdir -p user/log; : > user/log/eden_log.txt 2>/dev/null
# RenderDoc ready by default: capture ONE frame with F12 (RenderDoc's key), file in /tmp/RenderDoc. Do NOT use Eden's
# "Toggle Renderdoc Capture" key (renderdoc_hotkey): the start/stop capture on Eden copies 128 MB per frame (6 Nov: PC froze).
# It is used to capture the intermittent graphical glitch (STATE "Open issues"). RENDERDOC=0 to launch without it.
if [ "${RENDERDOC:-1}" = "1" ] && [ -f /etc/vulkan/implicit_layer.d/renderdoc_capture.json ]; then export ENABLE_VULKAN_RENDERDOC_CAPTURE=1; fi
./eden.AppImage -g "$GAME" >/dev/null 2>&1 &
echo "eden pid $!  log: $EDEN/user/log/eden_log.txt"
