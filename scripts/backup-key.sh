#!/bin/bash
# Symmetrically encrypts (backup) or restores the Pardus Mobil repository signing key.
# Store offline backups outside the build host. See docs/DEPO-ANAHTARI.md.
# Usage:
#   ./scripts/backup-key.sh backup  <file.gpg>
#   ./scripts/backup-key.sh restore <file.gpg>
set -euo pipefail
ROOT_DIR="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
# shellcheck source=../config/pardusm.conf
source "$ROOT_DIR/config/pardusm.conf"
PM_DATA_DIR="${PARDUSM_DATA:-$PARDUSM_VERI}"
export GNUPGHOME="$PM_DATA_DIR/gpg"

ACTION="${1:-}"
FILE="${2:-}"
[ -n "$FILE" ] || { echo "Usage: $0 backup|restore <file.gpg>" >&2; exit 2; }

case "$ACTION" in
    backup|yedekle)
        [ -e "$FILE" ] && { echo "ERROR: $FILE already exists; refusing to overwrite" >&2; exit 1; }
        FPR=$(gpg --batch --with-colons --list-secret-keys | awk -F: '/^fpr:/{print $10; exit}')
        [ -n "$FPR" ] || { echo "ERROR: no secret key found (run ./scripts/init-repo.sh first)" >&2; exit 1; }
        echo ">> Backing up key $FPR. You will be prompted for an encryption passphrase."
        umask 077
        gpg --batch --armor --export-secret-keys "$FPR" \
            | gpg --symmetric --cipher-algo AES256 --pinentry-mode loopback --output "$FILE"
        echo ">> Backup saved: $FILE"
        echo "   Fingerprint: $FPR"
        ;;
    restore|geri-yukle)
        [ -f "$FILE" ] || { echo "ERROR: $FILE not found" >&2; exit 1; }
        mkdir -p "$GNUPGHOME"
        chmod 700 "$GNUPGHOME"
        gpg --pinentry-mode loopback --decrypt "$FILE" | gpg --batch --import
        gpg --batch --export > "$PM_DATA_DIR/depo/www/pardusm-depo.gpg"
        gpg --batch --list-secret-keys --keyid-format long
        ;;
    *)
        echo "Usage: $0 backup|restore <file.gpg>" >&2
        exit 2
        ;;
esac
