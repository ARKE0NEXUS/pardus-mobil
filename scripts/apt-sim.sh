#!/bin/bash
# Simulates apt dependency resolution for a target device without building an
# image (no mmdebstrap, no root required); prints solver diagnostics on failure.
# Usage: ./scripts/apt-sim.sh <device>   (e.g. sdm845)
set -euo pipefail
ROOT_DIR="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
# shellcheck source=../config/pardusm.conf
source "$ROOT_DIR/config/pardusm.conf"
DEVICE="${1:?device name is required}"
# shellcheck source=/dev/null
source "$ROOT_DIR/cihazlar/$DEVICE/cihaz.conf"

ARCH="${ARCH:-${MIMARI:?}}"
RELEASE="${RELEASE:-${SURUM:?}}"
REPO="${REPO:-${DEPO:?}}"
COMPONENTS="${COMPONENTS:-${BILESENLER:?}}"
BUILD_MIRROR="${BUILD_MIRROR:-${DERLEME_AYNASI:-}}"
PM_DATA_DIR="${PARDUSM_DATA:-$PARDUSM_VERI}"
PM_REPO_BRANCH="${PARDUSM_REPO_BRANCH:-$PARDUSM_DEPO_DALI}"
DEVICE_PACKAGES="${DEVICE_PACKAGES:-${CIHAZ_PAKETLERI:-}}"
APT_PIN="${APT_PIN:-${APT_SABIT:-}}"

TMP_DIR=$(mktemp -d)
trap 'rm -rf "$TMP_DIR"' EXIT
mkdir -p "$TMP_DIR"/{lists/partial,cache/archives/partial,etc/trusted.gpg.d,etc/preferences.d}
: > "$TMP_DIR/status"
cp "$(bash "$ROOT_DIR/scripts/pardus-key.sh")" "$TMP_DIR/etc/trusted.gpg.d/pardus.gpg"
cp "$PM_DATA_DIR/depo/www/pardusm-depo.gpg" "$TMP_DIR/etc/trusted.gpg.d/pardusm.gpg"

for entry in $APT_PIN; do
    printf 'Package: %s\nPin: version %s\nPin-Priority: 1001\n\n' "${entry%%=*}" "${entry#*=}"
done > "$TMP_DIR/etc/preferences.d/pardusm-build"

B_REPO="${BUILD_MIRROR:+$BUILD_MIRROR/pardus}"
B_REPO="${B_REPO:-$REPO}"
cat > "$TMP_DIR/etc/sources.list" <<EOF
deb $B_REPO $RELEASE $COMPONENTS
deb $B_REPO $RELEASE-deb $COMPONENTS
deb file://$PM_DATA_DIR/depo/www $PM_REPO_BRANCH main
EOF

APT_OPTS=(
    -o "Dir::State=$TMP_DIR" -o "Dir::State::status=$TMP_DIR/status"
    -o "Dir::Cache=$TMP_DIR/cache" -o "Dir::Etc=$TMP_DIR/etc"
    -o "Dir::Etc::sourcelist=$TMP_DIR/etc/sources.list" -o "Dir::Etc::sourceparts=-"
    -o "Dir::Etc::TrustedParts=$TMP_DIR/etc/trusted.gpg.d"
    -o "Dir::Etc::preferencesparts=$TMP_DIR/etc/preferences.d"
    -o "APT::Architecture=$ARCH" -o "APT::Architectures=$ARCH"
    -o "Debug::NoLocking=1"
)
apt-get "${APT_OPTS[@]}" update >/dev/null

mapfile -t PACKAGES < <(
    {
        grep -hvE '^\s*(#|$)' "$ROOT_DIR"/config/paketler/*.list | awk '{print $1}'
        # shellcheck disable=SC2086
        printf '%s\n' $DEVICE_PACKAGES
    } | sort -u
)
echo ">> apt simulation ($DEVICE): ${PACKAGES[*]}"
if apt-get "${APT_OPTS[@]}" install -s -o Debug::pkgProblemResolver=yes "${PACKAGES[@]}" > "$TMP_DIR/result" 2>&1; then
    echo ">> installable: $(grep -c '^Inst ' "$TMP_DIR/result") packages"
    exit 0
fi
grep -vE '^(Inst|Conf) ' "$TMP_DIR/result" | tail -n 120
echo ">> NOT INSTALLABLE (solver trace above)" >&2
exit 1
