#!/bin/bash
# Yerel Pardus Mobil apt deposunu ve imza anahtarını bir kez hazırlar.
# Depo yapılandırması projede (depo/conf), veriler /srv/pardusm altında durur.
set -euo pipefail
KOK="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
# shellcheck source=../config/pardusm.conf
source "$KOK/config/pardusm.conf"

KULLANICI_ADI="${SUDO_USER:-$(id -un)}"
if [ ! -d "$PARDUSM_VERI" ] || [ ! -w "$PARDUSM_VERI" ]; then
    sudo mkdir -p "$PARDUSM_VERI"
    sudo chown "$KULLANICI_ADI:" "$PARDUSM_VERI"
fi
mkdir -p "$PARDUSM_VERI/gpg" "$PARDUSM_VERI/depo/db" "$PARDUSM_VERI/depo/www"
chmod 700 "$PARDUSM_VERI/gpg"
export GNUPGHOME="$PARDUSM_VERI/gpg"

command -v reprepro >/dev/null || sudo apt-get install -y --no-install-recommends reprepro gnupg

if ! gpg --batch --list-secret-keys 2>/dev/null | grep -q '^sec'; then
    echo ">> Depo imza anahtarı üretiliyor (parolasız, yerel geliştirme için)"
    gpg --batch --passphrase '' --quick-gen-key \
        "Pardus Mobil Depo (yerel) <depo@pardusm.invalid>" ed25519 sign never
fi
gpg --batch --export > "$PARDUSM_VERI/depo/www/pardusm-depo.gpg"
gpg --batch --list-keys --keyid-format long | grep -A1 '^pub'

# Boş depoyu oluştur (dists/ dizini ve imzalı Release)
reprepro --confdir "$KOK/depo/conf" --dbdir "$PARDUSM_VERI/depo/db" \
    --outdir "$PARDUSM_VERI/depo/www" export
echo ">> Depo hazır: $PARDUSM_VERI/depo/www"
