#!/bin/bash
# Device manifest schema validation and golden output generation tests.
# Usage: ./tests/device-test.sh
set -uo pipefail
ROOT_DIR="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
GEN="$ROOT_DIR/scripts/device_gen.py"
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT

PASS=0; FAIL=0
assert_ok() {
    local label="$1"; shift
    if "$@"; then
        echo "  [PASS] $label"; PASS=$((PASS + 1))
    else
        echo "  [FAIL] $label"; FAIL=$((FAIL + 1))
    fi
}

echo "== cihaz.yaml schema and golden output tests"
assert_ok "JSON schema is valid JSON" \
    python3 -c 'import json, sys; json.load(open(sys.argv[1], encoding="utf-8"))' "$ROOT_DIR/docs/sema/cihaz.schema.json"
assert_ok "all cihazlar/*/cihaz.yaml validate against schema" \
    python3 "$GEN" --validate-all >/dev/null

for yaml_file in "$ROOT_DIR"/cihazlar/*/cihaz.yaml; do
    dev_dir="$(dirname "$yaml_file")"
    code="$(basename "$dev_dir")"
    python3 "$GEN" --gen-conf "$yaml_file" > "$TMP/$code.conf"
    assert_ok "$code: generated conf matches cihaz.conf" bash -c '
        # shellcheck disable=SC1090
        existing=$(bash -c "source \"\$1\"; printf \"%s|%s|%s|%s|%s\" \"\$CIHAZ_ADI\" \"\${MIMARI:-arm64}\" \"\$CIKTI_TURU\" \"\$CIHAZ_PAKETLERI\" \"\${CEKIRDEK_KOMUT:-}\"" _ "$1")
        generated=$(bash -c "source \"\$1\"; printf \"%s|%s|%s|%s|%s\" \"\$CIHAZ_ADI\" \"\${MIMARI:-arm64}\" \"\$CIKTI_TURU\" \"\$CIHAZ_PAKETLERI\" \"\${CEKIRDEK_KOMUT:-}\"" _ "$2")
        [ "$existing" = "$generated" ]
    ' _ "$dev_dir/cihaz.conf" "$TMP/$code.conf"
done

python3 "$GEN" --gen-boot-table "$ROOT_DIR/cihazlar/sdm845/cihaz.yaml" > "$TMP/sdm845.conf"
norm() { awk '!/^\s*($|#([^@]|$))/{$1=$1; print}' "$1"; }
assert_ok "sdm845: generated boot table matches sdm845.conf" \
    diff -u <(norm "$ROOT_DIR/paketler/pardusm-cihaz-sdm845/usr/share/pardusm/cihazlar/sdm845.conf") <(norm "$TMP/sdm845.conf")

assert_ok "qemu: generates phoc config (720x1440 scale=2)" \
    bash -c 'python3 "$1" --gen-phoc "$2" | grep -q "mode = 720x1440"' _ "$GEN" "$ROOT_DIR/cihazlar/qemu/cihaz.yaml"
assert_ok "summary table lists sdm845, sm7225, and amd64-uefi" \
    bash -c 'out=$(python3 "$1" --gen-summary); grep -q "sdm845" <<< "$out" && grep -q "sm7225" <<< "$out" && grep -q "amd64-uefi" <<< "$out"' _ "$GEN"
assert_ok "sdm845: generates udev rules (charge guard + ssr)" \
    bash -c 'out=$(python3 "$1" --gen-udev "$2"); grep -q "pardusm-charge-guard" <<< "$out" && grep -q "pardusm-ssr-recover" <<< "$out"' _ "$GEN" "$ROOT_DIR/cihazlar/sdm845/cihaz.yaml"
assert_ok "sm7225: generates UCM2 audio routing (VoiceCall)" \
    bash -c 'out=$(python3 "$1" --gen-ucm2 "$2"); grep -q "SectionUseCase.\"VoiceCall\"" <<< "$out"' _ "$GEN" "$ROOT_DIR/cihazlar/sm7225/cihaz.yaml"
assert_ok "sdm845: generates thermal/s2idle profile" \
    bash -c 'out=$(python3 "$1" --gen-thermal "$2"); grep -q "sleep_mode=s2idle" <<< "$out"' _ "$GEN" "$ROOT_DIR/cihazlar/sdm845/cihaz.yaml"
assert_ok "sdm845: generates valid JSON capability matrix" \
    bash -c 'python3 "$1" --gen-capabilities "$2" | python3 -c "import json,sys; d=json.load(sys.stdin); assert d[\"id\"]==\"sdm845\" and \"freedreno\" in str(d)"' _ "$GEN" "$ROOT_DIR/cihazlar/sdm845/cihaz.yaml"

cat > "$TMP/missing.yaml" <<'EOF'
sema_surumu: 1
ad: "Incomplete"
EOF
assert_ok "rejects manifest missing required fields" \
    bash -c '! python3 "$1" --validate "$2" >/dev/null 2>&1' _ "$GEN" "$TMP/missing.yaml"

sed 's/^mimari: arm64$/mimari: mips/' "$ROOT_DIR/cihazlar/qemu/cihaz.yaml" > "$TMP/bad-arch.yaml"
assert_ok "rejects unsupported architecture" \
    bash -c '! python3 "$1" --validate "$2" >/dev/null 2>&1' _ "$GEN" "$TMP/bad-arch.yaml"

sed 's/^sema_surumu: 1$/sema_surumu: 2/' "$ROOT_DIR/cihazlar/qemu/cihaz.yaml" > "$TMP/bad-ver.yaml"
assert_ok "rejects unsupported schema version" \
    bash -c '! python3 "$1" --validate "$2" >/dev/null 2>&1' _ "$GEN" "$TMP/bad-ver.yaml"

echo "RESULT: $PASS passed, $FAIL failed"
[ "$FAIL" -eq 0 ]
