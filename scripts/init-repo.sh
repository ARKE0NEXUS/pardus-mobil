#!/bin/bash
# Initializes the local Pardus Mobil APT repository and signing key (one-time).
# Repository config lives in depo/conf; mutable data/keys live under /srv/pardusm.
set -euo pipefail
ROOT_DIR="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
# shellcheck source=../config/pardusm.conf
source "$ROOT_DIR/config/pardusm.conf"
PM_DATA_DIR="${PARDUSM_DATA:-$PARDUSM_VERI}"

OWNER="${SUDO_USER:-$(id -un)}"
if [ ! -d "$PM_DATA_DIR" ] || [ ! -w "$PM_DATA_DIR" ]; then
    sudo mkdir -p "$PM_DATA_DIR"
    sudo chown "$OWNER:" "$PM_DATA_DIR"
fi
mkdir -p "$PM_DATA_DIR/gpg" "$PM_DATA_DIR/depo/db" "$PM_DATA_DIR/depo/www"
chmod 700 "$PM_DATA_DIR/gpg"
export GNUPGHOME="$PM_DATA_DIR/gpg"

command -v reprepro >/dev/null || sudo apt-get install -y --no-install-recommends reprepro gnupg

if ! gpg --batch --list-secret-keys 2>/dev/null | grep -q '^sec'; then
    echo ">> Generating repository signing key (unattended local development)"
    gpg --batch --passphrase '' --quick-gen-key \
        "Pardus Mobil Depo (local) <depo@pardusm.invalid>" ed25519 sign never
fi
gpg --batch --export > "$PM_DATA_DIR/depo/www/pardusm-depo.gpg"
gpg --batch --list-keys --keyid-format long | grep -A1 '^pub'

# Initialize empty repo (dists/ and signed Release)
reprepro --confdir "$ROOT_DIR/depo/conf" --dbdir "$PM_DATA_DIR/depo/db" \
    --outdir "$PM_DATA_DIR/depo/www" export
echo ">> Repository ready: $PM_DATA_DIR/depo/www"
