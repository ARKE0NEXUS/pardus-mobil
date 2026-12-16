#!/bin/bash
# Runs all fast unit, packaging, i18n, and static analysis checks (no image build required).
# Image boot tests live in ./scripts/qemu-test.sh and ./scripts/qemu-uefi-test.sh.
set -uo pipefail
ROOT_DIR="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
RESULT=0

for test_script in "$ROOT_DIR"/tests/*-test.sh; do
    echo "################ $(basename "$test_script")"
    if bash "$test_script"; then
        echo ">> PASS: $(basename "$test_script")"
    else
        echo ">> FAIL: $(basename "$test_script")"
        RESULT=1
    fi
done

echo "################ syntax / shellcheck"
if command -v shellcheck >/dev/null; then
    mapfile -t EXTRA_SCRIPTS < <(grep -rlE '^#!/bin/(ba)?sh' "$ROOT_DIR/paketler" "$ROOT_DIR/uygulamalar"/*/veri 2>/dev/null || true)
    shellcheck -S warning -x "$ROOT_DIR"/build.sh "$ROOT_DIR"/hooks/*.sh "$ROOT_DIR"/scripts/*.sh "$ROOT_DIR"/tests/*.sh "${EXTRA_SCRIPTS[@]}" \
        && echo ">> PASS: shellcheck" \
        || { echo ">> FAIL: shellcheck"; RESULT=1; }
else
    echo ">> SKIP: shellcheck not installed"
fi

echo "################ python syntax (AST)"
PY_FILES=("$ROOT_DIR"/scripts/*.py "$ROOT_DIR"/tanitim/*.py)
while read -r f; do
    [ -n "$f" ] && PY_FILES+=("$f")
done < <(grep -rl '^#!/usr/bin/python3' "$ROOT_DIR/paketler" 2>/dev/null || true)

if python3 -c 'import ast, sys
for path in sys.argv[1:]:
    with open(path, encoding="utf-8") as fh:
        ast.parse(fh.read(), path)' "${PY_FILES[@]}"; then
    echo ">> PASS: python (${#PY_FILES[@]} files)"
else
    echo ">> FAIL: python"
    RESULT=1
fi

exit "$RESULT"
