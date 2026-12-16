#!/bin/bash
# Verifies built application .deb files and imports them into the local repo.
# Usage: ./scripts/add-apps-to-repo.sh <pkg.deb> [...]
set -euo pipefail
ROOT_DIR="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
# shellcheck source=../config/pardusm.conf
source "$ROOT_DIR/config/pardusm.conf"
ARCH="${PARDUSM_ARCH:-${PARDUSM_MIMARI:-$MIMARI}}"
PM_DATA_DIR="${PARDUSM_DATA:-$PARDUSM_VERI}"
BRANCH="${PARDUSM_REPO_BRANCH:-${PARDUSM_DEPO_DALI:-yirmibes-mobil}}"
export GNUPGHOME="$PM_DATA_DIR/gpg"
REPREPRO=(reprepro --confdir "$ROOT_DIR/depo/conf" --dbdir "$PM_DATA_DIR/depo/db" --outdir "$PM_DATA_DIR/depo/www")
[ $# -gt 0 ] || { echo "Usage: $0 <pkg.deb> [...]" >&2; exit 2; }

for deb in "$@"; do
    pkg=$(dpkg-deb -f "$deb" Package)
    ver=$(dpkg-deb -f "$deb" Version)
    deb_arch=$(dpkg-deb -f "$deb" Architecture)
    echo ">> $pkg $ver ($deb_arch)"
    [ "$deb_arch" = "$ARCH" ] || { echo "ERROR: architecture $deb_arch, expected $ARCH" >&2; exit 1; }
    if [ -f "$ROOT_DIR/uygulamalar/$pkg/Cargo.toml" ]; then
        manifest=Cargo.toml
        expected=$(sed -n 's/^version *= *"\(.*\)"/\1/p' "$ROOT_DIR/uygulamalar/$pkg/Cargo.toml" | head -n1)
    elif [ -f "$ROOT_DIR/uygulamalar/$pkg/CMakeLists.txt" ]; then
        manifest=CMakeLists.txt
        expected=$(sed -n 's/^project([^)]*VERSION  *\([0-9][0-9.]*\).*/\1/p' "$ROOT_DIR/uygulamalar/$pkg/CMakeLists.txt" | head -n1)
    else
        echo "ERROR: $pkg not found under uygulamalar/" >&2; exit 1
    fi
    [ "$ver" = "$expected" ] || { echo "ERROR: package version $ver != $manifest version $expected" >&2; exit 1; }
    contents=$(dpkg-deb -c "$deb")
    grep -q " ./usr/bin/$pkg$" <<< "$contents" || { echo "ERROR: /usr/bin/$pkg missing from package" >&2; exit 1; }
    if awk '{print $2}' <<< "$contents" | grep -vqx 'root/root'; then
        echo "ERROR: non-root/root ownership detected inside $deb" >&2; exit 1
    fi
    "${REPREPRO[@]}" -A "$deb_arch" remove "$BRANCH" "$pkg" >/dev/null 2>&1 || true
    "${REPREPRO[@]}" includedeb "$BRANCH" "$deb"
    echo "   $pkg $ver added to repository"
done
