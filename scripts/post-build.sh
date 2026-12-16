#!/bin/bash
# Post-build verification sequence for QEMU images:
#   1. qemu-screenshots.sh   Single-boot UI screenshots + serial telemetry log
#   2. qemu-test.sh          Evaluate serial boot telemetry against baseline checks
#   3. qemu-board.sh         Verify adaptive landscape smart-board layout (1920x1080)
#   4. check-locale.sh       Verify Turkish locale, keyboards, and .mo catalogs
# Usage: sudo ./scripts/post-build.sh [--headless]
set -uo pipefail
ROOT_DIR="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
DEVICE="${PARDUSM_DEVICE:-${PARDUSM_CIHAZ:-qemu}}"
OUT="${PARDUSM_OUT:-${PARDUSM_CIKTI:-/srv/pardusm/cikti}}/$DEVICE"
IMG="$OUT/pardusm-$DEVICE-rootfs.img"
[ "$(id -u)" -eq 0 ] || { echo "Root privileges required: sudo $0" >&2; exit 1; }
[ -f "$IMG" ] || { echo "Image not found: $IMG" >&2; exit 1; }

STATUS=0
run_step() {
    local name="$1"; shift
    echo "################ $name"
    if "$@" 2>&1 | tee "$OUT/check-$name.log"; then
        echo ">> PASS: $name"
    else
        echo ">> FAIL: $name (log: $OUT/check-$name.log)"; STATUS=1
    fi
}

if [ "${1:-}" = "--headless" ] || [ "${1:-}" = "--ekransiz" ]; then
    run_step qemu-test bash "$ROOT_DIR/scripts/qemu-test.sh"
else
    run_step screenshots bash "$ROOT_DIR/scripts/qemu-screenshots.sh"
    run_step qemu-test bash "$ROOT_DIR/scripts/qemu-test.sh" --evaluate "$OUT/test-seri.log"
    run_step board bash "$ROOT_DIR/scripts/qemu-board.sh"
fi
run_step locale bash "$ROOT_DIR/scripts/check-locale.sh" "$IMG"

if [ -n "${SUDO_UID:-}" ]; then
    chown -R "$SUDO_UID:$SUDO_GID" "$ROOT_DIR/tanitim/ekranlar" \
        "$OUT/ekran-ara" 2>/dev/null || true
    chown "$SUDO_UID:$SUDO_GID" "$OUT"/*.log "$OUT/parola-test.txt" 2>/dev/null || true
fi
exit $STATUS
