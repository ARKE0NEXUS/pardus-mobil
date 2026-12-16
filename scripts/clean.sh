#!/bin/bash
# Inspects or cleans Pardus Mobil build scratch/output directories without
# touching the local APT repository or signing keys.
# Usage:
#   ./scripts/clean.sh                 Show disk usage
#   ./scripts/clean.sh --work          Remove scratch workdirs (/srv/pardusm/is)
#   ./scripts/clean.sh --out <device>  Remove build outputs for <device>
set -euo pipefail
ROOT_DIR="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
# shellcheck source=../config/pardusm.conf
source "$ROOT_DIR/config/pardusm.conf"
PM_DATA_DIR="${PARDUSM_DATA:-$PARDUSM_VERI}"

show_usage() {
    echo "== $PM_DATA_DIR"
    sudo du -sh "$PM_DATA_DIR"/* 2>/dev/null | sed 's/^/  /'
    [ -d "$PM_DATA_DIR/cikti" ] && sudo du -sh "$PM_DATA_DIR"/cikti/* 2>/dev/null | sed 's/^/  /'
    if [ -d /mnt/c ]; then
        echo "== Windows C: free space: $(( $(df --output=avail -k /mnt/c | tail -n1) / 1024 )) MB"
    fi
}

is_mounted() { mountpoint -q "$1" 2>/dev/null || findmnt -rno TARGET | grep -q "^$1"; }

case "${1:-}" in
    "")
        show_usage
        ;;
    --work|--is)
        for rootfs_dir in "$PM_DATA_DIR"/is/*/rootfs; do
            [ -d "$rootfs_dir" ] || continue
            if is_mounted "$rootfs_dir"; then
                echo "ERROR: $rootfs_dir is mounted (a build may still be running)" >&2
                exit 1
            fi
        done
        sudo rm -rf "$PM_DATA_DIR/is"
        sudo fstrim / 2>/dev/null || true
        echo "Removed: $PM_DATA_DIR/is"
        show_usage
        ;;
    --out|--cikti)
        DEV="${2:?device name is required}"
        [[ "$DEV" =~ ^[a-z0-9-]+$ ]] || { echo "ERROR: invalid device name: $DEV" >&2; exit 1; }
        sudo rm -rf "$PM_DATA_DIR/cikti/$DEV"
        sudo fstrim / 2>/dev/null || true
        echo "Removed: $PM_DATA_DIR/cikti/$DEV"
        show_usage
        ;;
    *)
        echo "Usage: clean.sh [--work | --out <device>]" >&2
        exit 2
        ;;
esac
