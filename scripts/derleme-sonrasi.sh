#!/bin/bash
# QEMU imajı derlendikten sonraki denetimleri sırayla çalıştırır:
#   1. qemu-test.sh       açılış, Phosh, dil, güvenlik duvarı ...
#   2. turkce-denetle.sh  imajdaki Türkçe yerelleştirme
#   3. qemu-ekran.sh      gerçek Phosh ekran görüntüleri (tanitim/ekranlar/)
# Her adımın çıktısı /srv/pardusm/cikti/qemu/denetim-<adım>.log dosyasına da yazılır.
# Kullanım: sudo ./scripts/derleme-sonrasi.sh [--ekransiz]
set -uo pipefail
KOK="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
CIKTI="${PARDUSM_CIKTI:-/srv/pardusm/cikti}/qemu"
IMAJ="$CIKTI/pardusm-qemu-rootfs.img"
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

adim qemu-test bash "$KOK/scripts/qemu-test.sh"
adim turkce bash "$KOK/scripts/turkce-denetle.sh" "$IMAJ"
if [ "${1:-}" != "--ekransiz" ]; then
    adim ekran bash "$KOK/scripts/qemu-ekran.sh"
    # Ekranlar videoda kullanılır: sahibini sudo'yu çağıran kullanıcı yap
    [ -n "${SUDO_UID:-}" ] && chown -R "$SUDO_UID:$SUDO_GID" "$KOK/tanitim/ekranlar" 2>/dev/null
fi
exit $SONUC
