#!/bin/bash
# Derlenen imajı QEMU'da telefon/tablet boyutunda çalıştırır (arm64 ya da x86_64 KVM).
# Kullanım: [PARDUSM_CIHAZ=qemu|qemu-amd64] ./scripts/qemu-calistir.sh [--konsol]
set -euo pipefail
CIHAZ="${PARDUSM_CIHAZ:-qemu}"
CIKTI="${PARDUSM_CIKTI:-/srv/pardusm/cikti}/$CIHAZ"
IMAJ="$CIKTI/pardusm-$CIHAZ-rootfs.img"
[ -f "$IMAJ" ] || { echo "İmaj yok: $IMAJ  (önce: sudo ./build.sh $CIHAZ)"; exit 1; }

# İlk açılışta kök dosya sistemi bu boyuta genişler
[ "$(stat -c %s "$IMAJ")" -ge $((8*1024*1024*1024)) ] || truncate -s 8G "$IMAJ"

HIZLANDIRMA=(-cpu max)
if [ "$CIHAZ" = qemu-amd64 ]; then
    QEMU_BIN=qemu-system-x86_64
    MAKINE=(-M q35)
    [ "$(uname -m)" = "x86_64" ] && [ -w /dev/kvm ] && HIZLANDIRMA=(-enable-kvm -cpu host)
else
    QEMU_BIN=qemu-system-aarch64
    MAKINE=(-M virt)
    [ "$(uname -m)" = "aarch64" ] && [ -w /dev/kvm ] && HIZLANDIRMA=(-enable-kvm -cpu host)
fi

# Virgüller QEMU seçenek sözdizimi (dizi ayırıcı değil)
# shellcheck disable=SC2054
EKRAN=(-device virtio-gpu-pci,xres=720,yres=1440 -display gtk,zoom-to-fit=on -serial mon:stdio)
[ "${1:-}" = "--konsol" ] && EKRAN=(-nographic)

exec "$QEMU_BIN" \
    "${MAKINE[@]}" "${HIZLANDIRMA[@]}" -smp 4 -m "${PARDUSM_RAM:-2048}" \
    -kernel "$CIKTI/vmlinuz" -initrd "$CIKTI/initrd.img" \
    -append "$(cat "$CIKTI/cmdline.txt")" \
    -drive if=virtio,format=raw,file="$IMAJ" \
    -netdev user,id=ag0 -device virtio-net-pci,netdev=ag0 \
    -device qemu-xhci -device usb-kbd -device usb-tablet \
    "${EKRAN[@]}"
