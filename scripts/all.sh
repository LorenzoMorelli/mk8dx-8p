#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 Lorenzo Morelli
# Build + deploy in one command. Usage: scripts/all.sh [run]
set -e
HERE="$(cd "$(dirname "$0")/.." && pwd)"
"$HERE/scripts/build.sh"
"$HERE/scripts/deploy.sh"
[ "$1" = "run" ] && "$HERE/scripts/run-eden.sh"
exit 0
