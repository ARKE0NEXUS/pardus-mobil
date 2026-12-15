#!/bin/bash
# Pardus depo imza anahtarını doğrular (depoda sabitli anahtar + parmak izi, ağdan
# doğrulamasız TOFU indirme yapılmaz). Dosyanın yolunu yazar.
# build.sh, indeks-guncelle.sh ve uygulama-chroot-derle.sh kullanır.
set -euo pipefail
KOK="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
# shellcheck source=../config/pardusm.conf
source "$KOK/config/pardusm.conf"

ANAHTAR="$KOK/depo/dis-anahtarlar/pardus.gpg"
[ -s "$ANAHTAR" ] || { echo "HATA: Pardus depo anahtarı yok: $ANAHTAR" >&2; exit 1; }
command -v gpg >/dev/null || { echo "HATA: gpg yok" >&2; exit 1; }

FPRS=$(gpg --batch --with-colons --show-keys "$ANAHTAR" 2>/dev/null \
    | awk -F: '$1=="pub"{p=1} $1=="sub"{p=0} p&&$1=="fpr"{print $10}')
[ "$FPRS" = "$PARDUS_ANAHTAR_PARMAK" ] \
    || { echo "HATA: $ANAHTAR parmak izi uyuşmuyor (beklenen: $PARDUS_ANAHTAR_PARMAK, bulunan: $FPRS)" >&2; exit 1; }

# mmdebstrap / apt (_apt kullanıcısı), /home/runner gibi kısıtlı (0750) depo yollarını
# okuyamadığından doğrulanmış anahtarı herkesçe okunabilir $PARDUSM_VERI/anahtar altına koy.
HEDEF_DIZIN="$PARDUSM_VERI/anahtar"
install -d -m 0755 "$HEDEF_DIZIN"
install -m 0644 "$ANAHTAR" "$HEDEF_DIZIN/pardus.gpg"
echo "$HEDEF_DIZIN/pardus.gpg"
