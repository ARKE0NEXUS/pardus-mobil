#!/bin/bash
# Pardus Mobil paket testleri: bütün paketleri depoya dokunmadan derler ve
# içeriklerini denetler. Kullanım: ./tests/paket-test.sh
set -uo pipefail
KOK="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT

GECTI=0; KALDI=0
dogrula() { local ad="$1"; shift
    if "$@"; then GECTI=$((GECTI+1)); else printf '  [KALDI] %s\n' "$ad"; KALDI=$((KALDI+1)); fi; }

echo "== Bağımlılıklar ve derleme"
if bash "$KOK/scripts/paket-derle.sh" --sadece-deb "$T/deb" >"$T/derleme.log" 2>&1; then
    dogrula "paket-derle --sadece-deb başarılı" true
else
    dogrula "paket-derle --sadece-deb başarılı" false
    cat "$T/derleme.log"
fi
PAKET_SAYISI=$(find "$KOK/paketler" -mindepth 2 -maxdepth 3 -path '*/DEBIAN/control' | wc -l)
dogrula "her paket için bir .deb ($PAKET_SAYISI)" [ "$(ls "$T"/deb/*.deb 2>/dev/null | wc -l)" -eq "$PAKET_SAYISI" ]

for deb in "$T"/deb/*.deb; do
    ad=$(dpkg-deb -f "$deb" Package)
    echo "== $ad $(dpkg-deb -f "$deb" Version)"
    A="$T/ac/$ad"; mkdir -p "$A"
    dpkg-deb -R "$deb" "$A"
    LISTE=$(dpkg-deb -c "$deb")

    dogrula "$ad: dosyalar root:root" bash -c '! grep -vq " root/root " <<< "$1"' _ "$LISTE"
    dogrula "$ad: herkesin yazabildiği dosya yok" bash -c '! awk "{print \$1}" <<< "$1" | grep -q "^.\{8\}w"' _ "$LISTE"
    dogrula "$ad: Maintainer/Description alanları" bash -c '[ -n "$(dpkg-deb -f "$1" Maintainer)" ] && [ -n "$(dpkg-deb -f "$1" Description)" ]' _ "$deb"
    dogrula "$ad: Architecture all" [ "$(dpkg-deb -f "$deb" Architecture)" = "all" ]
    dogrula "$ad: copyright DEP-5 ve GPL-3.0-or-later" bash -c 'grep -q "^Format: https://www.debian.org/doc/packaging-manuals/copyright-format/1.0/" "$1" && grep -q "^License: GPL-3.0-or-later" "$1"' _ "$A/usr/share/doc/$ad/copyright"
    dogrula "$ad: changelog.gz sürümle uyumlu" bash -c 'zcat "$1" | head -1 | grep -qF "$2 ($3) "' _ "$A/usr/share/doc/$ad/changelog.gz" "$ad" "$(dpkg-deb -f "$deb" Version)"
    if command -v dpkg-parsechangelog >/dev/null; then
        dogrula "$ad: changelog ayrıştırılabiliyor" bash -c 'zcat "$1" > "$2" && dpkg-parsechangelog -l "$2" >/dev/null' _ "$A/usr/share/doc/$ad/changelog.gz" "$T/cl-$ad"
    fi

    for b in preinst postinst prerm postrm; do
        [ -f "$A/DEBIAN/$b" ] || continue
        dogrula "$ad: $b çalıştırılabilir" [ -x "$A/DEBIAN/$b" ]
        dogrula "$ad: $b söz dizimi" sh -n "$A/DEBIAN/$b"
        dogrula "$ad: $b 'set -e' içeriyor" grep -q '^set -e' "$A/DEBIAN/$b"
    done
    if [ -f "$A/DEBIAN/conffiles" ]; then
        while read -r cf; do
            [ -n "$cf" ] && dogrula "$ad: conffile var: $cf" [ -f "$A$cf" ]
        done < "$A/DEBIAN/conffiles"
    fi
    # /etc altındaki her dosya conffile olmalı
    while read -r f; do
        dogrula "$ad: /etc dosyası conffiles'ta: ${f#"$A"}" grep -qx "${f#"$A"}" "$A/DEBIAN/conffiles" 2>/dev/null
    done < <(find "$A/etc" -type f 2>/dev/null)
    # Çalıştırılabilir olması gerekenler
    while read -r f; do
        dogrula "$ad: çalıştırılabilir: ${f#"$A"}" [ -x "$f" ]
        case "$(head -c 20 "$f")" in
            '#!/bin/sh'*) dogrula "$ad: sh söz dizimi: ${f#"$A"}" sh -n "$f" ;;
            '#!/bin/bash'*) dogrula "$ad: bash söz dizimi: ${f#"$A"}" bash -n "$f" ;;
            '#!/usr/bin/python3'*) dogrula "$ad: python söz dizimi: ${f#"$A"}" \
                python3 -c 'import ast,sys; ast.parse(open(sys.argv[1]).read())' "$f" ;;
        esac
    done < <(find "$A/usr/bin" "$A/usr/sbin" "$A/usr/lib/pardusm" "$A/etc/kernel" "$A/etc/initramfs" -type f 2>/dev/null)
    # systemd birimleri
    while read -r f; do
        case "$f" in
            *.service) dogrula "$ad: birimde [Unit]/[Service]: ${f##*/}" bash -c 'grep -q "^\[Unit\]" "$1" && grep -q "^\[Service\]" "$1"' _ "$f" ;;
            *.path) dogrula "$ad: path biriminde [Unit]/[Path]: ${f##*/}" bash -c 'grep -q "^\[Unit\]" "$1" && grep -q "^\[Path\]" "$1"' _ "$f" ;;
        esac
        if grep -q '^\[Install\]' "$f"; then
            dogrula "$ad: ${f##*/} postinst'te etkinleştiriliyor" grep -q "${f##*/}" "$A/DEBIAN/postinst"
        fi
        ex=$(sed -n 's/^ExecStart=//p' "$f" | awk '{print $1}')
        case "$ex" in /usr/lib/pardusm/*|/usr/sbin/pardusm*) dogrula "$ad: ExecStart pakette: $ex" [ -x "$A$ex" ] ;; esac
    done < <(find "$A/usr/lib/systemd/system" -maxdepth 1 \( -name '*.service' -o -name '*.path' \) 2>/dev/null)
    # desktop dosyaları
    while read -r f; do
        if command -v desktop-file-validate >/dev/null; then
            dogrula "$ad: desktop-file-validate ${f##*/}" desktop-file-validate "$f"
        else
            echo "  [ATLANDI] ${f##*/}: desktop-file-validate yok (sudo apt install desktop-file-utils)"
        fi
        ex=$(sed -n 's/^Exec=//p' "$f" | awk '{print $1}')
        dogrula "$ad: ${f##*/} Exec pakette ($ex)" bash -c '[ -x "$1/usr/bin/$2" ] || [ -x "$1/usr/sbin/$2" ]' _ "$A" "$ex"
    done < <(find "$A/usr/share/applications" "$A/etc/xdg/autostart" -name '*.desktop' 2>/dev/null)
    # gschema override: sadece bilinen bölümler
    while read -r f; do
        dogrula "$ad: gschema override bölüm biçimi" bash -c '! grep -E "^\[" "$1" | grep -vqE "^\[[a-z0-9.-]+\]$"' _ "$f"
    done < <(find "$A/usr/share/glib-2.0/schemas" -name '*.gschema.override' 2>/dev/null)
    if [ "$ad" = pardusm-archive-keyring ]; then
        dogrula "$ad: anahtar dosyası geçerli OpenPGP" bash -c 'gpg --batch --show-keys "$1" 2>/dev/null | grep -q "^pub"' _ "$A/usr/share/keyrings/pardusm-depo.gpg"
    fi
    # apt yapılandırması ayrıştırılabilmeli
    while read -r f; do
        dogrula "$ad: apt.conf söz dizimi: ${f##*/}" apt-config -c "$f" dump >/dev/null
    done < <(find "$A/etc/apt/apt.conf.d" -type f 2>/dev/null)
    # nftables kuralları: nft -c root ister; parolasız sudo yoksa atlanır
    while read -r f; do
        if command -v nft >/dev/null && sudo -n true 2>/dev/null; then
            dogrula "$ad: nft -c ${f##*/}" sudo -n nft -c -f "$f"
        else
            echo "  [ATLANDI] ${f##*/}: nft -c için nft ve parolasız sudo gerekli"
        fi
        dogrula "$ad: ${f##*/} giriş zinciri varsayılan drop" grep -q 'hook input priority filter; policy drop;' "$f"
        dogrula "$ad: ${f##*/} iletim zinciri varsayılan drop" grep -q 'hook forward priority filter; policy drop;' "$f"
        dogrula "$ad: ${f##*/} USB ağına DHCP/DNS açık" grep -q 'iifname "usb0" ip saddr 172.16.42.0/24 ip daddr 172.16.42.1 udp dport { 53, 67 } accept' "$f"
    done < <(find "$A" -name '*.nft' 2>/dev/null)
    # NetworkManager profilleri 0600 olmalı
    while read -r f; do
        dogrula "$ad: ${f##*/} izni 0600" [ "$(stat -c %a "$f")" = "600" ]
    done < <(find "$A" -name '*.nmconnection' 2>/dev/null)
done

echo "SONUÇ: $GECTI geçti, $KALDI kaldı"
[ "$KALDI" -eq 0 ]
