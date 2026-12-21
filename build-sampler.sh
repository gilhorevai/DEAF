#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Build DEAF's sampler profile (the default of ./build.sh: tools/build.py DEAF_PROFILE) and check that no synth
# renderer is linked in (tools/pigeon_profile_audit.py, from PIGEON).
set -eu
cd "$(dirname "$0")"
./build.sh "$@"
"${PYTHON:-python3}" tools/pigeon_profile_audit.py build/felucca.dis
