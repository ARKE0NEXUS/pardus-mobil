#!/bin/bash
# Unit tests for scripts/flash-phone.sh safety gates using a mock fastboot binary.
# Never invokes real hardware or modifies attached devices.
set -uo pipefail
ROOT_DIR="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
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

mkdir -p "$TMP/bin" "$TMP/out"
cat > "$TMP/bin/fastboot" <<'MOCK'
#!/bin/bash
SERIAL_ARG=()
if [ "${1:-}" = "-s" ]; then
    SERIAL_ARG=(-s "${2:-}")
    shift 2
fi
case "${1:-}" in
    devices) for ((i = 0; i < ${MOCK_DEVICES:-1}; i++)); do printf 'SER%s\tfastboot\n' "$i"; done ;;
    getvar)
        case "${2:-}" in
            product)    echo "product: ${MOCK_PRODUCT:-enchilada}" >&2 ;;
            unlocked)   echo "unlocked: ${MOCK_UNLOCKED:-yes}" >&2 ;;
            slot-count) [ -n "${MOCK_SLOTS:-}" ] && echo "slot-count: $MOCK_SLOTS" >&2 ;;
        esac
        echo "Finished. Total time: 0.001s" >&2 ;;
    flash)
        [ "$#" -eq 3 ] || { echo "ARG_SPLIT($#): $*" >> "$MOCK_LOG"; exit 1; }
        echo "${SERIAL_ARG[*]} $*" >> "$MOCK_LOG" ;;
    -S)
        [ "$#" -eq 5 ] || { echo "ARG_SPLIT($#): $*" >> "$MOCK_LOG"; exit 1; }
        echo "${SERIAL_ARG[*]} $*" >> "$MOCK_LOG" ;;
    *) echo "${SERIAL_ARG[*]} $*" >> "$MOCK_LOG" ;;
esac
MOCK
chmod +x "$TMP/bin/fastboot"

for m in enchilada fajita beryllium-tianma beryllium-ebbg; do echo "boot $m" > "$TMP/out/pardusm-sdm845-boot-$m.img"; done
echo "rootfs" > "$TMP/out/pardusm-sdm845-rootfs.simg"
( cd "$TMP/out" && sha256sum -- *.img *.simg > SHA256SUMS )

run_flash() {
    : > "$TMP/fb.log"
    env PATH="$TMP/bin:$PATH" MOCK_LOG="$TMP/fb.log" "$@" \
        bash "$ROOT_DIR/scripts/flash-phone.sh" --out "$TMP/out" < <(printf '%s\n' "${CONFIRM:-}") > "$TMP/output" 2>&1
    echo $? > "$TMP/rc"
}
rc_is() { [ "$(cat "$TMP/rc")" = "$1" ]; }
no_writes() { [ ! -s "$TMP/fb.log" ]; }

echo "== flash-phone.sh"
CONFIRM="" run_flash MOCK_DEVICES=0
assert_ok "aborts with 0 devices" rc_is 1
CONFIRM="" run_flash MOCK_DEVICES=2
assert_ok "aborts with 2 devices" rc_is 1
CONFIRM="" run_flash MOCK_PRODUCT=sargo
assert_ok "aborts on unsupported device" rc_is 1
CONFIRM="" run_flash MOCK_PRODUCT=fajita
assert_ok "selects OnePlus 6T boot image for fajita" grep -q "boot-fajita.img" "$TMP/output"
CONFIRM="" run_flash MOCK_UNLOCKED=no
assert_ok "aborts when bootloader is locked" rc_is 1
assert_ok "no fastboot writes when locked" no_writes

: > "$TMP/fb.log"
env PATH="$TMP/bin:$PATH" MOCK_LOG="$TMP/fb.log" MOCK_PRODUCT=enchilada \
    bash "$ROOT_DIR/scripts/flash-phone.sh" --out "$TMP/out" --model beryllium-ebbg < /dev/null > "$TMP/output" 2>&1
assert_ok "rejects mismatched --model" grep -q "does not match" "$TMP/output"
assert_ok "no writes on model mismatch" no_writes

: > "$TMP/fb.log"
env PATH="$TMP/bin:$PATH" MOCK_LOG="$TMP/fb.log" MOCK_PRODUCT=enchilada MOCK_SLOTS=2 \
    bash "$ROOT_DIR/scripts/flash-phone.sh" --out "$TMP/out" --dry-run < /dev/null > "$TMP/output" 2>&1
assert_ok "--dry-run performs zero writes" no_writes
assert_ok "--dry-run includes --set-active=a on A/B devices" grep -q "set-active=a" "$TMP/output"

CONFIRM="yes" run_flash MOCK_PRODUCT=enchilada
assert_ok "aborts when confirmation string mismatches" rc_is 1
assert_ok "no writes without model confirmation" no_writes

CONFIRM="enchilada" run_flash MOCK_PRODUCT=enchilada MOCK_SLOTS=2
assert_ok "flashes cleanly after valid confirmation" rc_is 0
assert_ok "command sequence and -s lock match expected plan" diff <(printf '%s\n' \
    "-s SER0 --set-active=a" \
    "-s SER0 flash boot $TMP/out/pardusm-sdm845-boot-enchilada.img" \
    "-s SER0 erase userdata" \
    "-s SER0 -S 100M flash userdata $TMP/out/pardusm-sdm845-rootfs.simg" \
    "-s SER0 erase dtbo" \
    "-s SER0 reboot") "$TMP/fb.log"

CONFIRM="beryllium-tianma" run_flash MOCK_PRODUCT=beryllium
assert_ok "defaults Poco F1 to beryllium-tianma" grep -q "boot-beryllium-tianma.img" "$TMP/fb.log"
assert_ok "omits --set-active on single-slot device" bash -c '! grep -q set-active "$1"' _ "$TMP/fb.log"

mkdir -p "$TMP/spaced path"
cp "$TMP/out"/* "$TMP/spaced path/"
: > "$TMP/fb.log"
env PATH="$TMP/bin:$PATH" MOCK_LOG="$TMP/fb.log" MOCK_PRODUCT=enchilada \
    bash "$ROOT_DIR/scripts/flash-phone.sh" --out "$TMP/spaced path" < <(printf 'enchilada\n') > "$TMP/output" 2>&1
echo $? > "$TMP/rc"
assert_ok "handles spaces in output directory path" rc_is 0
assert_ok "preserves spaced path without word splitting" grep -qF -- "-s SER0 flash boot $TMP/spaced path/pardusm-sdm845-boot-enchilada.img" "$TMP/fb.log"

rm -f "$TMP/spaced path/SHA256SUMS"
: > "$TMP/fb.log"
env PATH="$TMP/bin:$PATH" MOCK_LOG="$TMP/fb.log" MOCK_PRODUCT=enchilada \
    bash "$ROOT_DIR/scripts/flash-phone.sh" --out "$TMP/spaced path" < <(printf 'enchilada\n') > "$TMP/output" 2>&1
echo $? > "$TMP/rc"
assert_ok "aborts when SHA256SUMS missing" rc_is 1
assert_ok "no writes without SHA256SUMS" no_writes

echo "tamper" >> "$TMP/out/pardusm-sdm845-rootfs.simg"
CONFIRM="enchilada" run_flash MOCK_PRODUCT=enchilada
assert_ok "aborts on SHA256 mismatch" rc_is 1
assert_ok "no writes on tampered image" no_writes

echo "RESULT: $PASS passed, $FAIL failed"
[ "$FAIL" -eq 0 ]
