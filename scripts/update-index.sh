#!/bin/bash
# Downloads and verifies package indexes from Pardus + local Pardus Mobil repos:
#   $PARDUSM_DATA/indeks/$ARCH/tum.txt   (Package + Provides names, one per line)
# Usage: [PARDUSM_ARCH=arm64|amd64] ./scripts/update-index.sh [--force]
set -euo pipefail
ROOT_DIR="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
# shellcheck source=../config/pardusm.conf
source "$ROOT_DIR/config/pardusm.conf"

ARCH="${PARDUSM_ARCH:-${PARDUSM_MIMARI:-${MIMARI:?}}}"
RELEASE="${RELEASE:-${SURUM:?}}"
REPO="${REPO:-${DEPO:?}}"
COMPONENTS="${COMPONENTS:-${BILESENLER:?}}"
BUILD_MIRROR="${BUILD_MIRROR:-${DERLEME_AYNASI:-}}"
PM_DATA_DIR="${PARDUSM_DATA:-$PARDUSM_VERI}"
PM_REPO_BRANCH="${PARDUSM_REPO_BRANCH:-$PARDUSM_DEPO_DALI}"
KEY_FPR="${PARDUS_KEY_FPR:-$PARDUS_ANAHTAR_PARMAK}"

INDEX_DIR="$PM_DATA_DIR/indeks/$ARCH"
mkdir -p "$INDEX_DIR"
MIRROR_URL="${BUILD_MIRROR:+$BUILD_MIRROR/pardus}"
MIRROR_URL="${MIRROR_URL:-$REPO}"

# Reuse cache if fresher than 6 hours unless --force is passed
if [ "${1:-}" != "--force" ] && [ "${1:-}" != "--zorla" ] \
   && [ -n "$(find "$INDEX_DIR" -maxdepth 1 -name "$RELEASE-deb-main.gz" -mmin -360 2>/dev/null)" ]; then
    :
else
    command -v gpgv >/dev/null || { echo "ERROR: gpgv not found" >&2; exit 1; }
    KEYRING=$(bash "$ROOT_DIR/scripts/pardus-key.sh")
    TMP_DIR=$(mktemp -d)
    trap 'rm -rf "$TMP_DIR"' EXIT
    for suite in "$RELEASE" "$RELEASE-deb"; do
        curl -fsSL "$MIRROR_URL/dists/$suite/InRelease" -o "$TMP_DIR/$suite.InRelease"
        gpgv --keyring "$KEYRING" --status-fd 3 --output "$TMP_DIR/$suite.Release" "$TMP_DIR/$suite.InRelease" \
            3>"$TMP_DIR/$suite.status" 2>/dev/null \
            || { echo "ERROR: invalid signature on Pardus $suite InRelease" >&2; exit 1; }
        awk -v p="$KEY_FPR" '$1=="[GNUPG:]" && $2=="VALIDSIG" && ($3==p || $12==p){ok=1} END{exit !ok}' \
            "$TMP_DIR/$suite.status" \
            || { echo "ERROR: Pardus $suite InRelease was not signed by key $KEY_FPR" >&2; exit 1; }
        for comp in $COMPONENTS; do
            REL_PATH="$comp/binary-$ARCH/Packages.gz"
            EXPECTED_SHA=$(awk -v p="$REL_PATH" '/^SHA256:/{f=1;next} /^[^ ]/{f=0} f&&$3==p{print $1; exit}' "$TMP_DIR/$suite.Release")
            [ -n "$EXPECTED_SHA" ] || { echo "ERROR: $REL_PATH missing in $suite Release" >&2; exit 1; }
            curl -fsSL "$MIRROR_URL/dists/$suite/$REL_PATH" -o "$INDEX_DIR/$suite-$comp.gz.new"
            echo "$EXPECTED_SHA  $INDEX_DIR/$suite-$comp.gz.new" | sha256sum -c --quiet - \
                || { rm -f "$INDEX_DIR/$suite-$comp.gz.new"; echo "ERROR: SHA256 mismatch for $suite/$comp ($ARCH)" >&2; exit 1; }
            mv "$INDEX_DIR/$suite-$comp.gz.new" "$INDEX_DIR/$suite-$comp.gz"
        done
    done
fi

PM_PACKAGES="$PM_DATA_DIR/depo/www/dists/$PM_REPO_BRANCH/main/binary-$ARCH/Packages.gz"
if [ -f "$PM_PACKAGES" ]; then
    cp "$PM_PACKAGES" "$INDEX_DIR/pardusm-main.gz"
else
    rm -f "$INDEX_DIR/pardusm-main.gz"
fi

zcat "$INDEX_DIR"/*.gz | awk '
    /^Package: /  {print $2}
    /^Provides: / {sub(/^Provides: /,""); n=split($0,a,/, */); for(i=1;i<=n;i++){split(a[i],b," "); print b[1]}}
' | sort -u > "$INDEX_DIR/tum.txt.new"
mv "$INDEX_DIR/tum.txt.new" "$INDEX_DIR/tum.txt"

# Keep top-level symlink/copy for default arm64 callers
if [ "$ARCH" = "arm64" ]; then
    cp "$INDEX_DIR/tum.txt" "$PM_DATA_DIR/indeks/tum.txt"
    cp "$INDEX_DIR/$RELEASE-main.gz" "$PM_DATA_DIR/indeks/$RELEASE-main.gz" 2>/dev/null || true
    cp "$INDEX_DIR/$RELEASE-deb-main.gz" "$PM_DATA_DIR/indeks/$RELEASE-deb-main.gz" 2>/dev/null || true
fi
echo "Index ($ARCH): $(wc -l < "$INDEX_DIR/tum.txt") package names ($INDEX_DIR/tum.txt)"
