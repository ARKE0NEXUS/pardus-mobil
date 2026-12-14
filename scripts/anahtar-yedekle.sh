#!/bin/bash
# Pardus Mobil depo imza anahtarını parolayla şifreleyerek yedekler ya da
# yedekten geri yükler. Yedeği derleme makinesinin DIŞINDA saklayın
# (ör. şifreli USB bellek). Ayrıntılar: docs/DEPO-ANAHTARI.md
#   ./scripts/anahtar-yedekle.sh yedekle <dosya.gpg>
#   ./scripts/anahtar-yedekle.sh geri-yukle <dosya.gpg>
set -euo pipefail
KOK="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
# shellcheck source=../config/pardusm.conf
source "$KOK/config/pardusm.conf"
export GNUPGHOME="$PARDUSM_VERI/gpg"

ISLEM="${1:-}"; DOSYA="${2:-}"
[ -n "$DOSYA" ] || { echo "kullanım: $0 yedekle|geri-yukle <dosya.gpg>" >&2; exit 2; }

case "$ISLEM" in
    yedekle)
        [ -e "$DOSYA" ] && { echo "HATA: $DOSYA zaten var, üzerine yazılmaz" >&2; exit 1; }
        PARMAK=$(gpg --batch --with-colons --list-secret-keys | awk -F: '/^fpr:/{print $10; exit}')
        [ -n "$PARMAK" ] || { echo "HATA: gizli anahtar yok (önce ./scripts/depo-hazirla.sh)" >&2; exit 1; }
        echo ">> Anahtar $PARMAK yedekleniyor. Yedek parolası sorulacak (iki kez)."
        umask 077
        gpg --batch --armor --export-secret-keys "$PARMAK" \
            | gpg --symmetric --cipher-algo AES256 --pinentry-mode loopback --output "$DOSYA"
        echo ">> Yedek: $DOSYA"
        echo "   Parmak izi (ayrıca bir yere yazın): $PARMAK"
        ;;
    geri-yukle)
        [ -f "$DOSYA" ] || { echo "HATA: $DOSYA yok" >&2; exit 1; }
        mkdir -p "$GNUPGHOME"; chmod 700 "$GNUPGHOME"
        gpg --pinentry-mode loopback --decrypt "$DOSYA" | gpg --batch --import
        gpg --batch --export > "$PARDUSM_VERI/depo/www/pardusm-depo.gpg"
        gpg --batch --list-secret-keys --keyid-format long
        ;;
    *) echo "kullanım: $0 yedekle|geri-yukle <dosya.gpg>" >&2; exit 2 ;;
esac
