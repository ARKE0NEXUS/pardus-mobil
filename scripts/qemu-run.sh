#!/bin/bash
# Boots a built Pardus Mobil QEMU image in phone dimensions (arm64 or x86_64 KVM).
# Usage: [PARDUSM_DEVICE=qemu|qemu-amd64] ./scripts/qemu-run.sh [--console]
set -euo pipefail
DEVICE="${PARDUSM_DEVICE:-${PARDUSM_CIHAZ:-qemu}}"
OUT_DIR="${PARDUSM_OUT:-${PARDUSM_CIKTI:-/srv/pardusm/cikti}}/$DEVICE"
IMG="$OUT_DIR/pardusm-$DEVICE-rootfs.img"
[ -f "$IMG" ] || { echo "Image not found: $IMG (run: sudo ./build.sh $DEVICE)" >&2; exit 1; }

# Ensure enough image size for first-boot partition expansion
[ "$(stat -c %s "$IMG")" -ge $((8 * 1024 * 1024 * 1024)) ] || truncate -s 8G "$IMG"

ACCEL=(-cpu max)
if [ "$DEVICE" = qemu-amd64 ]; then
    QEMU_BIN=qemu-system-x86_64
    MACHINE=(-M q35)
    [ "$(uname -m)" = "x86_64" ] && [ -w /dev/kvm ] && ACCEL=(-enable-kvm -cpu host)
else
    QEMU_BIN=qemu-system-aarch64
    MACHINE=(-M virt)
    [ "$(uname -m)" = "aarch64" ] && [ -w /dev/kvm ] && ACCEL=(-enable-kvm -cpu host)
fi

# shellcheck disable=SC2054
DISPLAY_ARGS=(-device virtio-gpu-pci,xres=720,yres=1440 -display gtk,zoom-to-fit=on -serial mon:stdio)
if [ "${1:-}" = "--console" ] || [ "${1:-}" = "--konsol" ]; then
    DISPLAY_ARGS=(-nographic)
fi

exec "$QEMU_BIN" \
    "${MACHINE[@]}" "${ACCEL[@]}" -smp 4 -m "${PARDUSM_RAM:-2048}" \
    -kernel "$OUT_DIR/vmlinuz" -initrd "$OUT_DIR/initrd.img" \
    -append "$(cat "$OUT_DIR/cmdline.txt")" \
    -drive "if=virtio,format=raw,file=$IMG" \
    -netdev user,id=net0 -device virtio-net-pci,netdev=net0 \
    -device qemu-xhci -device usb-kbd -device usb-tablet \
    "${DISPLAY_ARGS[@]}"
