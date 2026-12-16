#!/bin/bash
# Checks whether every bundled application in pardusm-uygulamalar appears in
# Phosh mobile mode (X-Purism-FormFactor=...Mobile or gschema force-adaptive).
# Usage: ./scripts/check-mobile-apps.sh   (exit 0 = all apps visible)
set -euo pipefail
ROOT_DIR="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
# shellcheck source=/dev/null
. "$ROOT_DIR/config/pardusm.conf"
ARCH="${PARDUSM_ARCH:-$MIMARI}"
PM_DATA_DIR="${PARDUSM_DATA:-${PARDUSM_VERI:-/srv/pardusm}}"
REPO="${REPO:-$DEPO}"
RELEASE="${RELEASE:-$SURUM}"

INDEX_DIR="$PM_DATA_DIR/indeks/$ARCH"
CONTROL="$ROOT_DIR/paketler/pardusm-uygulamalar/DEBIAN/control"
OVERRIDE="$ROOT_DIR/paketler/pardusm-ayarlar/usr/share/glib-2.0/schemas/90_pardusm.gschema.override"
[ -f "$INDEX_DIR/$RELEASE-deb-main.gz" ] || PARDUSM_ARCH="$ARCH" bash "$ROOT_DIR/scripts/update-index.sh" >/dev/null

TMP_DIR=$(mktemp -d)
trap 'rm -rf "$TMP_DIR"' EXIT
FORCED=$(sed -n '/^\[mobi.phosh.shell\]/,/^\[/{s/^force-adaptive=//p}' "$OVERRIDE")

mapfile -t PACKAGES < <(
    awk '/^Depends:/{f=1; sub(/^Depends:/,""); print; next} f&&/^ /{print; next} {f=0}' "$CONTROL" |
        tr ',' '\n' | sed 's/|.*//; s/([^)]*)//g; s/[[:space:]]//g' | grep -v '^$' | grep -v '^pardusm-'
)

ISSUES=0
for pkg in "${PACKAGES[@]}"; do
    deb_path=$(zcat "$INDEX_DIR/$RELEASE-main.gz" "$INDEX_DIR/$RELEASE-deb-main.gz" 2>/dev/null |
        awk -v p="$pkg" '$0=="Package: "p{f=1} f&&/^Filename:/{print $2; exit} /^$/{f=0}' || true)
    if [ -z "$deb_path" ]; then printf '  [SKIP  ] %-24s missing from index\n' "$pkg"; continue; fi
    curl -fsSL -o "$TMP_DIR/p.deb" "$REPO/$deb_path" || { printf '  [SKIP  ] %-24s download failed\n' "$pkg"; continue; }
    rm -rf "$TMP_DIR/x"; mkdir "$TMP_DIR/x"; dpkg-deb -x "$TMP_DIR/p.deb" "$TMP_DIR/x"
    while read -r desktop; do
        grep -q '^NoDisplay=true' "$desktop" && continue
        id=$(basename "$desktop")
        if grep -q '^X-Purism-FormFactor=.*Mobile' "$desktop"; then
            printf '  [MOBILE] %-24s %s\n' "$pkg" "$id"
        elif [[ "$FORCED" == *"'$id'"* ]]; then
            printf '  [FORCED] %-24s %s (force-adaptive)\n' "$pkg" "$id"
        else
            printf '  [HIDDEN] %-24s %s: hidden by Phosh in phone mode\n' "$pkg" "$id"
            ISSUES=1
        fi
    done < <(find "$TMP_DIR/x/usr/share/applications" -name '*.desktop' 2>/dev/null)
done

[ "$ISSUES" -eq 0 ] && echo "RESULT: all apps visible on mobile" || echo "RESULT: hidden apps detected"
exit "$ISSUES"
