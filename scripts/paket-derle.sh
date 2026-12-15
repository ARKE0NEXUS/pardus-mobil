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
# Çoklu mimari: *-amd64* cihaz paketleri amd64 indeksine, ötekiler arm64 indeksine göre denetlenir.
ORNEK_YEREL="$GECICI/yerel.txt"
{ find "$KOK/paketler" -mindepth 2 -maxdepth 3 -path '*/DEBIAN/control' -exec sed -n 's/^Package: //p' {} +
  # Dış depolardan alınan paketler (dis-paket-al.sh ile depoya girer)
  cat "$KOK"/config/dis-paketler*.conf "$KOK"/config/halium/*.conf 2>/dev/null | grep -vE '^\s*(#|$)' | awk '{print $6}'
  # Uygulamalar (uygulamalar/<ad>/, Rust ya da C++): paket adı klasör adıdır
  find "$KOK/uygulamalar" -mindepth 2 -maxdepth 2 \( -name Cargo.toml -o -name CMakeLists.txt \) -printf '%h\n' 2>/dev/null | xargs -r -n1 basename
} | sort -u > "$ORNEK_YEREL"

for m in arm64 amd64; do
    PARDUSM_MIMARI="$m" bash "$KOK/scripts/indeks-guncelle.sh" >/dev/null
    sort -u "$PARDUSM_VERI/indeks/$m/tum.txt" "$ORNEK_YEREL" > "$GECICI/bilinen-$m.txt"
done

bagimlilik_kontrol() { # control dosyası, bilinen listesi
    local control="$1" bilinen="$2" alan grup ad bulundu hata=0
    for alan in Depends Recommends Pre-Depends; do
        # Çok satırlı alanı tek satıra topla
        awk -v a="$alan" 'index($0,a": ")==1{f=1; sub(/^[^:]*: */,""); print; next}
                          f&&/^ /{print; next} {f=0}' "$control" | tr '\n' ' ' | tr ',' '\n' |
        while IFS= read -r grup; do
            grup=$(printf '%s' "$grup" | sed 's/([^)]*)//g; s/\[[^]]*\]//g')
            [ -z "${grup// /}" ] && continue
            bulundu=0
            for ad in $(printf '%s' "$grup" | tr '|' ' '); do
                ad=${ad%%:*}
                grep -qxF "$ad" "$bilinen" && { bulundu=1; break; }
            done
            [ $bulundu -eq 1 ] || { echo "   HATA: $alan içinde depoda olmayan: $grup" >&2; echo x; }
        done
    done | grep -q x && hata=1
    return $hata
}
for ad in "${PAKETLER[@]}"; do
    [ -f "$KOK/paketler/$ad/DEBIAN/control" ] || { echo "HATA: paketler/$ad/DEBIAN/control yok"; exit 1; }
    case "$ad" in
        *-amd64|*-amd64-*) hedef_mimari=amd64 ;;
        *) hedef_mimari=arm64 ;;
    esac
    bagimlilik_kontrol "$KOK/paketler/$ad/DEBIAN/control" "$GECICI/bilinen-$hedef_mimari.txt" \
        || { echo "HATA: $ad bağımlılıkları eksik ($hedef_mimari)"; exit 1; }
done
echo ">> Bağımlılıklar doğrulandı (${#PAKETLER[@]} paket)"
[ $SADECE_KONTROL -eq 1 ] && exit 0

# Debian kuralı: her paket /usr/share/doc/<ad>/copyright ve changelog.gz taşır.
# copyright DEP-5 biçiminde üretilir; changelog paketin git geçmişinden.
belge_uret() { # ad ağaç
    local ad="$1" agac="$2" surum bakimci tarih d="$2/usr/share/doc/$1"
    surum=$(sed -n 's/^Version: //p' "$agac/DEBIAN/control")
    bakimci=$(sed -n 's/^Maintainer: //p' "$agac/DEBIAN/control")
    mkdir -p "$d"
    cat > "$d/copyright" <<KOPYA
Format: https://www.debian.org/doc/packaging-manuals/copyright-format/1.0/
Upstream-Name: $ad
Upstream-Contact: $bakimci
Source: https://github.com/ARKE0NEXUS/pardus-mobil

Files: *
Copyright: 2026 Pardus Mobil geliştiricileri
License: GPL-3.0-or-later

License: GPL-3.0-or-later
 This program is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.
 .
 This program is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.
 .
 On Debian systems, the complete text of the GNU General Public
 License version 3 can be found in "/usr/share/common-licenses/GPL-3".
KOPYA
    tarih=""
    if git -C "$KOK" rev-parse >/dev/null 2>&1; then
        tarih=$(git -C "$KOK" log -1 --format=%aD -- "paketler/$ad" 2>/dev/null || true)
    fi
    [ -n "$tarih" ] || tarih=$(LC_ALL=C date -R -d "@${SOURCE_DATE_EPOCH:-$(date +%s)}")
    {
        echo "$ad ($surum) $DAL; urgency=medium"
        echo
        if [ -n "$(git -C "$KOK" log -1 --format=%h -- "paketler/$ad" 2>/dev/null)" ]; then
            git -C "$KOK" log --format='  * %s' -- "paketler/$ad" | head -50
        else
            echo "  * Sürüm $surum."
        fi
        echo
        echo " -- $bakimci  $tarih"
    } > "$d/changelog"
    gzip -9n "$d/changelog"
    chmod 0644 "$d/copyright" "$d/changelog.gz"
}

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
    # Depo anahtarı git'te tutulmaz: yerel deponun açık anahtarı pakete konur
    if [ "$ad" = pardusm-archive-keyring ]; then
        install -Dm644 "$PARDUSM_VERI/depo/www/pardusm-depo.gpg" "$AGAC/usr/share/keyrings/pardusm-depo.gpg"
    fi
    belge_uret "$ad" "$AGAC"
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
