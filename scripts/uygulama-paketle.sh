#!/bin/bash
# uygulamalar/<ad>/ altındaki derlenmiş bir Rust uygulamasını .deb yapar.
# Kullanım: ./scripts/uygulama-paketle.sh <ad> <derlenmiş-ikili> <çıktı-dizini> [mimari] [lisans-dizini]
#   mimari verilmezse ikilinin ELF başlığından bulunur (arm64 / amd64).
#   lisans-dizini: uygulama-chroot-derle.sh'nin crate lisans izi (crateler.tsv + lisans
#   dosyaları); verilirse copyright'a crate bildirimleri, control'e Static-Built-Using.
# Sürüm Cargo.toml'dan ya da CMakeLists.txt'teki project(VERSION)'dan, bağımlılıklar uygulamalar/<ad>/paket.conf'tan okunur.
set -euo pipefail
KOK="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
AD="${1:?uygulama adı}"; IKILI="${2:?derlenmiş ikili}"; CIKTI="${3:?çıktı dizini}"
U="$KOK/uygulamalar/$AD"
[ -f "$U/Cargo.toml" ] || [ -f "$U/CMakeLists.txt" ] || { echo "HATA: $U altında Cargo.toml ya da CMakeLists.txt yok"; exit 1; }
[ -f "$U/paket.conf" ] || { echo "HATA: $U/paket.conf yok"; exit 1; }
[ -x "$IKILI" ] || { echo "HATA: $IKILI çalıştırılabilir değil"; exit 1; }

MIMARI="${4:-}"
LISANS="${5:-}"
if [ -z "$MIMARI" ]; then
    case "$(file -b "$IKILI")" in
        *aarch64*) MIMARI=arm64 ;;
        *x86-64*) MIMARI=amd64 ;;
        *) echo "HATA: ikilinin mimarisi anlaşılamadı: $(file -b "$IKILI")"; exit 1 ;;
    esac
fi
if [ -f "$U/Cargo.toml" ]; then
    SURUM=$(sed -n 's/^version *= *"\(.*\)"/\1/p' "$U/Cargo.toml" | head -n1)
else
    # project(ad VERSION x.y.z …)
    SURUM=$(sed -n 's/^project([^)]*VERSION  *\([0-9][0-9.]*\).*/\1/p' "$U/CMakeLists.txt" | head -n1)
fi
[ -n "$SURUM" ] || { echo "HATA: $AD için sürüm bulunamadı (Cargo.toml version / CMake project VERSION)"; exit 1; }
# shellcheck source=/dev/null
source "$U/paket.conf"   # DEPENDS, ACIKLAMA_KISA, ACIKLAMA_UZUN, SECTION

# --- crate lisansları (DEP-5) ---------------------------------------------------
# SPDX ifadesi -> DEP-5 ("MIT OR Apache-2.0" / "MIT/Apache-2.0" -> "MIT or Apache-2.0")
lisans_ifadesi() {
    local s="${1:-?}"
    [ "$s" = "?" ] && { echo "unknown"; return; }
    s="${s//\// or }"; s="${s// OR / or }"; s="${s// AND / and }"; s="${s// WITH / with }"
    echo "$s"
}
# İfadedeki lisans kimlikleri (her biri bir satır)
lisans_kimlikleri() {
    local s="${1:-?}"
    [ "$s" = "?" ] && return 0
    s="${s//\// }"; s="${s//(/ }"; s="${s//)/ }"
    for k in $s; do
        case "$k" in OR|AND|WITH|or|and|with) ;; *) echo "$k" ;; esac
    done
}
# Lisansın tam metni (DEP-5 bağımsız paragraf). MIT gömülü, Apache-2.0 Debian'da
# hazır; ötekiler crate'lerin kendi lisans dosyalarından, yoksa SPDX adresi.
lisans_metni() {
    local k="$1" dizin="$2" ibare="" dosya=""
    printf '\nLicense: %s\n' "$k"
    case "$k" in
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
        Unlicense) ibare="free and unencumbered software" ;;
        Unicode-*) ibare="UNICODE" ;;
        Zlib) ibare="provided 'as-is'" ;;
        BSD-*) ibare="Redistribution and use in source and binary forms" ;;
        ISC|0BSD) ibare="Permission to use, copy, modify, and/or distribute" ;;
        LLVM-exception) ibare="LLVM Exceptions to the Apache 2.0 License" ;;
    esac
    if [ -n "$ibare" ]; then
        dosya=$(grep -l -i -F -- "$ibare" "$dizin"/*-*.* 2>/dev/null | grep -v '/crateler\.tsv$' | head -n1 || true)
    fi
    if [ -n "$dosya" ]; then
        if [ "$k" = LLVM-exception ]; then
            # Apache-2.0 metninden sonra gelen istisna bölümü
            sed -n '/LLVM Exceptions to the Apache 2.0 License/,$p' "$dosya"
        else
            cat "$dosya"
        fi | sed 's/[[:space:]]*$//; s/^$/./; s/^/ /'
    else
        echo " Tam metin: https://spdx.org/licenses/$k.html"
    fi
}

GECICI=$(mktemp -d); trap 'rm -rf "$GECICI"' EXIT
A="$GECICI/$AD"
install -Dm755 "$IKILI" "$A/usr/bin/$AD"
# veri/ altındaki dosyaların yerleri dosya türüne göre (/etc altındakiler conffile)
KONFFILES=()
for f in "$U"/veri/*; do
    [ -f "$f" ] || continue
    case "$f" in
        *.desktop) install -Dm644 "$f" "$A/usr/share/applications/${f##*/}" ;;
        *.policy)  install -Dm644 "$f" "$A/usr/share/polkit-1/actions/${f##*/}" ;;
        *.svg)     install -Dm644 "$f" "$A/usr/share/icons/hicolor/scalable/apps/${f##*/}" ;;
        *.service) install -Dm644 "$f" "$A/usr/lib/systemd/system/${f##*/}" ;;
        *.rules)   install -Dm644 "$f" "$A/usr/share/polkit-1/rules.d/${f##*/}" ;;
        *.pam)     p="$(basename "$f" .pam)"
                   install -Dm644 "$f" "$A/etc/pam.d/$p"
                   KONFFILES+=("/etc/pam.d/$p") ;;
        *)         install -Dm755 "$f" "$A/usr/libexec/${f##*/}" ;;
    esac
done
# veri/autostart/*.desktop: oturum açılışında başlatılır (/etc/xdg/autostart, conffile)
for f in "$U"/veri/autostart/*.desktop; do
    [ -f "$f" ] || continue
    install -Dm644 "$f" "$A/etc/xdg/autostart/${f##*/}"
    KONFFILES+=("/etc/xdg/autostart/${f##*/}")
done
install -Dm644 /dev/stdin "$A/usr/share/doc/$AD/copyright" <<KOPYA
Format: https://www.debian.org/doc/packaging-manuals/copyright-format/1.0/
Upstream-Name: $AD
Source: https://github.com/ARKE0NEXUS/pardus-mobil

Files: *
Copyright: 2026 Pardus Mobil geliştiricileri
License: GPL-3.0-or-later
 On Debian systems, the complete text of the GNU General Public
 License version 3 can be found in "/usr/share/common-licenses/GPL-3".
KOPYA

# Statik bağlı Rust crate'leri (uygulama-chroot-derle.sh'nin lisans izi):
# her crate için ayrı paragraf, kullanılan her lisans için tam metin ya da yol;
# control'e Static-Built-Using (crate'leri sağlayan Pardus/Debian kaynak paketleri).
STATIK=""
if [ -n "$LISANS" ]; then
    [ -s "$LISANS/crateler.tsv" ] || { echo "HATA: $LISANS/crateler.tsv yok"; exit 1; }
    declare -A KIMLIKLER=() KAYNAKLAR=()
    while IFS=$'\t' read -r c v lis yazar kpaket ksurum; do
        [ "$yazar" = - ] && yazar=""
        [ "$yazar" = - ] && yazar=""
        printf '\nFiles: rust-crate/%s-%s/*\nCopyright: %s\nLicense: %s\nComment: Statik bağlı Rust crate'"'"'i; kaynağı Pardus/Debian kaynak paketi %s %s\n' \
            "$c" "$v" "${yazar:-$c geliştiricileri}" "$(lisans_ifadesi "$lis")" "$kpaket" "$ksurum"
        for k in $(lisans_kimlikleri "$lis"); do KIMLIKLER[$k]=1; done
        [ "$kpaket" = "?" ] || KAYNAKLAR["$kpaket (= $ksurum)"]=1
    done < "$LISANS/crateler.tsv" >> "$A/usr/share/doc/$AD/copyright"
    for k in $(printf '%s\n' "${!KIMLIKLER[@]}" | sort); do
        lisans_metni "$k" "$LISANS"
    done >> "$A/usr/share/doc/$AD/copyright"
    STATIK=$(printf '%s\n' "${!KAYNAKLAR[@]}" | sort | paste -sd, - | sed 's/,/, /g')
fi

BOYUT=$(du -sk "$A" | cut -f1)
mkdir -p "$A/DEBIAN"
if [ ${#KONFFILES[@]} -gt 0 ]; then printf '%s\n' "${KONFFILES[@]}" > "$A/DEBIAN/conffiles"; fi
{
    echo "Package: $AD"
    echo "Version: $SURUM"
    echo "Architecture: $MIMARI"
    echo "Maintainer: Pardus Mobil <depo@pardusm.invalid>"
    echo "Section: ${SECTION:-utils}"
    echo "Priority: optional"
    echo "Installed-Size: $BOYUT"
    if [ -n "$STATIK" ]; then echo "Static-Built-Using: $STATIK"; fi
    echo "Depends: $DEPENDS"
    echo "Description: $ACIKLAMA_KISA"
    printf '%s\n' "$ACIKLAMA_UZUN" | sed 's/^/ /'
} > "$A/DEBIAN/control"

mkdir -p "$CIKTI"
DEB="$CIKTI/${AD}_${SURUM}_${MIMARI}.deb"
dpkg-deb --root-owner-group -Zxz --build "$A" "$DEB" >/dev/null
echo "$DEB"
