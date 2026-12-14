#!/bin/bash
# Pardus Mobil derleme artıklarını gösterir / siler. Depo ve imza anahtarına dokunmaz.
# Kullanım: ./scripts/temizle.sh            Sadece göster
#           ./scripts/temizle.sh --is       Ara çalışma dizinlerini sil (/srv/pardusm/is)
#           ./scripts/temizle.sh --cikti X  X cihazının çıktılarını sil (/srv/pardusm/cikti/X)
set -euo pipefail
KOK="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
# shellcheck source=../config/pardusm.conf
source "$KOK/config/pardusm.conf"

goster() {
    echo "== $PARDUSM_VERI"
    sudo du -sh "$PARDUSM_VERI"/* 2>/dev/null | sed 's/^/  /'
    [ -d "$PARDUSM_VERI/cikti" ] && sudo du -sh "$PARDUSM_VERI"/cikti/* 2>/dev/null | sed 's/^/  /'
    if [ -d /mnt/c ]; then
        echo "== Windows C: boş alan: $(( $(df --output=avail -k /mnt/c | tail -n1) / 1024 )) MB"
    fi
    echo "Not: WSL içinde silinen yer Windows'a kendiliğinden dönmez (README > Disk alanı)."
}

bagli_mi() { mountpoint -q "$1" 2>/dev/null || findmnt -rno TARGET | grep -q "^$1"; }

case "${1:-}" in
    "") goster ;;
    --is)
        for d in "$PARDUSM_VERI"/is/*/rootfs; do
            [ -d "$d" ] || continue
            if bagli_mi "$d"; then echo "HATA: $d bağlı (derleme sürüyor olabilir)"; exit 1; fi
        done
        sudo rm -rf "$PARDUSM_VERI/is"
        sudo fstrim / 2>/dev/null || true
        echo "Silindi: $PARDUSM_VERI/is"; goster ;;
    --cikti)
        C="${2:?cihaz adı gerekli}"
        [[ "$C" =~ ^[a-z0-9-]+$ ]] || { echo "HATA: geçersiz cihaz adı"; exit 1; }
        sudo rm -rf "$PARDUSM_VERI/cikti/$C"
        sudo fstrim / 2>/dev/null || true
        echo "Silindi: $PARDUSM_VERI/cikti/$C"; goster ;;
    *) echo "kullanım: temizle.sh [--is | --cikti <cihaz>]"; exit 2 ;;
esac
