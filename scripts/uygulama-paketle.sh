#!/bin/bash
# uygulamalar/<ad>/ altındaki derlenmiş bir Rust uygulamasını .deb yapar.
# Kullanım: ./scripts/uygulama-paketle.sh <ad> <derlenmiş-ikili> <çıktı-dizini> [mimari]
#   mimari verilmezse ikilinin ELF başlığından bulunur (arm64 / amd64).
# Sürüm Cargo.toml'dan, bağımlılıklar uygulamalar/<ad>/paket.conf'tan okunur.
set -euo pipefail
KOK="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
AD="${1:?uygulama adı}"; IKILI="${2:?derlenmiş ikili}"; CIKTI="${3:?çıktı dizini}"
U="$KOK/uygulamalar/$AD"
[ -f "$U/Cargo.toml" ] || { echo "HATA: $U/Cargo.toml yok"; exit 1; }
[ -f "$U/paket.conf" ] || { echo "HATA: $U/paket.conf yok"; exit 1; }
[ -x "$IKILI" ] || { echo "HATA: $IKILI çalıştırılabilir değil"; exit 1; }

MIMARI="${4:-}"
if [ -z "$MIMARI" ]; then
    case "$(file -b "$IKILI")" in
        *aarch64*) MIMARI=arm64 ;;
        *x86-64*) MIMARI=amd64 ;;
        *) echo "HATA: ikilinin mimarisi anlaşılamadı: $(file -b "$IKILI")"; exit 1 ;;
    esac
fi
SURUM=$(sed -n 's/^version *= *"\(.*\)"/\1/p' "$U/Cargo.toml" | head -n1)
[ -n "$SURUM" ] || { echo "HATA: Cargo.toml içinde version yok"; exit 1; }
# shellcheck source=/dev/null
source "$U/paket.conf"   # DEPENDS, ACIKLAMA_KISA, ACIKLAMA_UZUN, SECTION

GECICI=$(mktemp -d); trap 'rm -rf "$GECICI"' EXIT
A="$GECICI/$AD"
install -Dm755 "$IKILI" "$A/usr/bin/$AD"
# veri/ altındaki dosyaların yerleri dosya türüne göre
for f in "$U"/veri/*; do
    [ -f "$f" ] || continue
    case "$f" in
        *.desktop) install -Dm644 "$f" "$A/usr/share/applications/${f##*/}" ;;
        *.policy)  install -Dm644 "$f" "$A/usr/share/polkit-1/actions/${f##*/}" ;;
        *.svg)     install -Dm644 "$f" "$A/usr/share/icons/hicolor/scalable/apps/${f##*/}" ;;
        *)         install -Dm755 "$f" "$A/usr/libexec/${f##*/}" ;;
    esac
done
# veri/autostart/*.desktop: oturum açılışında başlatılır (/etc/xdg/autostart, conffile)
KONFFILES=()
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
 .
 Bu ikili, Rust crate'leriyle (gtk4-rs, libadwaita-rs: MIT) statik
 bağlanmıştır; kullanılan sürümler kaynaktaki Cargo.lock dosyasındadır.
KOPYA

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
    echo "Depends: $DEPENDS"
    echo "Description: $ACIKLAMA_KISA"
    printf '%s\n' "$ACIKLAMA_UZUN" | sed 's/^/ /'
} > "$A/DEBIAN/control"

mkdir -p "$CIKTI"
DEB="$CIKTI/${AD}_${SURUM}_${MIMARI}.deb"
dpkg-deb --root-owner-group -Zxz --build "$A" "$DEB" >/dev/null
echo "$DEB"
