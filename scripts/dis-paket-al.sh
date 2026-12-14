#!/bin/bash
# config/dis-paketler*.conf içindeki paketleri, kaynağın imzasını ve SHA256
# sağlamasını doğrulayarak indirir ve Pardus Mobil deposuna ekler.
# Kullanım: ./scripts/dis-paket-al.sh
set -euo pipefail
KOK="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
# shellcheck source=../config/pardusm.conf
source "$KOK/config/pardusm.conf"
export GNUPGHOME="$PARDUSM_VERI/gpg"
REPREPRO=(reprepro --confdir "$KOK/depo/conf" --dbdir "$PARDUSM_VERI/depo/db" --outdir "$PARDUSM_VERI/depo/www")
command -v gpgv >/dev/null || { echo "gpgv yok"; exit 1; }

GECICI=$(mktemp -d); trap 'rm -rf "$GECICI"' EXIT

# Bütün listeler: config/dis-paketler.conf, config/dis-paketler-halium.conf ...
cat "$KOK"/config/dis-paketler*.conf | grep -vE '^\s*(#|$)' | while read -r KAYNAK URL DAL BILESEN PARMAK PAKET; do
    echo ">> $PAKET  ($KAYNAK $DAL/$BILESEN)"
    if ! [[ "$PARMAK" =~ ^[0-9A-F]{40}$ ]]; then
        echo "HATA: $KAYNAK için geçerli bir anahtar parmak izi yok ('$PARMAK')."
        echo "      Parmak izini bağımsız bir kaynaktan doğrulayıp yapılandırmaya yazın."
        exit 1
    fi
    ANAHTAR="$KOK/depo/dis-anahtarlar/$KAYNAK.gpg"
    [ -f "$ANAHTAR" ] || { echo "HATA: anahtar yok: $ANAHTAR"; exit 1; }
    # Anahtar dosyası beklenen parmak izini taşımalı
    gpg --batch --with-colons --show-keys "$ANAHTAR" 2>/dev/null | grep -q "^fpr:::::::::$PARMAK:" \
        || { echo "HATA: $ANAHTAR beklenen parmak izini ($PARMAK) içermiyor"; exit 1; }

    D="$GECICI/$KAYNAK-$DAL"; mkdir -p "$D"
    if [ ! -f "$D/Packages" ]; then
        curl -fsSL "$URL/dists/$DAL/InRelease" -o "$D/InRelease"
        gpgv --keyring "$ANAHTAR" --output "$D/Release" "$D/InRelease" 2>/dev/null \
            || { echo "HATA: $KAYNAK InRelease imzası geçersiz"; exit 1; }
        YOL="$BILESEN/binary-$MIMARI/Packages.gz"
        BEKLENEN=$(awk -v y="$YOL" '/^SHA256:/{s=1;next} /^[^ ]/{s=0} s&&$3==y{print $1}' "$D/Release")
        [ -n "$BEKLENEN" ] || { echo "HATA: Release içinde $YOL yok"; exit 1; }
        curl -fsSL "$URL/dists/$DAL/$YOL" -o "$D/Packages.gz"
        echo "$BEKLENEN  $D/Packages.gz" | sha256sum -c --quiet - || { echo "HATA: Packages.gz sağlaması tutmadı"; exit 1; }
        zcat "$D/Packages.gz" > "$D/Packages"
    fi

    # Paketin en yüksek sürümünü seç
    read -r SURUM_NO DOSYA SHA < <(awk -v p="$PAKET" '
        $0=="Package: "p{f=1;v="";fn="";sh="";next}
        f&&/^Version: /{v=$2} f&&/^Filename: /{fn=$2} f&&/^SHA256: /{sh=$2}
        f&&/^$/{print v, fn, sh; f=0}
        END{if(f) print v, fn, sh}' "$D/Packages" | sort -V | tail -n1)
    [ -n "${DOSYA:-}" ] || { echo "HATA: $PAKET $KAYNAK deposunda yok"; exit 1; }

    if "${REPREPRO[@]}" list "$PARDUSM_DEPO_DALI" "$PAKET" | grep -qF " $SURUM_NO"; then
        echo "   $PAKET $SURUM_NO zaten depoda"
        continue
    fi
    curl -fsSL "$URL/$DOSYA" -o "$GECICI/$(basename "$DOSYA")"
    echo "$SHA  $GECICI/$(basename "$DOSYA")" | sha256sum -c --quiet - || { echo "HATA: $PAKET sağlaması tutmadı"; exit 1; }
    "${REPREPRO[@]}" includedeb "$PARDUSM_DEPO_DALI" "$GECICI/$(basename "$DOSYA")"
    echo "   $PAKET $SURUM_NO depoya eklendi (imza + SHA256 doğrulandı)"
done
