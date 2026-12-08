#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 Lorenzo Morelli
# Install the built subsdk9 + main.npdm as an Eden mod (LayeredExeFS). Usage: scripts/deploy.sh [remove]
set -e
HERE="$(cd "$(dirname "$0")/.." && pwd)"
# EDEN_DIR = folder of a portable Eden (contains eden.AppImage and user/)
EDEN="${EDEN_DIR:-}"
[ -n "$EDEN" ] && [ -x "$EDEN/eden.AppImage" ] || { echo "set EDEN_DIR to the folder of a portable Eden (with eden.AppImage and user/)" >&2; exit 1; }
MOD="$EDEN/user/load/0100152000022000/mk8dx-8p/exefs"
if [ "$1" = "remove" ]; then
    rm -rf "$EDEN/user/load/0100152000022000/mk8dx-8p"; echo "mod removed"; exit 0
fi
test -f "$HERE/build/exlaunch/deploy/subsdk9" -a -f "$HERE/build/exlaunch/deploy/main.npdm"
mkdir -p "$MOD"
cp "$HERE/build/exlaunch/deploy/subsdk9" "$HERE/build/exlaunch/deploy/main.npdm" "$MOD/"
ls -la "$MOD"
