#!/bin/bash
# Bumps the version of a Pardus Mobil Debian package in DEBIAN/control.
# Usage: ./scripts/bump-version.sh <package> [patch|minor|major]  (default: patch)
#   0.1.0 -> patch: 0.1.1, minor: 0.2.0, major: 1.0.0
set -euo pipefail
ROOT_DIR="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
PKG="${1:?Usage: bump-version.sh <package> [patch|minor|major]}"
KIND="${2:-patch}"
CONTROL="$ROOT_DIR/paketler/$PKG/DEBIAN/control"
[ -f "$CONTROL" ] || { echo "ERROR: $CONTROL not found" >&2; exit 1; }

OLD_VER=$(sed -n 's/^Version: //p' "$CONTROL")
IFS=. read -r MAJOR MINOR PATCH <<< "${OLD_VER%%[-+~]*}"
case "$KIND" in
    patch|yama)   PATCH=$((PATCH + 1)) ;;
    minor|kucuk)  MINOR=$((MINOR + 1)); PATCH=0 ;;
    major|buyuk)  MAJOR=$((MAJOR + 1)); MINOR=0; PATCH=0 ;;
    *) echo "ERROR: bump kind must be patch|minor|major" >&2; exit 1 ;;
esac
NEW_VER="$MAJOR.$MINOR.$PATCH"
sed -i "s/^Version: .*/Version: $NEW_VER/" "$CONTROL"
echo "$PKG: $OLD_VER -> $NEW_VER"
