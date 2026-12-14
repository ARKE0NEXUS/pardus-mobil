#!/bin/bash
# Pardus (+ Pardus Mobil) deposundaki paket adlarını indirir:
#   $PARDUSM_VERI/indeks/tum.txt   (Package ve Provides adları, satır başına bir)
# build.sh ve paket-derle.sh kullanır. Kullanım: ./scripts/indeks-guncelle.sh [--zorla]
set -euo pipefail
KOK="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
# shellcheck source=../config/pardusm.conf
source "$KOK/config/pardusm.conf"

INDEKS="$PARDUSM_VERI/indeks"
mkdir -p "$INDEKS"
D_DEPO="${DERLEME_AYNASI:+$DERLEME_AYNASI/pardus}"; D_DEPO="${D_DEPO:-$DEPO}"

# 6 saatten yeniyse tekrar indirme
if [ "${1:-}" != "--zorla" ] && [ -n "$(find "$INDEKS" -maxdepth 1 -name "$SURUM-deb-main.gz" -mmin -360 2>/dev/null)" ]; then
    :
else
    for s in "$SURUM" "$SURUM-deb"; do
        for b in $BILESENLER; do
            curl -fsSL "$D_DEPO/dists/$s/$b/binary-$MIMARI/Packages.gz" -o "$INDEKS/$s-$b.gz.yeni" \
                && mv "$INDEKS/$s-$b.gz.yeni" "$INDEKS/$s-$b.gz" \
                || { rm -f "$INDEKS/$s-$b.gz.yeni"; echo "UYARI: indirilemedi: $s/$b" >&2; }
        done
    done
fi

PM_PAKETLER="$PARDUSM_VERI/depo/www/dists/$PARDUSM_DEPO_DALI/main/binary-$MIMARI/Packages.gz"
if [ -f "$PM_PAKETLER" ]; then cp "$PM_PAKETLER" "$INDEKS/pardusm-main.gz"; fi

zcat "$INDEKS"/*.gz | awk '
    /^Package: /  {print $2}
    /^Provides: / {sub(/^Provides: /,""); n=split($0,a,/, */); for(i=1;i<=n;i++){split(a[i],b," "); print b[1]}}
' | sort -u > "$INDEKS/tum.txt.yeni"
mv "$INDEKS/tum.txt.yeni" "$INDEKS/tum.txt"
echo "İndeks: $(wc -l < "$INDEKS/tum.txt") paket adı ($INDEKS/tum.txt)"
