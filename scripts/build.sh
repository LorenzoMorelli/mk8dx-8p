#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 Lorenzo Morelli
# Build subsdk9 + main.npdm with exlaunch inside the devkitpro/devkita64 Docker image.
# Usage: scripts/build.sh [clean]         (distributable build: logs off, crash diagnostics on)
#        MK8DX_LOG=1 scripts/build.sh      (build for Eden and "diagnostic" build: logs on)
#        VAR=value ... scripts/build.sh     (for tests only; the defaults are those of the "normal" mod)
# Steps: copies the exlaunch/ submodule (which stays untouched) into build/exlaunch/, overlays src/program/, config.mk and config.json, applies
# the src/exlaunch_patch/*.patch patches (NZCV stub, trampoline pool, svcGetInfo for SaltyNX), then runs make in the $DKP_IMAGE Docker container.
# Output: build/exlaunch/deploy/subsdk9 + main.npdm, full log in build.log. Install in Eden: scripts/deploy.sh; launch: scripts/run-eden.sh.
#
# Variables (optional, passed to gcc as -D<name>=<value>):
#   MK8DX_VIEWS        8      maximum views in the race (6 or 8)
#   MK8DX_P7_MENU3D8   1      8-player 3D previews in the selection (8 KartUnit, 8-view menu renderer); 0 = 4-view menu
#   MK8DX_P7_REC16     =MENU3D8  loader model lists with 16 records and Body/Wing ring with 9 entries
#   MK8DX_P7_FLOW8     1      original flow with N = 8 in the menu (0 only for bisections)
#   MK8DX_SEL8B        1      8-player selection on the direct 8pl page (step 5c, option B)
#   MK8DX_TEXDESC      16640  device texture descriptors (fix for the flashes in the 8-player race); 0 = game value (8492)
#   MK8DX_SPECTOFF     0      test: empty 5P/7P cell without spectator camera (fallback on kart 0)
#   MK8DX_GIFT8        1      Present page with 8 gifts (step 7f); 0 = original with 4 (bisections)
#   MK8DX_EXCDIAG      1      crash diagnostics on console: fault context in the registers of the Atmosphère report (hook nnSdk+0x90f38)
#   MK8DX_LOG          0      '[mk8dx-8p]' log lines and log-only measurements; 0 = distributable build. EDEN REQUIRES MK8DX_LOG=1 (log checks)
#   MK8DX_MODELDIAG    0      console test: svcBreak if ModelCreateHook finds a model that is not ready (DEAD0001/2)
#   MK8DX_NO7CFIX      0      test: mask 1 = without effects flag 0x1088c8, 2 = without camera sphere 0xcdd18 (step 7c)
#   MK8DX_LYT8         0      old selection layout test (step 5 A1): 6|8
#   MK8DX_P3TEST       0      old test of step 3 of step 5b
#   MK8DX_P7_EXP8INIT  0      old test of step 7 B
#   DKP_IMAGE          devkitpro/devkita64:latest  Docker image used for the build
#   DKP_NATIVE         0      1 = build directly (already inside devkitA64, e.g. CI), without Docker
set -e
HERE="$(cd "$(dirname "$0")/.." && pwd)"
SUB="$HERE/exlaunch"
# build folder: must be named "exlaunch" (the Makefile takes the target name from the folder)
EXL="$HERE/build/exlaunch"
IMAGE="${DKP_IMAGE:-devkitpro/devkita64:latest}"
[ -f "$SUB/Makefile" ] || { echo "exlaunch submodule missing: git submodule update --init" >&2; exit 1; }
# The absolute build path ends up in the binary (__FILE__ of the abort messages, debug info -> GNU build-id): the build always runs in
# /work/exlaunch. Docker: build/exlaunch mounted there. DKP_NATIVE=1 (CI, container as root): build/exlaunch is a link to /work/exlaunch.
# Same commit and same flags -> same subsdk9 locally and in CI.
if [ "${DKP_NATIVE:-0}" = "1" ]; then
    mkdir -p /work/exlaunch "$HERE/build"
    [ -L "$EXL" ] || rm -rf "$EXL"
    ln -sfn /work/exlaunch "$EXL"
fi
# build tree = original exlaunch + our files. cp -a keeps the dates (make incremental build); the sources are
# copied again from scratch on every build, so a file removed from src/ does not stay in the build. build/exlaunch/build (objects) stays.
mkdir -p "$EXL"
find "$EXL/" -mindepth 1 -maxdepth 1 ! -name build ! -name deploy -exec rm -rf {} +
(cd "$SUB" && find . -mindepth 1 -maxdepth 1 ! -name .git ! -name build ! -name deploy -exec cp -a {} "$EXL/" \;)
rm -rf "$EXL/source/program"
cp -a "$HERE/src/program" "$EXL/source/program"
# fixes to exlaunch as patches (src/exlaunch_patch/*.patch, purpose in the first line of each): if a submodule update
# changes the touched lines, patch fails and the build stops instead of using an old version of the file
for P in "$HERE"/src/exlaunch_patch/*.patch; do
    patch -d "$EXL" -p1 --forward --batch --silent --no-backup-if-mismatch < "$P" \
        || { echo "patch not applicable: ${P#$HERE/} (exlaunch updated? redo the patch)" >&2; exit 1; }
done
cp -a "$HERE/config.mk" "$EXL/config.mk"
cp -a "$HERE/config.json" "$EXL/config.json"
VERB=""; [ "$1" = "clean" ] && VERB="clean"
VIEWS="${MK8DX_VIEWS:-8}"
LYT8="${MK8DX_LYT8:-0}"
P3TEST="${MK8DX_P3TEST:-0}"
MENU3D8="${MK8DX_P7_MENU3D8:-1}"
EXP8INIT="${MK8DX_P7_EXP8INIT:-0}"
REC16="${MK8DX_P7_REC16:-$MENU3D8}"
FLAGS="-DMK8DX_VIEWS=$VIEWS -DMK8DX_LYT8=$LYT8 -DMK8DX_P3TEST=$P3TEST -DMK8DX_P7_MENU3D8=$MENU3D8 -DMK8DX_P7_EXP8INIT=$EXP8INIT \
-DMK8DX_P7_REC16=$REC16 -DMK8DX_P7_FLOW8=${MK8DX_P7_FLOW8:-1} -DMK8DX_SEL8B=${MK8DX_SEL8B:-1} -DMK8DX_TEXDESC=${MK8DX_TEXDESC:-16640} \
-DMK8DX_SPECTOFF=${MK8DX_SPECTOFF:-0} -DMK8DX_NO7CFIX=${MK8DX_NO7CFIX:-0} -DMK8DX_GIFT8=${MK8DX_GIFT8:-1} -DMK8DX_EXCDIAG=${MK8DX_EXCDIAG:-1} \
-DMK8DX_MODELDIAG=${MK8DX_MODELDIAG:-0} -DMK8DX_LOG=${MK8DX_LOG:-0}"
# flags different from the last build -> clean build (make does not see the change of the -D: e.g. hook_impl.cpp depends on MK8DX_LOG)
STAMP="$EXL/build/.mk8dx-flags"
[ -f "$STAMP" ] && [ "$(cat "$STAMP")" = "$FLAGS" ] || VERB="clean"
CMD='export DEVKITPRO=${DEVKITPRO:-/opt/devkitpro} DEVKITA64=${DEVKITA64:-/opt/devkitpro/devkitA64}
    export PATH=$DEVKITPRO/tools/bin:$DEVKITA64/bin:$PATH
    if [ -n "$VERB" ]; then make clean; fi
    touch source/program/main.cpp
    make -j"$(nproc)" V=1 C_FLAGS="$FLAGS"'
rm -f "$EXL/deploy/subsdk9"
set +e
# DKP_NATIVE=1: already inside the devkitA64 environment (e.g. GitHub Actions with the devkitpro/devkita64 container), no Docker
if [ "${DKP_NATIVE:-0}" = "1" ]; then
    (cd "$EXL" && VERB="$VERB" FLAGS="$FLAGS" bash -c "$CMD") > "$HERE/build.log" 2>&1
else
    docker run --rm -u "$(id -u):$(id -g)" -e VERB="$VERB" -e FLAGS="$FLAGS" -v "$EXL:/work/exlaunch" -w /work/exlaunch "$IMAGE" bash -c "$CMD" > "$HERE/build.log" 2>&1
fi
RC=$?
set -e
grep -E "error:|warning:|built" "$HERE/build.log" || true
if [ $RC -ne 0 ] || [ ! -f "$EXL/deploy/subsdk9" ]; then echo "build FAILED (rc=$RC): see build.log" >&2; tail -20 "$HERE/build.log" >&2; exit 1; fi
mkdir -p "$EXL/build" && printf '%s' "$FLAGS" > "$STAMP"
ls -la "$EXL/deploy/"
