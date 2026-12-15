#!/bin/bash
# Pardus depo imza anahtarlarını pardus-archive-keyring paketinden çıkarır:
#   $PARDUSM_VERI/anahtar/pardus.gpg   (mmdebstrap --keyring için)
# Paket yolu Pardus indeksinden okunur (önce scripts/indeks-guncelle.sh).
# build.sh ve uygulama-chroot-derle.sh kullanır. Dosyanın yolunu yazar.
set -euo pipefail
KOK="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
# shellcheck source=../config/pardusm.conf
source "$KOK/config/pardusm.conf"

MIMARI="${PARDUSM_MIMARI:-$MIMARI}"
D_DEPO="${DERLEME_AYNASI:+$DERLEME_AYNASI/pardus}"; D_DEPO="${D_DEPO:-$DEPO}"
DIZIN_INDEKS="$PARDUSM_VERI/indeks/$MIMARI"
[ -f "$DIZIN_INDEKS/$SURUM-main.gz" ] || DIZIN_INDEKS="$PARDUSM_VERI/indeks"
ANAHTAR_DIZINI="$PARDUSM_VERI/anahtar"

if [ ! -s "$ANAHTAR_DIZINI/pardus.gpg" ]; then
    rm -rf "$ANAHTAR_DIZINI"; mkdir -p "$ANAHTAR_DIZINI"
    # awk'ta "exit" kullanma: zcat SIGPIPE alır, pipefail betiği durdurur
    YOL=$(zcat "$DIZIN_INDEKS/$SURUM-main.gz" | awk '/^Package: pardus-archive-keyring$/{f=1} f&&!y&&/^Filename: /{print $2; y=1}')
    [ -n "$YOL" ] || { echo "HATA: pardus-archive-keyring depoda bulunamadı" >&2; exit 1; }
    curl -fsSL "$D_DEPO/$YOL" -o "$ANAHTAR_DIZINI/keyring.deb"
    dpkg-deb -x "$ANAHTAR_DIZINI/keyring.deb" "$ANAHTAR_DIZINI/x"
    # Tüm anahtarları tek bir dosyada birleştir
    find "$ANAHTAR_DIZINI/x" -name '*.gpg' -type f -exec cat {} + > "$ANAHTAR_DIZINI/pardus.gpg"
    [ -s "$ANAHTAR_DIZINI/pardus.gpg" ] || { echo "HATA: anahtar paketinde .gpg yok" >&2; exit 1; }
fi
echo "$ANAHTAR_DIZINI/pardus.gpg"
