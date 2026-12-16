#!/bin/bash
# Packages a compiled application binary under uygulamalar/<name>/ into a .deb.
# Usage: ./scripts/package-app.sh <name> <binary> <out-dir> [arch] [license-dir]
set -euo pipefail
ROOT_DIR="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
APP="${1:?application name is required}"
BIN="${2:?compiled binary path is required}"
OUT_DIR="${3:?output directory is required}"
APP_DIR="$ROOT_DIR/uygulamalar/$APP"
[ -f "$APP_DIR/Cargo.toml" ] || [ -f "$APP_DIR/CMakeLists.txt" ] \
    || { echo "ERROR: Cargo.toml or CMakeLists.txt not found in $APP_DIR" >&2; exit 1; }
[ -f "$APP_DIR/paket.conf" ] || { echo "ERROR: $APP_DIR/paket.conf not found" >&2; exit 1; }
[ -x "$BIN" ] || { echo "ERROR: $BIN is not executable" >&2; exit 1; }

ARCH="${4:-}"
LICENSE_DIR="${5:-}"
if [ -z "$ARCH" ]; then
    case "$(file -b "$BIN")" in
        *aarch64*) ARCH=arm64 ;;
        *x86-64*)  ARCH=amd64 ;;
        *) echo "ERROR: could not detect architecture from ELF binary: $(file -b "$BIN")" >&2; exit 1 ;;
    esac
fi

if [ -f "$APP_DIR/Cargo.toml" ]; then
    VERSION=$(sed -n 's/^version *= *"\(.*\)"/\1/p' "$APP_DIR/Cargo.toml" | head -n1)
else
    VERSION=$(sed -n 's/^project([^)]*VERSION  *\([0-9][0-9.]*\).*/\1/p' "$APP_DIR/CMakeLists.txt" | head -n1)
fi
[ -n "$VERSION" ] || { echo "ERROR: could not determine version for $APP" >&2; exit 1; }

# shellcheck source=/dev/null
source "$APP_DIR/paket.conf"
DESC_SHORT="${DESCRIPTION_SHORT:-${ACIKLAMA_KISA:?}}"
DESC_LONG="${DESCRIPTION_LONG:-${ACIKLAMA_UZUN:?}}"

dep5_license_expr() {
    local expr="${1:-?}"
    [ "$expr" = "?" ] && { echo "unknown"; return; }
    expr="${expr//\// or }"
    expr="${expr// OR / or }"
    expr="${expr// AND / and }"
    expr="${expr// WITH / with }"
    echo "$expr"
}

license_tokens() {
    local expr="${1:-?}" tok
    [ "$expr" = "?" ] && return 0
    expr="${expr//\// }"; expr="${expr//(/ }"; expr="${expr//)/ }"
    for tok in $expr; do
        case "$tok" in OR|AND|WITH|or|and|with) ;; *) echo "$tok" ;; esac
    done
}

emit_license_paragraph() {
    local id="$1" dir="$2" marker="" match=""
    printf '\nLicense: %s\n' "$id"
    case "$id" in
        MIT)
            sed 's/^$/./; s/^/ /' <<'MIT'
Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in
all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
MIT
            return ;;
        Apache-2.0)
            echo ' On Debian systems, the complete text of the Apache License, Version 2.0'
            echo ' can be found in "/usr/share/common-licenses/Apache-2.0".'
            return ;;
        Unlicense) marker="free and unencumbered software" ;;
        Unicode-*) marker="UNICODE" ;;
        Zlib) marker="provided 'as-is'" ;;
        BSD-*) marker="Redistribution and use in source and binary forms" ;;
        ISC|0BSD) marker="Permission to use, copy, modify, and/or distribute" ;;
        LLVM-exception) marker="LLVM Exceptions to the Apache 2.0 License" ;;
    esac
    if [ -n "$marker" ]; then
        match=$(grep -l -i -F -- "$marker" "$dir"/*-*.* 2>/dev/null | grep -vE '/(crates|crateler)\.tsv$' | head -n1 || true)
    fi
    if [ -n "$match" ]; then
        if [ "$id" = LLVM-exception ]; then
            sed -n '/LLVM Exceptions to the Apache 2.0 License/,$p' "$match"
        else
            cat "$match"
        fi | sed 's/[[:space:]]*$//; s/^$/./; s/^/ /'
    else
        echo " Full text: https://spdx.org/licenses/$id.html"
    fi
}

TMP_DIR=$(mktemp -d)
trap 'rm -rf "$TMP_DIR"' EXIT
PKG_ROOT="$TMP_DIR/$APP"
install -Dm755 "$BIN" "$PKG_ROOT/usr/bin/$APP"

CONFFILES=()
for f in "$APP_DIR"/veri/*; do
    [ -f "$f" ] || continue
    case "$f" in
        *.desktop) install -Dm644 "$f" "$PKG_ROOT/usr/share/applications/${f##*/}" ;;
        *.policy)  install -Dm644 "$f" "$PKG_ROOT/usr/share/polkit-1/actions/${f##*/}" ;;
        *.svg)     install -Dm644 "$f" "$PKG_ROOT/usr/share/icons/hicolor/scalable/apps/${f##*/}" ;;
        *.service) install -Dm644 "$f" "$PKG_ROOT/usr/lib/systemd/system/${f##*/}" ;;
        *.rules)   install -Dm644 "$f" "$PKG_ROOT/usr/share/polkit-1/rules.d/${f##*/}" ;;
        *.pam)
            pam_name="$(basename "$f" .pam)"
            install -Dm644 "$f" "$PKG_ROOT/etc/pam.d/$pam_name"
            CONFFILES+=("/etc/pam.d/$pam_name") ;;
        *)         install -Dm755 "$f" "$PKG_ROOT/usr/libexec/${f##*/}" ;;
    esac
done

for f in "$APP_DIR"/veri/autostart/*.desktop; do
    [ -f "$f" ] || continue
    install -Dm644 "$f" "$PKG_ROOT/etc/xdg/autostart/${f##*/}"
    CONFFILES+=("/etc/xdg/autostart/${f##*/}")
done

install -Dm644 /dev/stdin "$PKG_ROOT/usr/share/doc/$APP/copyright" <<EOF
Format: https://www.debian.org/doc/packaging-manuals/copyright-format/1.0/
Upstream-Name: $APP
Source: https://github.com/ARKE0NEXUS/pardus-mobil

Files: *
Copyright: 2026 Pardus Mobil Developers
License: GPL-3.0-or-later
 On Debian systems, the complete text of the GNU General Public
 License version 3 can be found in "/usr/share/common-licenses/GPL-3".
EOF

STATIC_BUILT_USING=""
if [ -n "$LICENSE_DIR" ]; then
    CRATE_TSV="$LICENSE_DIR/crates.tsv"
    [ -s "$CRATE_TSV" ] || CRATE_TSV="$LICENSE_DIR/crateler.tsv"
    [ -s "$CRATE_TSV" ] || { echo "ERROR: crate license table missing in $LICENSE_DIR" >&2; exit 1; }
    declare -A LICENSE_IDS=() SOURCE_REFS=()
    while IFS=$'\t' read -r crate ver lic authors src_pkg src_ver; do
        [ "$authors" = - ] && authors=""
        printf '\nFiles: rust-crate/%s-%s/*\nCopyright: %s\nLicense: %s\nComment: Statically linked Rust crate from Debian/Pardus source package %s %s\n' \
            "$crate" "$ver" "${authors:-$crate authors}" "$(dep5_license_expr "$lic")" "$src_pkg" "$src_ver"
        for tok in $(license_tokens "$lic"); do LICENSE_IDS[$tok]=1; done
        [ "$src_pkg" = "?" ] || SOURCE_REFS["$src_pkg (= $src_ver)"]=1
    done < "$CRATE_TSV" >> "$PKG_ROOT/usr/share/doc/$APP/copyright"
    for tok in $(printf '%s\n' "${!LICENSE_IDS[@]}" | sort); do
        emit_license_paragraph "$tok" "$LICENSE_DIR"
    done >> "$PKG_ROOT/usr/share/doc/$APP/copyright"
    STATIC_BUILT_USING=$(printf '%s\n' "${!SOURCE_REFS[@]}" | sort | paste -sd, - | sed 's/,/, /g')
fi

INST_SIZE=$(du -sk "$PKG_ROOT" | cut -f1)
mkdir -p "$PKG_ROOT/DEBIAN"
if [ ${#CONFFILES[@]} -gt 0 ]; then printf '%s\n' "${CONFFILES[@]}" > "$PKG_ROOT/DEBIAN/conffiles"; fi
{
    echo "Package: $APP"
    echo "Version: $VERSION"
    echo "Architecture: $ARCH"
    echo "Maintainer: Pardus Mobil <depo@pardusm.invalid>"
    echo "Section: ${SECTION:-utils}"
    echo "Priority: optional"
    echo "Installed-Size: $INST_SIZE"
    if [ -n "$STATIC_BUILT_USING" ]; then echo "Static-Built-Using: $STATIC_BUILT_USING"; fi
    echo "Depends: $DEPENDS"
    echo "Description: $DESC_SHORT"
    printf '%s\n' "$DESC_LONG" | sed 's/^/ /'
} > "$PKG_ROOT/DEBIAN/control"

mkdir -p "$OUT_DIR"
DEB="$OUT_DIR/${APP}_${VERSION}_${ARCH}.deb"
dpkg-deb --root-owner-group -Zxz --build "$PKG_ROOT" "$DEB" >/dev/null
echo "$DEB"
