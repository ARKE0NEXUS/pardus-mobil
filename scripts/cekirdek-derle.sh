#!/bin/bash
# Pardus Mobil sdm845 çekirdeğini KAYNAĞINDAN derler (deneysel).
#
# Kaynak: Mobian'ın linux-6.12-sdm845 kaynak paketi (sdm845-mainline yamaları dahil);
#   dis-paket-al.sh imzalı Release -> Sources -> SHA256 zinciriyle doğrulayıp depoya alır.
# Yapılandırma: aynı sürümün Mobian ikili paketindeki /boot/config-* (telefonda çalıştığı
#   bilinen) + config/cekirdek/sdm845.ek (donanımdan bağımsız Pardus Mobil eki).
# Derleme: Pardus 25 arm64 chroot'unda, Pardus'un gcc'siyle, `make bindeb-pkg`.
# Çıktı: linux-image-<sürüm>-pardusm-sdm845_*.deb (+ headers), yapılandırma ve rapor.
# Telefona YAZILMAZ ve imaja varsayılan olarak girmez: gerçek cihazda denenene dek Mobian
# çekirdeği varsayılandır.
#
# Kullanım: sudo ./scripts/cekirdek-derle.sh <çıktı-dizini>
#   (önce: ./scripts/depo-hazirla.sh && ./scripts/dis-paket-al.sh)
set -euo pipefail
KOK="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
# shellcheck source=../config/pardusm.conf
source "$KOK/config/pardusm.conf"
CIKTI="${1:?çıktı dizini}"
[ "$(id -u)" -eq 0 ] || { echo "root gerekli: sudo $0 $CIKTI"; exit 1; }
command -v mmdebstrap >/dev/null || { echo "HATA: mmdebstrap yok"; exit 1; }
mkdir -p "$CIKTI"
CIKTI="$(cd "$CIKTI" && pwd)"
HAVUZ="$PARDUSM_VERI/depo/www/pool"

DSC=$(find "$HAVUZ" -name 'linux-6.12-sdm845_*.dsc' | sort -V | tail -n1)
IKILI=$(find "$HAVUZ" -name 'linux-image-6.12-sdm845_*_arm64.deb' | sort -V | tail -n1)
[ -n "$DSC" ] || { echo "HATA: Mobian çekirdek kaynak paketi depoda yok (önce dis-paket-al.sh)"; exit 1; }
[ -n "$IKILI" ] || { echo "HATA: Mobian çekirdek ikili paketi depoda yok"; exit 1; }
echo ">> Kaynak: ${DSC##*/}"
echo ">> Yapılandırma kaynağı: ${IKILI##*/}"

IS=$(mktemp -d); trap 'rm -rf "$IS"' EXIT
mkdir -p "$IS/derleme" "$IS/cikan"
# .dsc'nin listelediği dosyalar (orig/debian/patches) yanında
awk '/^Files:/{f=1;next} /^$/||/^[^ ]/{f=0} f&&NF>=3{print $3}' "$DSC" | while read -r d; do
    cp "$(dirname "$DSC")/$d" "$IS/derleme/"
done
cp "$DSC" "$IKILI" "$IS/derleme/"
grep -vE '^\s*(#|$)' "$KOK/config/cekirdek/sdm845.ek" > "$IS/derleme/ek.txt"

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
    echo "Pardus Mobil sdm845 çekirdeği (deneysel; telefonda denenmedi)"
    echo "Kaynak paketi: ${DSC##*/} (Mobian, imza + SHA256 doğrulamalı)"
    echo "Temel yapılandırma: ${IKILI##*/}"
    echo "Ek: config/cekirdek/sdm845.ek"
    for d in "$CIKTI"/*.deb; do echo "$(basename "$d")  $(sha256sum "$d" | cut -d' ' -f1)"; done
} > "$CIKTI/RAPOR.txt"
cat "$CIKTI/RAPOR.txt"
