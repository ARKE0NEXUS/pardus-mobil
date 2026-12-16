#!/bin/bash
# Pardus Mobil çekirdeğini KAYNAĞINDAN derler (deneysel; çoklu SoC ailesi destekli, A3.02).
#
# Kaynak: Mobian'ın linux-*-<aile> kaynak paketi (mainline yamaları dahil);
#   dis-paket-al.sh imzalı Release -> Sources -> SHA256 zinciriyle doğrulayıp depoya alır.
# Yapılandırma: aynı sürümün Mobian ikili paketindeki /boot/config-* (telefonda çalıştığı
#   bilinen) + config/cekirdek/<aile>.ek (donanımdan bağımsız Pardus Mobil eki).
# Derleme: Pardus 25 arm64 chroot'unda, Pardus'un gcc'siyle, `make bindeb-pkg`.
# Çıktı: linux-image-<sürüm>-pardusm-<aile>_*.deb (+ headers), yapılandırma ve rapor.
# Telefona YAZILMAZ ve imaja varsayılan olarak girmez (seçim için: PARDUSM_CEKIRDEK=pardusm).
#
# Kullanım: sudo ./scripts/cekirdek-derle.sh [--aile <aile>] <çıktı-dizini>
#   (varsayılan aile: sdm845; önce: ./scripts/depo-hazirla.sh && ./scripts/dis-paket-al.sh)
set -euo pipefail
KOK="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
# shellcheck source=../config/pardusm.conf
source "$KOK/config/pardusm.conf"

AILE="${PARDUSM_CEKIRDEK_AILE:-sdm845}"
CIKTI=""
while [ $# -gt 0 ]; do
    case "$1" in
        --aile)
            [ $# -ge 2 ] || { echo "HATA: --aile değer ister" >&2; exit 2; }
            AILE="$2"; shift 2 ;;
        -h|--yardim|--help)
            echo "Kullanım: sudo $0 [--aile <aile>] <çıktı-dizini>"
            echo "Mevcut çekirdek ekleri: $(find "$KOK/config/cekirdek" -maxdepth 1 -name '*.ek' -printf '%f\n' | sed 's/\.ek$//' | sort | tr '\n' ' ')"
            exit 0 ;;
        -*)
            echo "HATA: bilinmeyen seçenek: $1" >&2; exit 2 ;;
        *)
            [ -z "$CIKTI" ] || { echo "HATA: fazla argüman: $1" >&2; exit 2; }
            CIKTI="$1"; shift ;;
    esac
done
[ -n "$CIKTI" ] || { echo "Kullanım: sudo $0 [--aile <aile>] <çıktı-dizini>" >&2; exit 2; }
[[ "$AILE" =~ ^[a-z0-9][a-z0-9-]*$ ]] || { echo "HATA: geçersiz SoC ailesi adı: $AILE" >&2; exit 2; }
EK_DOSYA="$KOK/config/cekirdek/$AILE.ek"
[ -f "$EK_DOSYA" ] || { echo "HATA: çekirdek eki bulunamadı: $EK_DOSYA" >&2; exit 1; }

[ "$(id -u)" -eq 0 ] || { echo "root gerekli: sudo $0 --aile $AILE $CIKTI"; exit 1; }
command -v mmdebstrap >/dev/null || { echo "HATA: mmdebstrap yok"; exit 1; }
mkdir -p "$CIKTI"
CIKTI="$(cd "$CIKTI" && pwd)"
HAVUZ="$PARDUSM_VERI/depo/www/pool"

DSC=$(find "$HAVUZ" -name "linux-*-${AILE}_*.dsc" | sort -V | tail -n1)
IKILI=$(find "$HAVUZ" -name "linux-image-*-${AILE}_*_${MIMARI}.deb" ! -name '*-pardusm-*' | sort -V | tail -n1)
[ -n "$DSC" ] || { echo "HATA: $AILE çekirdek kaynak paketi depoda yok (önce dis-paket-al.sh)"; exit 1; }
[ -n "$IKILI" ] || { echo "HATA: $AILE çekirdek ikili paketi depoda yok"; exit 1; }
echo ">> SoC ailesi: $AILE ($MIMARI)"
echo ">> Kaynak: ${DSC##*/}"
echo ">> Yapılandırma kaynağı: ${IKILI##*/}"

IS=$(mktemp -d); trap 'rm -rf "$IS"' EXIT
mkdir -p "$IS/derleme" "$IS/cikan"
# .dsc'nin listelediği dosyalar (orig/debian/patches) yanında
awk '/^Files:/{f=1;next} /^$/||/^[^ ]/{f=0} f&&NF>=3{print $3}' "$DSC" | while read -r d; do
    cp "$(dirname "$DSC")/$d" "$IS/derleme/"
done
cp "$DSC" "$IKILI" "$IS/derleme/"
grep -vE '^\s*(#|$)' "$EK_DOSYA" > "$IS/derleme/ek.txt"

cat > "$IS/derle.sh" <<'SH'
#!/bin/sh
set -eu
cd /derleme
echo "gcc: $(gcc --version | head -n1)"
dpkg-source --no-check -x ./*.dsc kaynak >/dev/null
mkdir ikili && dpkg-deb -x ./linux-image-*.deb ikili
cd kaynak
# Mobian'ın paketleme dizini (yamalar uygulandı) çekirdeğin bindeb-pkg'ına karışmasın
rm -rf debian
cp ../ikili/boot/config-* .config
echo "Mobian yapılandırması: $(ls ../ikili/boot/config-*)"
# Pardus Mobil eki
while read -r satir; do
    # shellcheck disable=SC2086
    ./scripts/config $satir
done < ../ek.txt
make olddefconfig >/dev/null
echo "Ekin sonucu:"
grep -E '^CONFIG_(LOCALVERSION|LRU_GEN|LRU_GEN_ENABLED|PSI|TCP_CONG_BBR)=' .config | sed 's/^/  /'
SURUM=$(make -s kernelrelease)
echo ">> Çekirdek sürümü: $SURUM ($(nproc) çekirdekle derleniyor)"
BAS=$(date +%s)
make -j"$(nproc)" bindeb-pkg KDEB_PKGVERSION="$(make -s kernelversion)-1pardusm1" \
    KBUILD_BUILD_USER=pardusm KBUILD_BUILD_HOST=pardus-mobil >/derleme/derleme.log 2>&1 \
    || { tail -n 80 /derleme/derleme.log; exit 1; }
echo ">> Derleme süresi: $(( $(date +%s) - BAS )) sn"
mkdir -p /derleme/cikan
cp ../linux-image-*pardusm*.deb ../linux-headers-*pardusm*.deb /derleme/cikan/ 2>/dev/null || true
cp .config "/derleme/cikan/config-$SURUM"
tail -n 20 /derleme/derleme.log > /derleme/cikan/derleme-sonu.log
SH

echo ">> Pardus 25 arm64 derleme chroot'u (çekirdek)"
bash "$KOK/scripts/indeks-guncelle.sh" >/dev/null
ANAHTAR=$(bash "$KOK/scripts/pardus-anahtar.sh")
D_DEPO="${DERLEME_AYNASI:+$DERLEME_AYNASI/pardus}"; D_DEPO="${D_DEPO:-$DEPO}"
mmdebstrap \
    --architectures="$MIMARI" \
    --variant=apt \
    --hook-dir=/usr/share/mmdebstrap/hooks/merged-usr \
    --keyring="$ANAHTAR" \
    --include="build-essential,bc,bison,flex,libssl-dev,libelf-dev,dwarves,kmod,cpio,rsync,dpkg-dev,fakeroot,python3,zstd,xz-utils,debhelper" \
    --aptopt='Acquire::Retries "5"' \
    --customize-hook="mkdir -p \"\$1/derleme\" && cp -a '$IS/derleme/.' \"\$1/derleme/\" && cp '$IS/derle.sh' \"\$1/derle.sh\"" \
    --customize-hook="chroot \"\$1\" sh /derle.sh" \
    --customize-hook="sync-out /derleme/cikan '$IS/cikan'" \
    "$SURUM-deb" /dev/null \
    "deb $D_DEPO $SURUM $BILESENLER" "deb $D_DEPO $SURUM-deb $BILESENLER"

cp "$IS/cikan/"* "$CIKTI/"
ls "$CIKTI"/linux-image-*pardusm*.deb >/dev/null 2>&1 || { echo "HATA: çekirdek paketi çıkmadı"; exit 1; }
{
    echo "Pardus Mobil $AILE çekirdeği (deneysel; telefonda denenmedi)"
    echo "Kaynak paketi: ${DSC##*/} (imza + SHA256 doğrulamalı)"
    echo "Temel yapılandırma: ${IKILI##*/}"
    echo "Ek: config/cekirdek/$AILE.ek"
    for d in "$CIKTI"/*.deb; do echo "$(basename "$d")  $(sha256sum "$d" | cut -d' ' -f1)"; done
} > "$CIKTI/RAPOR.txt"
cat "$CIKTI/RAPOR.txt"
