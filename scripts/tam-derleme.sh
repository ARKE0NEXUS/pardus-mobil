#!/bin/bash
# Uçtan uca: hızlı testler -> dış paketler -> Pardus Mobil paketleri -> imaj -> (qemu) açılış testi
# Kullanım: ./scripts/tam-derleme.sh [cihaz]     (varsayılan: qemu)
# Herhangi bir adım başarısız olursa durur.
set -euo pipefail
KOK="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
CIHAZ="${1:-qemu}"
[ -f "$KOK/cihazlar/$CIHAZ/cihaz.conf" ] || { echo "HATA: cihaz yok: $CIHAZ"; exit 1; }

adim() { printf '\n\033[1;36m######## %s\033[0m\n' "$*"; }
BASLA=$(date +%s)

adim "1/5 Hızlı testler"
bash "$KOK/tests/hepsi.sh"

adim "2/5 Pardus Mobil deposu"
if [ ! -f /srv/pardusm/depo/www/pardusm-depo.gpg ]; then bash "$KOK/scripts/depo-hazirla.sh"; fi
bash "$KOK/scripts/dis-paket-al.sh"

adim "3/5 Paketler"
bash "$KOK/scripts/paket-derle.sh"

adim "4/5 İmaj ($CIHAZ)"
sudo "$KOK/build.sh" "$CIHAZ"

if [ "$CIHAZ" = "qemu" ]; then
    adim "5/5 QEMU açılış testi"
    bash "$KOK/scripts/qemu-test.sh"
else
    adim "5/5 Açılış testi: $CIHAZ için otomatik test yok (gerçek cihazda deneyin)"
fi

SURE=$(( $(date +%s) - BASLA ))
printf '\nTamamlandı: %s (%d dk %d sn)\n' "$CIHAZ" $((SURE / 60)) $((SURE % 60))
