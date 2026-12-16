#!/bin/bash
# Unit tests for pardusm-uefi-guncelle (systemd-boot kernel + fallback backup).
# Usage: ./tests/uefi-test.sh
set -uo pipefail
ROOT_DIR="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
TOOL="$ROOT_DIR/paketler/pardusm-cihaz-amd64-uefi/usr/sbin/pardusm-uefi-guncelle"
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

echo "== pardusm-uefi-guncelle"
assert_ok "POSIX sh syntax check" sh -n "$TOOL"

mkdir -p "$TMP/boot" "$TMP/efi/loader/entries"
printf 'kernel-1' > "$TMP/boot/vmlinuz-6.12.1-amd64"
printf 'initrd-1' > "$TMP/boot/initrd.img-6.12.1-amd64"
printf 'kernel-2' > "$TMP/boot/vmlinuz-6.12.2-amd64"
printf 'initrd-2' > "$TMP/boot/initrd.img-6.12.2-amd64"
cat > "$TMP/efi/loader/entries/pardusm.conf" <<'EOF'
title   Pardus Mobil (6.12.1-amd64)
linux   /pardusm/vmlinuz
initrd  /pardusm/initrd.img
options root=LABEL=pardusm-root rw quiet
EOF

assert_ok "initial ESP sync succeeds" \
    bash -c 'env PARDUSM_EFI="$1/efi" PARDUSM_BOOT="$1/boot" PARDUSM_KVER="6.12.1-amd64" sh "$2" >/dev/null' _ "$TMP" "$TOOL"
assert_ok "vmlinuz copied to ESP" bash -c '[ "$(cat "$1")" = "kernel-1" ]' _ "$TMP/efi/pardusm/vmlinuz"
assert_ok "initrd.img copied to ESP" bash -c '[ "$(cat "$1")" = "initrd-1" ]' _ "$TMP/efi/pardusm/initrd.img"
assert_ok "no .onceki fallback created on first run" [ ! -f "$TMP/efi/pardusm/vmlinuz.onceki" ]

assert_ok "second kernel update succeeds" \
    bash -c 'env PARDUSM_EFI="$1/efi" PARDUSM_BOOT="$1/boot" PARDUSM_KVER="6.12.2-amd64" sh "$2" >/dev/null' _ "$TMP" "$TOOL"
assert_ok "active vmlinuz updated to kernel-2" bash -c '[ "$(cat "$1")" = "kernel-2" ]' _ "$TMP/efi/pardusm/vmlinuz"
assert_ok "previous vmlinuz preserved in .onceki" bash -c '[ "$(cat "$1")" = "kernel-1" ]' _ "$TMP/efi/pardusm/vmlinuz.onceki"
assert_ok "previous initrd preserved in .onceki" bash -c '[ "$(cat "$1")" = "initrd-1" ]' _ "$TMP/efi/pardusm/initrd.img.onceki"
assert_ok "fallback boot entry generated" [ -f "$TMP/efi/loader/entries/pardusm-onceki.conf" ]
assert_ok "fallback boot entry points to .onceki" \
    bash -c 'grep -q "^linux   /pardusm/vmlinuz.onceki$" "$1" && grep -q "^initrd  /pardusm/initrd.img.onceki$" "$1"' _ "$TMP/efi/loader/entries/pardusm-onceki.conf"
assert_ok "no leftover .new staging files" [ ! -e "$TMP/efi/pardusm/vmlinuz.new" ]
assert_ok "fails on missing kernel" \
    bash -c '! env PARDUSM_EFI="$1/efi" PARDUSM_BOOT="$1/boot" PARDUSM_KVER="9.9.9-missing" sh "$2" >/dev/null 2>&1' _ "$TMP" "$TOOL"

mkdir -p "$TMP/bin"
cat > "$TMP/bin/linux-version" <<'LV'
#!/bin/sh
case "$1" in
    list) echo "6.8.0-100-azure" ;;
    sort) cat ;;
    compare) exit 1 ;;
esac
LV
chmod +x "$TMP/bin/linux-version"
assert_ok "host linux-version does not block override PARDUSM_BOOT runs" \
    bash -c 'env PATH="$1/bin:$PATH" PARDUSM_EFI="$1/efi" PARDUSM_BOOT="$1/boot" PARDUSM_KVER="6.12.2-amd64" sh "$2" >/dev/null' _ "$TMP" "$TOOL"

echo "RESULT: $PASS passed, $FAIL failed"
[ "$FAIL" -eq 0 ]
