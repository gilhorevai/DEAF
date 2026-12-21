#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# DEAF: host tests of the chord core (firmware/src/deaf_*.c: CoralFlower's chord model and theory, the strum timing,
# the auto-bass, the CHORD track's step encoding). Pure C99, no build/ outputs needed. Run from the repo root:
#   sh tests/run_deaf_chord_tests.sh
#   CC="python -m ziglang cc" sh tests/run_deaf_chord_tests.sh      (a PC without a C compiler: pip install ziglang)
# tests/run_tests.sh runs it too. SANITIZE=0 skips the UBSan pass.
set -e
cd "$(dirname "$0")/.."
OUT=build/host/deaf
mkdir -p "$OUT"
DCC="${CC:-cc}"
EXE=
case "$(uname -s 2>/dev/null)" in MINGW*|MSYS*|CYGWIN*) EXE=.exe ;; esac
FLAGS="-std=c99 -O1 -Wall -Wextra -Werror -Ifirmware/src"
S=firmware/src
fail=0

suite() {   # suite <flags> <tag>
    for t in "theory:$S/deaf_theory.c" \
             "chord:$S/deaf_chord.c $S/deaf_theory.c" \
             "strum:$S/deaf_strum.c" \
             "bass:$S/deaf_bass.c $S/deaf_chord.c $S/deaf_theory.c" \
             "chordstep:$S/deaf_chordstep.c $S/deaf_chord.c $S/deaf_theory.c" \
             "shell:$S/deaf_chordstep.c $S/deaf_chord.c $S/deaf_theory.c"; do
        name=${t%%:*}
        srcs=${t#*:}
        bin="$OUT/deaf_${name}_test$2$EXE"
        echo "== DEAF $name$2"
        # shellcheck disable=SC2086
        if $DCC $FLAGS $1 -o "$bin" tests/deaf_${name}_test.c $srcs; then
            "$bin" || fail=1
        else
            fail=1
        fi
    done
}

suite "" ""
UB="-fsanitize=undefined -fno-sanitize-recover=all"
if [ "${SANITIZE:-1}" != 0 ] && printf 'int main(void){return 0;}\n' > "$OUT/ub_probe.c" &&
    $DCC $UB -o "$OUT/ub_probe$EXE" "$OUT/ub_probe.c" 2>/dev/null && "$OUT/ub_probe$EXE"; then
    suite "$UB" "_ubsan"
else
    echo "== skip DEAF UBSan pass"
fi

[ $fail -eq 0 ] && echo "DEAF CHORD TESTS PASSED" || { echo "DEAF CHORD TESTS FAILED"; exit 1; }
