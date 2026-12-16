#!/bin/bash
# Unit tests for pardusm-merkez-yardimci validation helpers (PIN and LUKS passphrase).
# Extracts function definitions without mutating host configuration.
set -uo pipefail
ROOT_DIR="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
HELPER="$ROOT_DIR/uygulamalar/pardusm-merkez/veri/pardusm-merkez-yardimci"
PASS=0; FAIL=0
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT

sed -n '1,/^case "${1:-}" in$/p' "$HELPER" | sed '$d' > "$WORK/funcs.sh"

expect_rc() {
    local expected="$1" func="$2" val="$3" label="$4" rc
    sh -c ". '$WORK/funcs.sh'; $func \"\$1\"" _ "$val"
    rc=$?
    [ "$rc" -ne 0 ] && rc=1
    if [ "$rc" = "$expected" ]; then
        echo "  [PASS] $label"; PASS=$((PASS + 1))
    else
        echo "  [FAIL] $label (got $rc, expected $expected)"; FAIL=$((FAIL + 1))
    fi
}

echo "== validate_pin"
expect_rc 0 validate_pin 482913 "accepts 6-digit PIN"
expect_rc 0 validate_pin 120982041 "accepts 9-digit PIN"
expect_rc 1 validate_pin 48291 "rejects 5-digit PIN"
expect_rc 1 validate_pin 1234567890123 "rejects 13-digit PIN"
expect_rc 1 validate_pin 147147 "rejects factory default PIN"
expect_rc 1 validate_pin 123456 "rejects sequential PIN"
expect_rc 1 validate_pin 000000 "rejects repeated single-digit PIN"
expect_rc 1 validate_pin 12a456 "rejects non-numeric PIN"
expect_rc 1 validate_pin "" "rejects empty PIN"

echo "== validate_disk_passphrase"
expect_rc 0 validate_disk_passphrase 482913 "accepts numeric passphrase"
expect_rc 0 validate_disk_passphrase 'Kale-2026!' "accepts ASCII letters/digits/punctuation"
expect_rc 1 validate_disk_passphrase 12345 "rejects < 6 chars"
expect_rc 1 validate_disk_passphrase 147147 "rejects factory default passphrase"
expect_rc 1 validate_disk_passphrase 'şifre123' "rejects non-ASCII characters (unl0kr us keymap)"
expect_rc 1 validate_disk_passphrase 'two words' "rejects whitespace"

echo "RESULT: $PASS passed, $FAIL failed"
[ "$FAIL" -eq 0 ]
