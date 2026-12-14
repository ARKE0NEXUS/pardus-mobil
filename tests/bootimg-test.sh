#!/bin/bash
# pardusm-bootimg testleri: sahte çekirdek/initrd/DTB ile gerçek boot.img üretir,
# unpack_bootimg ile açıp başlık değerlerini Mobian sdm845 değerleriyle karşılaştırır.
# Kullanım: ./tests/bootimg-test.sh      (gerekli: mkbootimg paketi)
set -uo pipefail
KOK="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
BETIK="$KOK/paketler/pardusm-cihaz-sdm845/usr/sbin/pardusm-bootimg"
command -v mkbootimg >/dev/null && command -v unpack_bootimg >/dev/null \
    || { echo "mkbootimg/unpack_bootimg yok: sudo apt install mkbootimg"; exit 1; }

T=$(mktemp -d); trap 'rm -rf "$T"' EXIT

# Ubuntu 24.04'ün mkbootimg paketi bozuk: "No module named 'gki'". Bu modül sadece
# GKI (v4) imzalaması için kullanılır; biz v0 başlık ürettiğimiz için boş yer tutucu yeter.
if ! python3 -c 'import sys; sys.path.insert(0, "/usr/lib/python3/dist-packages"); import gki' 2>/dev/null \
   && ! mkbootimg --help >/dev/null 2>&1; then
    mkdir -p "$T/py/gki"
    : > "$T/py/gki/__init__.py"
    printf 'def generate_gki_certificate(*a, **k):\n    raise RuntimeError("GKI desteklenmiyor")\n' \
        > "$T/py/gki/generate_gki_certificate.py"
    export PYTHONPATH="$T/py${PYTHONPATH:+:$PYTHONPATH}"
    echo "(not: bozuk mkbootimg için gki yer tutucusu kullanılıyor)"
fi
K=6.12-test
mkdir -p "$T/kok/boot" "$T/kok/usr/lib/linux-image-$K/qcom" "$T/kok/usr/share/pardusm/cihazlar" "$T/kok/etc/default"
cp "$KOK/paketler/pardusm-cihaz-sdm845/usr/share/pardusm/cihazlar/sdm845.conf" "$T/kok/usr/share/pardusm/cihazlar/"
cp "$KOK/paketler/pardusm-cihaz-sdm845/etc/default/pardusm-bootimg" "$T/kok/etc/default/"
printf 'CEKIRDEK' > "$T/kok/boot/vmlinuz-$K"
printf 'INITRD'   > "$T/kok/boot/initrd.img-$K"
for d in enchilada fajita; do printf "DTB-oneplus-$d" > "$T/kok/usr/lib/linux-image-$K/qcom/sdm845-oneplus-$d.dtb"; done
for d in tianma ebbg;     do printf "DTB-beryllium-$d" > "$T/kok/usr/lib/linux-image-$K/qcom/sdm845-xiaomi-beryllium-$d.dtb"; done

GECTI=0; KALDI=0
dogrula() { # açıklama koşul...
    local ad="$1"; shift
    if "$@"; then printf '  [GEÇTİ] %s\n' "$ad"; GECTI=$((GECTI+1))
    else printf '  [KALDI] %s\n' "$ad"; KALDI=$((KALDI+1)); fi
}
calistir() { PARDUSM_KOK="$T/kok" PARDUSM_KVER="$K" sh "$BETIK" "$@"; }

echo "== --liste"
LISTE=$(calistir --liste)
dogrula "4 model listelendi" [ "$(printf '%s\n' "$LISTE" | wc -l)" -eq 4 ]
dogrula "enchilada -> oneplus,enchilada" grep -qx 'enchilada oneplus,enchilada' <<< "$LISTE"
dogrula "beryllium-ebbg -> xiaomi,beryllium-ebbg" grep -qx 'beryllium-ebbg xiaomi,beryllium-ebbg' <<< "$LISTE"

for m in enchilada fajita beryllium-tianma beryllium-ebbg; do
    echo "== --uret $m"
    calistir --uret "$m" "$T/boot-$m.img" >/dev/null
    dogrula "boot.img üretildi" [ -s "$T/boot-$m.img" ]
    rm -rf "$T/ac"; unpack_bootimg --boot_img "$T/boot-$m.img" --out "$T/ac" > "$T/bilgi.txt"
    B=$(cat "$T/bilgi.txt")
    dogrula "kernel load address 0x00008000" grep -q 'kernel load address: 0x00008000' <<< "$B"
    dogrula "ramdisk load address 0x01000000" grep -q 'ramdisk load address: 0x01000000' <<< "$B"
    dogrula "second load address 0x00000000" grep -q 'second bootloader load address: 0x00000000' <<< "$B"
    dogrula "kernel tags 0x00000100" grep -q 'kernel tags load address: 0x00000100' <<< "$B"
    dogrula "page size 4096" grep -q 'page size: 4096' <<< "$B"
    dogrula "header version 0" grep -q 'boot image header version: 0' <<< "$B"
    dogrula "cmdline root=LABEL=pardusm-root" grep -q 'command line args: root=LABEL=pardusm-root rw quiet splash' <<< "$B"
    case "$m" in
        enchilada|fajita) dogrula "seri konsol eklendi" grep -q 'console=ttyMSM0,115200' <<< "$B" ;;
        *)                dogrula "seri konsol yok" bash -c "! grep -q 'console=' <<< \"\$1\"" _ "$B" ;;
    esac
    BEKLENEN_DTB=$( case "$m" in
        enchilada|fajita) echo "DTB-oneplus-$m" ;; *) echo "DTB-beryllium-${m#beryllium-}" ;; esac)
    dogrula "çekirdek + doğru DTB ardışık" [ "$(cat "$T/ac/kernel")" = "CEKIRDEK$BEKLENEN_DTB" ]
    dogrula "ramdisk = initrd" [ "$(cat "$T/ac/ramdisk")" = "INITRD" ]
done

echo "== hata durumları"
dogrula "bilinmeyen model reddedilir" bash -c '! PARDUSM_KOK="$1" PARDUSM_KVER="$2" sh "$3" --uret yok-boyle "$4/x.img" 2>/dev/null' _ "$T/kok" "$K" "$BETIK" "$T"
dogrula "eksik çekirdek reddedilir" bash -c '! PARDUSM_KOK="$1" PARDUSM_KVER=9.9-yok sh "$2" --uret enchilada "$3/x.img" 2>/dev/null' _ "$T/kok" "$BETIK" "$T"
dogrula "device-tree yokken (derleme ortamı) yazmadan çıkar" bash -c 'PARDUSM_KOK="$1" PARDUSM_KVER="$2" sh "$3" | grep -q "device-tree yok"' _ "$T/kok" "$K" "$BETIK"

echo "SONUÇ: $GECTI geçti, $KALDI kaldı"
[ "$KALDI" -eq 0 ]
