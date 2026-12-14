#!/bin/bash
# Derlenen imajı QEMU'da telefon ekranı boyutunda çalıştırır (WSL'de WSLg penceresi açılır).
# Kullanım: ./scripts/qemu-calistir.sh [--konsol]
set -euo pipefail
CIKTI="${PARDUSM_CIKTI:-/srv/pardusm/cikti}/qemu"
IMAJ="$CIKTI/pardusm-qemu-rootfs.img"
[ -f "$IMAJ" ] || { echo "İmaj yok: $IMAJ  (önce: sudo ./build.sh qemu)"; exit 1; }

# İlk açılışta kök dosya sistemi bu boyuta genişler
[ "$(stat -c %s "$IMAJ")" -ge $((8*1024*1024*1024)) ] || truncate -s 8G "$IMAJ"

HIZLANDIRMA=(-cpu max)
[ "$(uname -m)" = "aarch64" ] && [ -w /dev/kvm ] && HIZLANDIRMA=(-enable-kvm -cpu host)

# Virgüller QEMU seçenek sözdizimi (dizi ayırıcı değil)
# shellcheck disable=SC2054
EKRAN=(-device virtio-gpu-pci,xres=720,yres=1440 -display gtk,zoom-to-fit=on -serial mon:stdio)
[ "${1:-}" = "--konsol" ] && EKRAN=(-nographic)

exec qemu-system-aarch64 \
    -M virt "${HIZLANDIRMA[@]}" -smp 4 -m "${PARDUSM_RAM:-2048}" \
    -kernel "$CIKTI/vmlinuz" -initrd "$CIKTI/initrd.img" \
    -append "$(cat "$CIKTI/cmdline.txt")" \
    -drive if=virtio,format=raw,file="$IMAJ" \
    -netdev user,id=ag0 -device virtio-net-pci,netdev=ag0 \
    -device qemu-xhci -device usb-kbd -device usb-tablet \
    "${EKRAN[@]}"
