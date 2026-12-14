#!/bin/bash
# paketler/<ad>/ altındaki her paketi .deb yapar ve yerel depoya ekler.
# Kullanım: ./scripts/paket-derle.sh [--kontrol] [paket-adı ...]   (boşsa hepsi)
#   --kontrol: sadece bağımlılıkları denetle, derleme/depoya ekleme yapma
#   --sadece-deb DIZIN: .deb'leri DIZIN'e üret, depoya ekleme (testler için)
set -euo pipefail
KOK="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
# shellcheck source=../config/pardusm.conf
source "$KOK/config/pardusm.conf"
export GNUPGHOME="$PARDUSM_VERI/gpg"
[ -f "$PARDUSM_VERI/depo/www/pardusm-depo.gpg" ] || { echo "Önce: ./scripts/depo-hazirla.sh"; exit 1; }

SADECE_KONTROL=0
DEB_DIZINI=""
case "${1:-}" in
    --kontrol) SADECE_KONTROL=1; shift ;;
    --sadece-deb) DEB_DIZINI="${2:?--sadece-deb DIZIN}"; shift 2; mkdir -p "$DEB_DIZINI" ;;
esac

REPREPRO=(reprepro --confdir "$KOK/depo/conf" --dbdir "$PARDUSM_VERI/depo/db" --outdir "$PARDUSM_VERI/depo/www")
DAL=yirmibes-mobil

if [ $# -gt 0 ]; then PAKETLER=("$@"); else
    mapfile -t PAKETLER < <(find "$KOK/paketler" -mindepth 2 -maxdepth 3 -path '*/DEBIAN/control' | awk -F/ '{print $(NF-2)}' | sort)
fi

GECICI=$(mktemp -d); trap 'rm -rf "$GECICI"' EXIT

# Bağımlılık kontrolü: Depends/Recommends içindeki her ad Pardus deposunda ya da
# paketler/ altında olmalı ("a | b" gruplarında en az biri). Sürüm kısıtları atlanır.
bash "$KOK/scripts/indeks-guncelle.sh" >/dev/null
BILINEN="$GECICI/bilinen.txt"
{ cat "$PARDUSM_VERI/indeks/tum.txt"
  find "$KOK/paketler" -mindepth 2 -maxdepth 3 -path '*/DEBIAN/control' -exec sed -n 's/^Package: //p' {} +
} | sort -u > "$BILINEN"
bagimlilik_kontrol() { # control dosyası
    local alan grup ad bulundu hata=0
    for alan in Depends Recommends Pre-Depends; do
        # Çok satırlı alanı tek satıra topla
        awk -v a="$alan" 'index($0,a": ")==1{f=1; sub(/^[^:]*: */,""); print; next}
                          f&&/^ /{print; next} {f=0}' "$1" | tr '\n' ' ' | tr ',' '\n' |
        while IFS= read -r grup; do
            grup=$(printf '%s' "$grup" | sed 's/([^)]*)//g; s/\[[^]]*\]//g')
            [ -z "${grup// /}" ] && continue
            bulundu=0
            for ad in $(printf '%s' "$grup" | tr '|' ' '); do
                ad=${ad%%:*}
                grep -qxF "$ad" "$BILINEN" && { bulundu=1; break; }
            done
            [ $bulundu -eq 1 ] || { echo "   HATA: $alan içinde depoda olmayan: $grup" >&2; echo x; }
        done
    done | grep -q x && hata=1
    return $hata
}
for ad in "${PAKETLER[@]}"; do
    [ -f "$KOK/paketler/$ad/DEBIAN/control" ] || { echo "HATA: paketler/$ad/DEBIAN/control yok"; exit 1; }
    bagimlilik_kontrol "$KOK/paketler/$ad/DEBIAN/control" || { echo "HATA: $ad bağımlılıkları eksik"; exit 1; }
done
echo ">> Bağımlılıklar doğrulandı (${#PAKETLER[@]} paket)"
[ $SADECE_KONTROL -eq 1 ] && exit 0

for ad in "${PAKETLER[@]}"; do
    KAYNAK="$KOK/paketler/$ad"
    echo ">> $ad"
    # Windows (OneDrive) üzerindeki dosyaların izinleri güvenilmez: kopyala ve düzelt
    AGAC="$GECICI/$ad"
    cp -r "$KAYNAK" "$AGAC"
    find "$AGAC" -type d -exec chmod 0755 {} +
    find "$AGAC" -type f -exec chmod 0644 {} +
    for betik in preinst postinst prerm postrm config; do
        [ -f "$AGAC/DEBIAN/$betik" ] && chmod 0755 "$AGAC/DEBIAN/$betik"
    done
    for d in usr/bin usr/sbin usr/libexec usr/lib/pardusm \
             etc/kernel/postinst.d etc/kernel/postrm.d etc/initramfs/post-update.d; do
        [ -d "$AGAC/$d" ] && find "$AGAC/$d" -type f -exec chmod 0755 {} +
    done
    # NetworkManager bağlantı profillerini sadece 0600 ise okur
    find "$AGAC" -name '*.nmconnection' -exec chmod 0600 {} +
    # CRLF satır sonu paket betiklerini bozar
    if grep -rlI $'\r' "$AGAC" >/dev/null 2>&1; then
        echo "HATA: $ad içinde CRLF satır sonu var:"; grep -rlI $'\r' "$AGAC"; exit 1
    fi
    DEB="$GECICI/${ad}.deb"
    dpkg-deb --root-owner-group -Zxz --build "$AGAC" "$DEB" >/dev/null
    SURUM_NO=$(dpkg-deb -f "$DEB" Version)
    if [ -n "$DEB_DIZINI" ]; then
        cp "$DEB" "$DEB_DIZINI/${ad}_${SURUM_NO}_all.deb"
        echo "   $DEB_DIZINI/${ad}_${SURUM_NO}_all.deb"
        continue
    fi
    # Yerel geliştirmede aynı sürüm yeniden derlenebilsin: önce eskisini kaldır
    "${REPREPRO[@]}" remove "$DAL" "$ad" >/dev/null 2>&1 || true
    "${REPREPRO[@]}" includedeb "$DAL" "$DEB"
    echo "   $ad $SURUM_NO depoya eklendi"
done

[ -n "$DEB_DIZINI" ] && exit 0
echo ">> Depodaki paketler:"
"${REPREPRO[@]}" list "$DAL"
