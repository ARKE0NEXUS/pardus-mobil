#!/bin/bash
# Verifies the pinned Pardus archive signing key (fingerprint check; never uses
# unverified TOFU downloads) and prints a world-readable path for apt/_apt.
set -euo pipefail
ROOT_DIR="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
# shellcheck source=../config/pardusm.conf
source "$ROOT_DIR/config/pardusm.conf"
PM_DATA_DIR="${PARDUSM_DATA:-$PARDUSM_VERI}"
KEY_FPR="${PARDUS_KEY_FPR:-$PARDUS_ANAHTAR_PARMAK}"

KEY_SRC="$ROOT_DIR/depo/dis-anahtarlar/pardus.gpg"
[ -s "$KEY_SRC" ] || { echo "ERROR: Pardus archive key not found: $KEY_SRC" >&2; exit 1; }
command -v gpg >/dev/null || { echo "ERROR: gpg not found" >&2; exit 1; }

FOUND_FPR=$(gpg --batch --with-colons --show-keys "$KEY_SRC" 2>/dev/null \
    | awk -F: '$1=="pub"{p=1} $1=="sub"{p=0} p&&$1=="fpr"{print $10}')
[ "$FOUND_FPR" = "$KEY_FPR" ] \
    || { echo "ERROR: $KEY_SRC fingerprint mismatch (expected: $KEY_FPR, found: $FOUND_FPR)" >&2; exit 1; }

# mmdebstrap runs apt as _apt, which cannot traverse restrictive checkout paths
# like 0750 /home/runner; copy the verified key to a world-readable directory.
KEY_DEST_DIR="$PM_DATA_DIR/anahtar"
install -d -m 0755 "$KEY_DEST_DIR"
install -m 0644 "$KEY_SRC" "$KEY_DEST_DIR/pardus.gpg"
echo "$KEY_DEST_DIR/pardus.gpg"
