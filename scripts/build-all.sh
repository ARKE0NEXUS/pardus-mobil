#!/bin/bash
# End-to-end build pipeline: unit tests -> external packages -> internal packages -> image -> QEMU boot test.
# Usage: ./scripts/build-all.sh [device]   (default: qemu)
set -euo pipefail
ROOT_DIR="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
DEVICE="${1:-qemu}"
[ -f "$ROOT_DIR/cihazlar/$DEVICE/cihaz.conf" ] || { echo "ERROR: unknown device: $DEVICE" >&2; exit 1; }

step() { printf '\n\033[1;36m######## %s\033[0m\n' "$*"; }
START_TS=$(date +%s)

step "1/5 Fast unit and static tests"
bash "$ROOT_DIR/tests/run-all.sh"

step "2/5 External dependencies in local repo"
if [ ! -f /srv/pardusm/depo/www/pardusm-depo.gpg ]; then bash "$ROOT_DIR/scripts/init-repo.sh"; fi
bash "$ROOT_DIR/scripts/fetch-external-pkgs.sh"

step "3/5 Pardus Mobil packages"
bash "$ROOT_DIR/scripts/build-packages.sh"

step "4/5 System image ($DEVICE)"
sudo "$ROOT_DIR/build.sh" "$DEVICE"

if [ "$DEVICE" = "qemu" ] || [ "$DEVICE" = "qemu-amd64" ]; then
    step "5/5 QEMU boot verification"
    PARDUSM_DEVICE="$DEVICE" bash "$ROOT_DIR/scripts/qemu-test.sh"
else
    step "5/5 Boot verification: no automated runner for $DEVICE (test on hardware)"
fi

ELAPSED=$(( $(date +%s) - START_TS ))
printf '\nCompleted: %s (%d min %d sec)\n' "$DEVICE" $((ELAPSED / 60)) $((ELAPSED % 60))
