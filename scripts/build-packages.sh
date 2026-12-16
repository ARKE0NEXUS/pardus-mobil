#!/bin/bash
# Builds Debian packages from paketler/<name>/ and imports them into the local repo.
# Usage: ./scripts/build-packages.sh [--check] [package ...]
#        ./scripts/build-packages.sh --deb-dir DIR [package ...]
set -euo pipefail
ROOT_DIR="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
# shellcheck source=../config/pardusm.conf
source "$ROOT_DIR/config/pardusm.conf"
PM_DATA_DIR="${PARDUSM_DATA:-$PARDUSM_VERI}"
BRANCH="${PARDUSM_REPO_BRANCH:-${PARDUSM_DEPO_DALI:-yirmibes-mobil}}"
export GNUPGHOME="$PM_DATA_DIR/gpg"
[ -f "$PM_DATA_DIR/depo/www/pardusm-depo.gpg" ] || { echo "Run ./scripts/init-repo.sh first" >&2; exit 1; }

CHECK_ONLY=0
DEB_DIR=""
case "${1:-}" in
    --check|--kontrol) CHECK_ONLY=1; shift ;;
    --deb-dir|--sadece-deb) DEB_DIR="${2:?--deb-dir DIR is required}"; shift 2; mkdir -p "$DEB_DIR" ;;
esac

REPREPRO=(reprepro --confdir "$ROOT_DIR/depo/conf" --dbdir "$PM_DATA_DIR/depo/db" --outdir "$PM_DATA_DIR/depo/www")

if [ $# -gt 0 ]; then PACKAGES=("$@"); else
    mapfile -t PACKAGES < <(find "$ROOT_DIR/paketler" -mindepth 2 -maxdepth 3 -path '*/DEBIAN/control' | awk -F/ '{print $(NF-2)}' | sort)
fi

TMP_DIR=$(mktemp -d)
trap 'rm -rf "$TMP_DIR"' EXIT

LOCAL_KNOWN="$TMP_DIR/local.txt"
{
    find "$ROOT_DIR/paketler" -mindepth 2 -maxdepth 3 -path '*/DEBIAN/control' -exec sed -n 's/^Package: //p' {} +
    cat "$ROOT_DIR"/config/dis-paketler*.conf 2>/dev/null | grep -vE '^\s*(#|$)' | awk '{print $6}'
    find "$ROOT_DIR/uygulamalar" -mindepth 2 -maxdepth 2 \( -name Cargo.toml -o -name CMakeLists.txt \) -printf '%h\n' 2>/dev/null | xargs -r -n1 basename
} | sort -u > "$LOCAL_KNOWN"

for arch in arm64 amd64; do
    PARDUSM_ARCH="$arch" bash "$ROOT_DIR/scripts/update-index.sh" >/dev/null
    sort -u "$PM_DATA_DIR/indeks/$arch/tum.txt" "$LOCAL_KNOWN" > "$TMP_DIR/known-$arch.txt"
done

check_deps() {
    local control="$1" known="$2" field group pkg found err=0
    for field in Depends Recommends Pre-Depends; do
        awk -v f="$field" 'index($0,f": ")==1{in_f=1; sub(/^[^:]*: */,""); print; next}
                           in_f&&/^ /{print; next} {in_f=0}' "$control" | tr '\n' ' ' | tr ',' '\n' |
        while IFS= read -r group; do
            group=$(printf '%s' "$group" | sed 's/([^)]*)//g; s/\[[^]]*\]//g')
            [ -z "${group// /}" ] && continue
            found=0
            for pkg in $(printf '%s' "$group" | tr '|' ' '); do
                pkg=${pkg%%:*}
                grep -qxF "$pkg" "$known" && { found=1; break; }
            done
            [ $found -eq 1 ] || { echo "   ERROR: $field missing from archive: $group" >&2; echo x; }
        done
    done | grep -q x && err=1
    return $err
}

for name in "${PACKAGES[@]}"; do
    [ -f "$ROOT_DIR/paketler/$name/DEBIAN/control" ] || { echo "ERROR: paketler/$name/DEBIAN/control not found" >&2; exit 1; }
    case "$name" in
        *-amd64|*-amd64-*) target_arch=amd64 ;;
        *) target_arch=arm64 ;;
    esac
    check_deps "$ROOT_DIR/paketler/$name/DEBIAN/control" "$TMP_DIR/known-$target_arch.txt" \
        || { echo "ERROR: unresolved dependencies in $name ($target_arch)" >&2; exit 1; }
done
echo ">> Dependencies verified (${#PACKAGES[@]} packages)"
[ $CHECK_ONLY -eq 1 ] && exit 0

generate_docs() {
    local name="$1" tree="$2" ver maint git_date doc_dir="$2/usr/share/doc/$1"
    ver=$(sed -n 's/^Version: //p' "$tree/DEBIAN/control")
    maint=$(sed -n 's/^Maintainer: //p' "$tree/DEBIAN/control")
    mkdir -p "$doc_dir"
    cat > "$doc_dir/copyright" <<EOF
Format: https://www.debian.org/doc/packaging-manuals/copyright-format/1.0/
Upstream-Name: $name
Upstream-Contact: $maint
Source: https://github.com/ARKE0NEXUS/pardus-mobil

Files: *
Copyright: 2026 Pardus Mobil Developers
License: GPL-3.0-or-later

License: GPL-3.0-or-later
 This program is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.
 .
 This program is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.
 .
 On Debian systems, the complete text of the GNU General Public
 License version 3 can be found in "/usr/share/common-licenses/GPL-3".
EOF
    git_date=""
    if git -C "$ROOT_DIR" rev-parse >/dev/null 2>&1; then
        git_date=$(git -C "$ROOT_DIR" log -1 --format=%aD -- "paketler/$name" 2>/dev/null || true)
    fi
    [ -n "$git_date" ] || git_date=$(LC_ALL=C date -R -d "@${SOURCE_DATE_EPOCH:-$(date +%s)}")
    {
        echo "$name ($ver) $BRANCH; urgency=medium"
        echo
        if [ -n "$(git -C "$ROOT_DIR" log -1 --format=%h -- "paketler/$name" 2>/dev/null)" ]; then
            git -C "$ROOT_DIR" log --format='  * %s' -- "paketler/$name" | head -50
        else
            echo "  * Release $ver."
        fi
        echo
        echo " -- $maint  $git_date"
    } > "$doc_dir/changelog"
    gzip -9n "$doc_dir/changelog"
    chmod 0644 "$doc_dir/copyright" "$doc_dir/changelog.gz"
}

for name in "${PACKAGES[@]}"; do
    SRC="$ROOT_DIR/paketler/$name"
    echo ">> $name"
    TREE="$TMP_DIR/$name"
    cp -r "$SRC" "$TREE"
    find "$TREE" -type d -exec chmod 0755 {} +
    find "$TREE" -type f -exec chmod 0644 {} +
    for maint_script in preinst postinst prerm postrm config; do
        [ -f "$TREE/DEBIAN/$maint_script" ] && chmod 0755 "$TREE/DEBIAN/$maint_script"
    done
    for exec_dir in usr/bin usr/sbin usr/libexec usr/lib/pardusm \
                    etc/kernel/postinst.d etc/kernel/postrm.d etc/initramfs/post-update.d; do
        [ -d "$TREE/$exec_dir" ] && find "$TREE/$exec_dir" -type f -exec chmod 0755 {} +
    done
    if [ "$name" = pardusm-archive-keyring ]; then
        install -Dm644 "$PM_DATA_DIR/depo/www/pardusm-depo.gpg" "$TREE/usr/share/keyrings/pardusm-depo.gpg"
    fi
    generate_docs "$name" "$TREE"
    find "$TREE" -name '*.nmconnection' -exec chmod 0600 {} +
    if grep -rlI $'\r' "$TREE" >/dev/null 2>&1; then
        echo "ERROR: CRLF line endings found inside $name:" >&2
        grep -rlI $'\r' "$TREE" >&2
        exit 1
    fi
    DEB="$TMP_DIR/${name}.deb"
    dpkg-deb --root-owner-group -Zxz --build "$TREE" "$DEB" >/dev/null
    VER=$(dpkg-deb -f "$DEB" Version)
    if [ -n "$DEB_DIR" ]; then
        cp "$DEB" "$DEB_DIR/${name}_${VER}_all.deb"
        echo "   $DEB_DIR/${name}_${VER}_all.deb"
        continue
    fi
    "${REPREPRO[@]}" remove "$BRANCH" "$name" >/dev/null 2>&1 || true
    "${REPREPRO[@]}" includedeb "$BRANCH" "$DEB"
    echo "   $name $VER added to repository"
done

[ -n "$DEB_DIR" ] && exit 0
echo ">> Repository contents:"
"${REPREPRO[@]}" list "$BRANCH"
