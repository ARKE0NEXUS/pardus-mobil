#!/bin/bash
# Bir Pardus Mobil paketinin sürümünü artırır (DEBIAN/control).
# Kullanım: ./scripts/surum-artir.sh <paket> [yama|kucuk|buyuk]   (varsayılan: yama)
#   0.1.0 -> yama: 0.1.1, kucuk: 0.2.0, buyuk: 1.0.0
set -euo pipefail
KOK="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
PAKET="${1:?kullanım: surum-artir.sh <paket> [yama|kucuk|buyuk]}"
TUR="${2:-yama}"
CONTROL="$KOK/paketler/$PAKET/DEBIAN/control"
[ -f "$CONTROL" ] || { echo "HATA: $CONTROL yok"; exit 1; }

ESKI=$(sed -n 's/^Version: //p' "$CONTROL")
IFS=. read -r B K Y <<< "${ESKI%%[-+~]*}"
case "$TUR" in
    yama)  Y=$((Y + 1)) ;;
    kucuk) K=$((K + 1)); Y=0 ;;
    buyuk) B=$((B + 1)); K=0; Y=0 ;;
    *) echo "HATA: tür yama|kucuk|buyuk olmalı"; exit 1 ;;
esac
YENI="$B.$K.$Y"
sed -i "s/^Version: .*/Version: $YENI/" "$CONTROL"
echo "$PAKET: $ESKI -> $YENI"
