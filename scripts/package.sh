#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 Lorenzo Morelli
# Packages for a real Switch (Atmosphère). Usage: scripts/package.sh            (both variants)
#                                                 VARIANTS=release scripts/package.sh   (only the distributable one, like the CI)
# Variants, same commit:
#   mk8dx-8p-release-<name>/     MK8DX_LOG=0 (no logs),   MK8DX_EXCDIAG=1   -> to distribute
#   mk8dx-8p-diagnostic-<name>/  MK8DX_LOG=1 (with logs), MK8DX_EXCDIAG=1   -> for tests
# <name> = the tag (CI tag push, or a clean tree whose HEAD is tagged, e.g. v0.2.0), otherwise the short commit hash.
# Each one: atmosphere/contents/0100152000022000/exefs/{subsdk9,main.npdm}, README.md (docs/INSTALL.md), SHA256SUMS and the zip.
# The packages of other commits/tags in dist/ are deleted.
set -e
HERE="$(cd "$(dirname "$0")/.." && pwd)"
REV="$(git -C "$HERE" rev-parse --short HEAD)$(git -C "$HERE" diff --quiet -- src scripts config.json config.mk || echo -dirty)"
NAME="$REV"
if [ "${GITHUB_REF_TYPE:-}" = tag ]; then NAME="$GITHUB_REF_NAME"                     # CI: the checkout has only one commit, no tags
elif [[ "$REV" != *-dirty ]] && T="$(git -C "$HERE" describe --tags --exact-match HEAD 2>/dev/null)"; then NAME="$T"; fi
LABEL=""; [ "$NAME" = "$REV" ] || LABEL=" $NAME"   # README: "Build: release v0.2.0, commit fece237, ..."
mkdir -p "$HERE/dist"
find "$HERE/dist" -mindepth 1 -maxdepth 1 -name 'mk8dx-8p-*' ! -name "*-$NAME" ! -name "*-$NAME.zip" -exec rm -rf {} +
pack() {   # $1 = variant, $2 = MK8DX_LOG
    env -u MK8DX_VIEWS -u MK8DX_TEXDESC -u MK8DX_GIFT8 -u MK8DX_SEL8B -u MK8DX_P7_MENU3D8 -u MK8DX_P7_REC16 -u MK8DX_P7_FLOW8 \
        -u MK8DX_SPECTOFF -u MK8DX_NO7CFIX -u MK8DX_LYT8 -u MK8DX_P3TEST -u MK8DX_P7_EXP8INIT -u MK8DX_MODELDIAG \
        MK8DX_LOG="$2" MK8DX_EXCDIAG=1 "$HERE/scripts/build.sh" >/dev/null
    local OUT="$HERE/dist/mk8dx-8p-$1-$NAME"
    rm -rf "$OUT" "$OUT.zip"; mkdir -p "$OUT/atmosphere/contents/0100152000022000/exefs"
    cp "$HERE/build/exlaunch/deploy/subsdk9" "$HERE/build/exlaunch/deploy/main.npdm" "$OUT/atmosphere/contents/0100152000022000/exefs/"
    { cat "$HERE/docs/INSTALL.md"; echo; echo "Build: $1$LABEL, commit $REV, $(date -u +%Y-%m-%dT%H:%MZ) (MK8DX_LOG=$2, MK8DX_EXCDIAG=1)."; } > "$OUT/README.md"
    (cd "$OUT" && sha256sum atmosphere/contents/0100152000022000/exefs/* > SHA256SUMS)
    if command -v python3 >/dev/null; then (cd "$OUT" && python3 -I -m zipfile -c "$OUT.zip" atmosphere README.md SHA256SUMS); fi
    printf '%-11s %s  subsdk9 %s bytes\n' "$1" "$OUT" "$(stat -c %s "$OUT/atmosphere/contents/0100152000022000/exefs/subsdk9")"
}
for v in ${VARIANTS:-release diagnostic}; do
    case "$v" in release) pack release 0 ;; diagnostic) pack diagnostic 1 ;; *) echo "unknown variant: $v" >&2; exit 1 ;; esac
done
