#!/bin/bash
# pardusm-uefi-guncelle (systemd-boot çekirdek ve geri dönüş girdisi) birim testleri.
# Kullanım: ./tests/uefi-test.sh
set -uo pipefail
KOK="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
ARAC="$KOK/paketler/pardusm-cihaz-amd64-uefi/usr/sbin/pardusm-uefi-guncelle"
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT

GECTI=0; KALDI=0
dogrula() { local ad="$1"; shift
    if "$@"; then echo "  [GEÇTİ] $ad"; GECTI=$((GECTI+1)); else echo "  [KALDI] $ad"; KALDI=$((KALDI+1)); fi; }

echo "== pardusm-uefi-guncelle"
dogrula "sh söz dizimi" sh -n "$ARAC"

mkdir -p "$T/boot" "$T/efi/loader/entries"
printf 'cekirdek-1' > "$T/boot/vmlinuz-6.12.1-amd64"
printf 'initrd-1'   > "$T/boot/initrd.img-6.12.1-amd64"
printf 'cekirdek-2' > "$T/boot/vmlinuz-6.12.2-amd64"
printf 'initrd-2'   > "$T/boot/initrd.img-6.12.2-amd64"
cat > "$T/efi/loader/entries/pardusm.conf" <<'EOF'
title   Pardus Mobil (6.12.1-amd64)
linux   /pardusm/vmlinuz
initrd  /pardusm/initrd.img
options root=LABEL=pardusm-root rw quiet
EOF

dogrula "ilk güncelleme başarılı" \
    bash -c 'env PARDUSM_EFI="$1/efi" PARDUSM_BOOT="$1/boot" PARDUSM_KVER="6.12.1-amd64" sh "$2" >/dev/null' _ "$T" "$ARAC"
dogrula "vmlinuz kopyalandı" bash -c '[ "$(cat "$1")" = "cekirdek-1" ]' _ "$T/efi/pardusm/vmlinuz"
dogrula "initrd.img kopyalandı" bash -c '[ "$(cat "$1")" = "initrd-1" ]' _ "$T/efi/pardusm/initrd.img"
dogrula "ilk kurulumda .onceki yok" [ ! -f "$T/efi/pardusm/vmlinuz.onceki" ]

dogrula "ikinci güncelleme başarılı" \
    bash -c 'env PARDUSM_EFI="$1/efi" PARDUSM_BOOT="$1/boot" PARDUSM_KVER="6.12.2-amd64" sh "$2" >/dev/null' _ "$T" "$ARAC"
dogrula "yeni vmlinuz aktif" bash -c '[ "$(cat "$1")" = "cekirdek-2" ]' _ "$T/efi/pardusm/vmlinuz"
dogrula "önceki vmlinuz yedeklendi" bash -c '[ "$(cat "$1")" = "cekirdek-1" ]' _ "$T/efi/pardusm/vmlinuz.onceki"
dogrula "önceki initrd yedeklendi" bash -c '[ "$(cat "$1")" = "initrd-1" ]' _ "$T/efi/pardusm/initrd.img.onceki"
dogrula "geri dönüş girdisi oluşturuldu" [ -f "$T/efi/loader/entries/pardusm-onceki.conf" ]
dogrula "geri dönüş girdisi .onceki'ye bakıyor" \
    bash -c 'grep -q "^linux   /pardusm/vmlinuz.onceki$" "$1" && grep -q "^initrd  /pardusm/initrd.img.onceki$" "$1"' _ "$T/efi/loader/entries/pardusm-onceki.conf"
dogrula "geçici .yeni dosyası kalmadı" [ ! -e "$T/efi/pardusm/vmlinuz.yeni" ]
dogrula "eksik çekirdekte hata verir" \
    bash -c '! env PARDUSM_EFI="$1/efi" PARDUSM_BOOT="$1/boot" PARDUSM_KVER="9.9.9-yok" sh "$2" >/dev/null 2>&1' _ "$T" "$ARAC"

# Ana sistemde başka çekirdek kuruluysa (ör. CI runner linux-version) test etkilenmemeli
mkdir -p "$T/bin"
cat > "$T/bin/linux-version" <<'LV'
#!/bin/sh
case "$1" in
    list) echo "6.8.0-100-azure" ;;
    sort) cat ;;
    compare) exit 1 ;;
esac
LV
chmod +x "$T/bin/linux-version"
dogrula "sistemdeki linux-version PARDUSM_BOOT varken engellemez" \
    bash -c 'env PATH="$1/bin:$PATH" PARDUSM_EFI="$1/efi" PARDUSM_BOOT="$1/boot" PARDUSM_KVER="6.12.2-amd64" sh "$2" >/dev/null' _ "$T" "$ARAC"

echo "SONUÇ: $GECTI geçti, $KALDI kaldı"
[ "$KALDI" -eq 0 ]
