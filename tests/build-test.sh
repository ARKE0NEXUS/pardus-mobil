#!/bin/bash
# Static safety checks for build.sh, build-kernel.sh, qemu-dev.sh, and pardusm-tani.
# Usage: ./tests/build-test.sh
set -uo pipefail
ROOT_DIR="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
B="$ROOT_DIR/build.sh"
PASS=0; FAIL=0
assert_ok() {
    local label="$1"; shift
    if "$@"; then
        echo "  [PASS] $label"; PASS=$((PASS + 1))
    else
        echo "  [FAIL] $label"; FAIL=$((FAIL + 1))
    fi
}

echo "== build.sh"
assert_ok "bash syntax check" bash -n "$B"
assert_ok "cleanups never glob *.img over mounted ROOT_IMG in OUT" \
    bash -c '! grep -nE "rm -[a-z]*f[a-z]* .*\"\\\$OUT\"/\*\.img" "$1"' _ "$B"
assert_ok "ROOT_IMG lives directly under OUT" \
    grep -q '^ROOT_IMG="$OUT/' "$B"
assert_ok "ROOT_IMG deleted exactly twice (pre-build and post-pack)" \
    bash -c '[ "$(grep -cE "rm -[a-z]+ .*\"\\\$ROOT_IMG\"" "$1")" -eq 2 ]' _ "$B"
assert_ok "runs inside private mount namespace" \
    grep -q 'unshare --mount --propagation private' "$B"
assert_ok "checks losetup -j before resize2fs -M" \
    bash -c 'awk "/5\/6 Shrink/,/resize2fs -M/" "$1" | grep -q "losetup -j"' _ "$B"
assert_ok "runs e2fsck -fn after resize2fs -M" \
    bash -c 'grep -A2 "resize2fs -M" "$1" | grep -q "e2fsck -fn"' _ "$B"
assert_ok "generates GPL source-packages.txt manifest" \
    grep -q 'source-packages.txt' "$B"
assert_ok "generates SHA256SUMS manifest" \
    grep -q 'sha256sum -- > SHA256SUMS' "$B"
assert_ok "validates PARDUSM_KERNEL selection" \
    grep -q 'PARDUSM_KERNEL:-' "$B"
assert_ok "selects matching initrd for selected kernel" \
    grep -q 'INITRD="\$ROOTFS/boot/initrd.img-\$KVER"' "$B"
assert_ok "build-kernel.sh syntax check" \
    bash -n "$ROOT_DIR/scripts/build-kernel.sh"
assert_ok "build-kernel.sh --help lists --family and --hardening" \
    bash -c 'out=$(bash "$1" --help); grep -q -- "--family" <<< "$out" && grep -q -- "--hardening" <<< "$out"' _ "$ROOT_DIR/scripts/build-kernel.sh"
assert_ok "mainline kernel fragments present (kspp, qcom, rockchip)" \
    bash -c 'for f in kspp-hardening qcom-mainline rockchip-mainline sdm845; do [ -s "$1/config/cekirdek/$f.ek" ] || exit 1; done' _ "$ROOT_DIR"
assert_ok "qemu-dev.sh syntax check" \
    bash -n "$ROOT_DIR/scripts/qemu-dev.sh"
assert_ok "qemu-dev.sh --dry-run (qemu-amd64 phone)" \
    bash -c 'bash "$1" --dry-run --device qemu-amd64 --screen phone | grep -q "xres=720,yres=1440"' _ "$ROOT_DIR/scripts/qemu-dev.sh"
assert_ok "qemu-dev.sh --dry-run (amd64-uefi board + 9p)" \
    bash -c 'bash "$1" --dry-run --device amd64-uefi --screen board --share /tmp | grep -q "OVMF_CODE"' _ "$ROOT_DIR/scripts/qemu-dev.sh"
assert_ok "pardusm-tani --help lists --health and --mainline" \
    bash -c 'out=$(sh "$1" --help); grep -q -- "--health" <<< "$out" && grep -q -- "--mainline" <<< "$out"' _ "$ROOT_DIR/paketler/pardusm-tani/usr/bin/pardusm-tani"
assert_ok "pardusm-charge-guard and ssr-recover syntax" \
    bash -c 'sh -n "$1/paketler/pardusm-ayarlar/usr/sbin/pardusm-charge-guard" && sh -n "$1/paketler/pardusm-cihaz-sdm845/usr/lib/pardusm/ssr-recover"' _ "$ROOT_DIR"

echo "RESULT: $PASS passed, $FAIL failed"
[ "$FAIL" -eq 0 ]
