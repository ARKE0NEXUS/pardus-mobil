#!/bin/bash
# build.sh için durağan (imaj derlemeden) denetimler.
# Kullanım: ./tests/build-test.sh
set -uo pipefail
KOK="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
B="$KOK/build.sh"
GECTI=0; KALDI=0
dogrula() { local ad="$1"; shift
    if "$@"; then echo "  [GEÇTİ] $ad"; GECTI=$((GECTI+1)); else echo "  [KALDI] $ad"; KALDI=$((KALDI+1)); fi; }

echo "== build.sh"
dogrula "bash söz dizimi" bash -n "$B"
# Kök imaj $CIKTI içinde ve 4. adımda bağlı: çıktı dizininde geniş "*.img"
# deseniyle silme onu da siler (2026-12-14 qemu derlemesi bu yüzden kaldı).
dogrula "çıktı temizliği bağlı kök imajı silmiyor" bash -c '! grep -nE "rm -[a-z]*f[a-z]* .*\"\\\$CIKTI\"/\*\.img" "$1"' _ "$B"
dogrula "kök imaj çıktı dizininde (varsayım değişirse bu testi gözden geçir)" \
    grep -q '^KOK_IMAJ="$CIKTI/' "$B"
dogrula "kök imaj yalnızca derleme başında ve simg üretildikten sonra siliniyor" \
    bash -c '[ "$(grep -cE "rm -[a-z]+ .*\"\\\$KOK_IMAJ\"" "$1")" -eq 2 ]' _ "$B"
# 2026-12-14: polkitd bağlamayı kendi namespace'ine kopyaladı, resize2fs imajı bozdu
dogrula "derleme özel mount namespace'te çalışıyor" grep -q 'unshare --mount --propagation private' "$B"
dogrula "küçültmeden önce imajın hiçbir yerde bağlı olmadığı denetleniyor" \
    bash -c 'awk "/5\/6 ext4/,/resize2fs -M/" "$1" | grep -q "losetup -j"' _ "$B"
dogrula "küçültmeden sonra e2fsck -fn doğrulaması" \
    bash -c 'grep -A2 "resize2fs -M" "$1" | grep -q "e2fsck -fn"' _ "$B"
dogrula "GPL kaynak paket listesi üretiliyor" grep -q 'kaynak-paketler.txt' "$B"
dogrula "SHA256SUMS üretiliyor" grep -q 'sha256sum -- > SHA256SUMS' "$B"
dogrula "PARDUSM_CEKIRDEK seçimi doğrulamalı" grep -q 'PARDUSM_CEKIRDEK:-varsayilan' "$B"
dogrula "Pardus Mobil çekirdeği eşleşen initrd ile seçiliyor" grep -q 'INITRD="\$ROOTFS/boot/initrd.img-\$KVER"' "$B"
dogrula "cekirdek-derle.sh bash söz dizimi" bash -n "$KOK/scripts/cekirdek-derle.sh"
dogrula "cekirdek-derle.sh --yardim ve --aile desteği" bash -c 'bash "$1" --yardim | grep -q -- "--aile"' _ "$KOK/scripts/cekirdek-derle.sh"
dogrula "qemu-gelistir.sh bash söz dizimi" bash -n "$KOK/scripts/qemu-gelistir.sh"
dogrula "qemu-gelistir.sh --deneme (qemu-amd64 telefon)" bash -c 'bash "$1" --deneme --cihaz qemu-amd64 --ekran telefon | grep -q "xres=720,yres=1440"' _ "$KOK/scripts/qemu-gelistir.sh"
dogrula "qemu-gelistir.sh --deneme (amd64-uefi tahta + 9p)" bash -c 'bash "$1" --deneme --cihaz amd64-uefi --ekran tahta --paylas /tmp | grep -q "OVMF_CODE"' _ "$KOK/scripts/qemu-gelistir.sh"
dogrula "pardusm-tani --yardim ve --saglik desteği" bash -c 'sh "$1" --yardim | grep -q -- "--saglik"' _ "$KOK/paketler/pardusm-tani/usr/bin/pardusm-tani"

echo "SONUÇ: $GECTI geçti, $KALDI kaldı"
[ "$KALDI" -eq 0 ]
