#!/bin/bash
# QEMU imajı derlendikten sonraki denetimleri sırayla çalıştırır:
#   1. qemu-ekran.sh      tek açılışta gerçek Phosh ekran görüntüleri + seri günlük
#   2. qemu-test.sh       o günlükten açılış, Phosh, dil, güvenlik duvarı ... denetimi
#   2b. qemu-tahta.sh     kabuğun akıllı tahta / tablet (1920x1080 yatay) düzeni
#   3. turkce-denetle.sh  imajdaki Türkçe yerelleştirme
# Her adımın çıktısı /srv/pardusm/cikti/qemu/denetim-<adım>.log dosyasına da yazılır.
# Kullanım: sudo ./scripts/derleme-sonrasi.sh [--ekransiz]
set -uo pipefail
KOK="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
CIHAZ="${PARDUSM_CIHAZ:-qemu}"
CIKTI="${PARDUSM_CIKTI:-/srv/pardusm/cikti}/$CIHAZ"
IMAJ="$CIKTI/pardusm-$CIHAZ-rootfs.img"
[ "$(id -u)" -eq 0 ] || { echo "root gerekli: sudo $0"; exit 1; }
[ -f "$IMAJ" ] || { echo "İmaj yok: $IMAJ"; exit 1; }

SONUC=0
adim() { # ad komut...
    local ad="$1"; shift
    echo "################ $ad"
    if "$@" 2>&1 | tee "$CIKTI/denetim-$ad.log"; then
        echo ">> GEÇTİ: $ad"
    else
        echo ">> KALDI: $ad (günlük: $CIKTI/denetim-$ad.log)"; SONUC=1
    fi
}

if [ "${1:-}" = "--ekransiz" ]; then
    adim qemu-test bash "$KOK/scripts/qemu-test.sh"
else
    # Tek açılış: ekran görüntüleri alınırken seri günlük kaydedilir, test onu değerlendirir
    adim ekran bash "$KOK/scripts/qemu-ekran.sh"
    adim qemu-test bash "$KOK/scripts/qemu-test.sh" --degerlendir "$CIKTI/test-seri.log"
    # Aynı kabuk büyük yatay dokunmatik ekranda (akıllı tahta / tablet): ayrı, kısa açılış
    adim tahta bash "$KOK/scripts/qemu-tahta.sh"
fi
adim turkce bash "$KOK/scripts/turkce-denetle.sh" "$IMAJ"
if [ -n "${SUDO_UID:-}" ]; then
    chown -R "$SUDO_UID:$SUDO_GID" "$KOK/tanitim/ekranlar" \
        "$CIKTI/ekran-ara" 2>/dev/null || true
    chown "$SUDO_UID:$SUDO_GID" "$CIKTI"/*.log "$CIKTI/parola-test.txt" 2>/dev/null || true
fi
exit $SONUC
