#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 Lorenzo Morelli
# Save / restore the Eden state touched by an automated test: settings, MK8D saves, sd:/mk8dx-8p, list of screenshots.
# Usage: EDEN_DIR=... tools/debug/eden-state.sh backup|restore|check     (Eden must be closed)
# One backup at a time in $EDEN_TEST_BACKUP (default ~/.local/share/mk8dx-8p-test/backup); backup refuses to overwrite it, restore
# verifies the result and renames it to backup.restored-<date>. The mod folder is not included: it always holds the last deployed build.
set -e
E="${EDEN_DIR:?set EDEN_DIR}"; B="${EDEN_TEST_BACKUP:-$HOME/.local/share/mk8dx-8p-test/backup}"
T=0100152000022000; U="$E/user"
pgrep -x eden >/dev/null && { echo "Eden is running: close it first" >&2; exit 1; }
paths() { (cd "$U"; echo config; find nand/user/save -maxdepth 4 -type d -name $T; [ -d sdmc/mk8dx-8p ] && echo sdmc/mk8dx-8p); }
compare() { local r=0 p; while read -r p; do diff -r "$B/user/$p" "$U/$p" || r=1; done < "$B/paths"; return $r; }
case "$1" in
backup)
    [ -e "$B" ] && { echo "$B exists: restore it first" >&2; exit 1; }
    mkdir -p "$B/user"; paths > "$B/paths"
    while read -r p; do mkdir -p "$B/user/$(dirname "$p")"; cp -a "$U/$p" "$B/user/$p"; done < "$B/paths"
    find "$U/screenshots" -type f 2>/dev/null | sort > "$B/screenshots" || true
    compare && echo "saved in $B:" && cat "$B/paths";;
restore)
    [ -f "$B/paths" ] || { echo "no backup in $B" >&2; exit 1; }
    while read -r p; do
        case "$p" in config|nand/user/save/*/$T|sdmc/mk8dx-8p) ;; *) echo "unexpected path $p" >&2; exit 1;; esac
        rm -rf "${U:?}/$p"; cp -a "$B/user/$p" "$U/$p"
    done < "$B/paths"
    compare; echo "restored and verified"
    echo "screenshots taken since the backup (not removed):"; find "$U/screenshots" -type f 2>/dev/null | sort | comm -13 "$B/screenshots" -
    mv "$B" "$B.restored-$(date +%Y%m%d-%H%M%S)";;
check) compare && echo identical;;
*) sed -n 4,8p "$0"; exit 1;;
esac
