#!/bin/bash
# pardusm-uygulamalar'daki her uygulamanın Phosh'ta telefon kipinde görünüp
# görünmeyeceğini denetler. Phosh, masaüstü dosyasında
# "X-Purism-FormFactor=...Mobile" olmayan uygulamaları gizler; bunlar ancak
# pardusm-ayarlar'daki [mobi.phosh.shell] force-adaptive listesindeyse görünür.
#
# Paketleri Pardus deposundan indirir (internet gerekir), sistemi değiştirmez.
# Kullanım: ./scripts/mobil-uyum.sh      Çıkış kodu 0 = gizlenecek uygulama yok
set -euo pipefail
KOK="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
# shellcheck source=/dev/null
. "$KOK/config/pardusm.conf"
INDEKS="${PARDUSM_VERI:-/srv/pardusm}/indeks/$MIMARI"
CONTROL="$KOK/paketler/pardusm-uygulamalar/DEBIAN/control"
OVERRIDE="$KOK/paketler/pardusm-ayarlar/usr/share/glib-2.0/schemas/90_pardusm.gschema.override"
[ -f "$INDEKS/yirmibes-deb-main.gz" ] || PARDUSM_MIMARI="$MIMARI" bash "$KOK/scripts/indeks-guncelle.sh" >/dev/null

IS=$(mktemp -d); trap 'rm -rf "$IS"' EXIT
ZORLA=$(sed -n '/^\[mobi.phosh.shell\]/,/^\[/{s/^force-adaptive=//p}' "$OVERRIDE")

# Depends alanındaki paket adları ("a | b" grubunda ilki), pardusm-* hariç
mapfile -t PAKETLER < <(awk '/^Depends:/{f=1; sub(/^Depends:/,""); print; next} f&&/^ /{print; next} {f=0}' "$CONTROL" |
    tr ',' '\n' | sed 's/|.*//; s/([^)]*)//g; s/[[:space:]]//g' | grep -v '^$' | grep -v '^pardusm-')

SORUN=0
for p in "${PAKETLER[@]}"; do
    yol=$(zcat "$INDEKS"/yirmibes-main.gz "$INDEKS"/yirmibes-deb-main.gz 2>/dev/null |
        awk -v p="$p" '$0=="Package: "p{f=1} f&&/^Filename:/{print $2; exit} /^$/{f=0}' || true)
    if [ -z "$yol" ]; then printf '  [ATLANDI] %-24s indekste yok\n' "$p"; continue; fi
    curl -fsSL -o "$IS/p.deb" "$DEPO/$yol" || { printf '  [ATLANDI] %-24s indirilemedi\n' "$p"; continue; }
    rm -rf "$IS/x"; mkdir "$IS/x"; dpkg-deb -x "$IS/p.deb" "$IS/x"
    while read -r d; do
        grep -q '^NoDisplay=true' "$d" && continue
        id=$(basename "$d")
        if grep -q '^X-Purism-FormFactor=.*Mobile' "$d"; then
            printf '  [MOBİL ] %-24s %s\n' "$p" "$id"
        elif [[ "$ZORLA" == *"'$id'"* ]]; then
            printf '  [ZORLA ] %-24s %s (force-adaptive)\n' "$p" "$id"
        else
            printf '  [GİZLİ ] %-24s %s: Phosh telefon kipinde göstermez\n' "$p" "$id"; SORUN=1
        fi
    done < <(find "$IS/x/usr/share/applications" -name '*.desktop' 2>/dev/null)
done
[ $SORUN -eq 0 ] && echo "SONUÇ: tüm uygulamalar telefonda görünür" || echo "SONUÇ: gizlenecek uygulama var"
exit $SORUN
