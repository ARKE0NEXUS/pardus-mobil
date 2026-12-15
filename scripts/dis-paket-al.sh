#!/bin/bash
# Dış depo listelerindeki paketleri, kaynağın imzasını ve SHA256 sağlamasını
# doğrulayarak indirir ve Pardus Mobil deposuna ekler.
# Kullanım: ./scripts/dis-paket-al.sh [liste.conf ...]
#   Liste verilmezse config/dis-paketler*.conf (bütün imajlar için ortak).
#   Cihaza özel listeler (ör. config/halium/miatoll.conf) yalnızca açıkça verilince
#   okunur; böylece qemu/sdm845 derlemeleri Halium yığınını indirmez.
set -euo pipefail
KOK="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
# shellcheck source=../config/pardusm.conf
source "$KOK/config/pardusm.conf"
MIMARI="${PARDUSM_MIMARI:-$MIMARI}"
export GNUPGHOME="$PARDUSM_VERI/gpg"
REPREPRO=(reprepro --confdir "$KOK/depo/conf" --dbdir "$PARDUSM_VERI/depo/db" --outdir "$PARDUSM_VERI/depo/www")
command -v gpgv >/dev/null || { echo "gpgv yok"; exit 1; }

GECICI=$(mktemp -d); trap 'rm -rf "$GECICI"' EXIT

# Kaynak paketi (.dsc ve dosyaları) imzalı Release -> Sources.gz -> SHA256
# zinciriyle doğrulayıp depoya ekler. Kapatmak için PARDUSM_KAYNAK_AL=0.
kaynak_al() { # dizin url dal bilesen kaynak-ad surum
    local d="$1" url="$2" dal="$3" bil="$4" ad="$5" sv="$6" yol beklenen dizin sha boyut dosya
    if "${REPREPRO[@]}" -A source list "$PARDUSM_DEPO_DALI" "$ad" | awk -v v="$sv" '$NF==v{ok=1} END{exit !ok}'; then
        echo "   kaynak $ad $sv zaten depoda"; return 0
    fi
    if [ ! -f "$d/Sources" ]; then
        yol="$bil/source/Sources.gz"
        beklenen=$(awk -v y="$yol" '/^SHA256:/{s=1;next} /^[^ ]/{s=0} s&&$3==y{print $1}' "$d/Release")
        [ -n "$beklenen" ] || { echo "HATA: Release içinde $yol yok"; return 1; }
        curl -fsSL "$url/dists/$dal/$yol" -o "$d/Sources.gz"
        echo "$beklenen  $d/Sources.gz" | sha256sum -c --quiet - || { echo "HATA: Sources.gz sağlaması tutmadı"; return 1; }
        zcat "$d/Sources.gz" > "$d/Sources"
    fi
    # İstenen sürümün Directory ve Checksums-Sha256 satırları
    awk -v p="$ad" -v v="$sv" '
        /^Package: /{f=($2==p); pv=""; dir=""; n=0; c=0; next}
        c&&/^ /{l[++n]=$1" "$2" "$3; next} {c=0}
        f&&/^Version: /{pv=$2} f&&/^Directory: /{dir=$2}
        f&&/^Checksums-Sha256:/{c=1; next}
        f&&/^$/{if(pv==v){print "DIR " dir; for(i=1;i<=n;i++) print l[i]; exit}}
        END{if(f&&pv==v&&n>0){print "DIR " dir; for(i=1;i<=n;i++) print l[i]}}
    ' "$d/Sources" | awk '!g[$0]++' > "$d/kaynak-$ad"
    dizin=$(sed -n 's/^DIR //p' "$d/kaynak-$ad" | head -n1)
    [ -n "$dizin" ] || { echo "HATA: kaynak $ad $sv Sources içinde yok"; return 1; }
    mkdir -p "$d/k"
    while read -r sha boyut dosya; do
        case "$dosya" in
            ""|*/*|*..* ) echo "HATA: güvensiz kaynak dosya adı: $dosya"; return 1 ;;
        esac
        echo "   kaynak indiriliyor: $dosya ($((boyut / 1024 / 1024)) MB)"
        curl -fsSL "$url/$dizin/$dosya" -o "$d/k/$dosya"
        echo "$sha  $d/k/$dosya" | sha256sum -c --quiet - || { echo "HATA: $dosya sağlaması tutmadı"; return 1; }
    done < <(grep -v '^DIR ' "$d/kaynak-$ad")
    "${REPREPRO[@]}" includedsc "$PARDUSM_DEPO_DALI" "$d/k/$(grep -o '[^ ]*\.dsc$' "$d/kaynak-$ad")"
    rm -rf "$d/k"
    echo "   kaynak $ad $sv depoya eklendi (imza + SHA256 doğrulandı)"
}

LISTELER=("$@")
[ ${#LISTELER[@]} -gt 0 ] || LISTELER=("$KOK"/config/dis-paketler*.conf)
for l in "${LISTELER[@]}"; do [ -f "$l" ] || { echo "HATA: liste yok: $l"; exit 1; }; done
cat "${LISTELER[@]}" | grep -vE '^\s*(#|$)' | while read -r KAYNAK URL DAL BILESEN PARMAK PAKET SABIT; do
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

    D="$GECICI/$KAYNAK-$DAL-$BILESEN"; mkdir -p "$D"
    if [ ! -f "$D/Packages" ]; then
        curl -fsSL "$URL/dists/$DAL/InRelease" -o "$D/InRelease"
        gpgv --keyring "$ANAHTAR" --status-fd 3 --output "$D/Release" "$D/InRelease" 3>"$D/gpg.status" 2>/dev/null \
            || { echo "HATA: $KAYNAK InRelease imzası geçersiz"; exit 1; }
        awk -v p="$PARMAK" '$1=="[GNUPG:]" && $2=="VALIDSIG" && ($3==p || $12==p){ok=1} END{exit !ok}' "$D/gpg.status" \
            || { echo "HATA: $KAYNAK InRelease beklenen anahtarla ($PARMAK) imzalanmamış"; exit 1; }
        awk -v d="$DAL" '/^(Suite|Codename): /{if($2==d)ok=1} END{exit !ok}' "$D/Release" \
            || { echo "HATA: $KAYNAK Release dalı ($DAL) uyuşmuyor"; exit 1; }
        VU=$(awk -F': ' '/^Valid-Until: /{print $2; exit}' "$D/Release")
        if [ -n "$VU" ] && [ "$(date -u -d "$VU" +%s 2>/dev/null || echo 0)" -lt "$(date -u +%s)" ]; then
            echo "HATA: $KAYNAK Release süresi dolmuş ($VU)"; exit 1
        fi
        YOL="$BILESEN/binary-$MIMARI/Packages.gz"
        BEKLENEN=$(awk -v y="$YOL" '/^SHA256:/{s=1;next} /^[^ ]/{s=0} s&&$3==y{print $1}' "$D/Release")
        [ -n "$BEKLENEN" ] || { echo "HATA: Release içinde $YOL yok"; exit 1; }
        curl -fsSL "$URL/dists/$DAL/$YOL" -o "$D/Packages.gz"
        echo "$BEKLENEN  $D/Packages.gz" | sha256sum -c --quiet - || { echo "HATA: Packages.gz sağlaması tutmadı"; exit 1; }
        zcat "$D/Packages.gz" > "$D/Packages"
    fi

    # Paketin en yüksek sürümünü seç (dpkg --compare-versions ile gerçek Debian sürüm sırası)
    mapfile -t ADAYLAR < <(awk -v p="$PAKET" '
        $0=="Package: "p{f=1;v="";fn="";sh="";sa="";sv="";next}
        f&&/^Version: /{v=$2} f&&/^Filename: /{fn=$2} f&&/^SHA256: /{sh=$2}
        f&&/^Source: /{sa=$2; sv=$3; gsub(/[()]/,"",sv)}
        f&&/^$/{if(sa=="")sa=p; if(sv=="")sv=v; print v, fn, sh, sa, sv; f=0}
        END{if(f){if(sa=="")sa=p; if(sv=="")sv=v; print v, fn, sh, sa, sv}}' "$D/Packages" | awk -v s="${SABIT:-}" 's=="" || $1==s')
    SURUM_NO="" DOSYA="" SHA="" KAYNAK_AD="" KAYNAK_SURUM=""
    for satir in "${ADAYLAR[@]}"; do
        read -r av af ash asa asv <<< "$satir"
        if [ -z "$SURUM_NO" ] || dpkg --compare-versions "$av" gt "$SURUM_NO"; then
            SURUM_NO="$av"; DOSYA="$af"; SHA="$ash"; KAYNAK_AD="$asa"; KAYNAK_SURUM="$asv"
        fi
    done
    [ -n "${DOSYA:-}" ] || { echo "HATA: $PAKET ${SABIT:+$SABIT }$KAYNAK deposunda yok"; exit 1; }

    # -T deb: aynı adlı kaynak paket kaydı (…|source: ad sürüm) ikiliyi "var" göstermesin
    if "${REPREPRO[@]}" -T deb list "$PARDUSM_DEPO_DALI" "$PAKET" | awk -v v="$SURUM_NO" '$NF==v{ok=1} END{exit !ok}'; then
        echo "   $PAKET $SURUM_NO zaten depoda"
    else
        curl -fsSL "$URL/$DOSYA" -o "$GECICI/$(basename "$DOSYA")"
        echo "$SHA  $GECICI/$(basename "$DOSYA")" | sha256sum -c --quiet - || { echo "HATA: $PAKET sağlaması tutmadı"; exit 1; }
        "${REPREPRO[@]}" includedeb "$PARDUSM_DEPO_DALI" "$GECICI/$(basename "$DOSYA")"
        echo "   $PAKET $SURUM_NO depoya eklendi (imza + SHA256 doğrulandı)"
    fi
    # GPL: dağıttığımız her ikilinin kaynağı da depomuzda olmalı
    if [ "${PARDUSM_KAYNAK_AL:-1}" = 1 ]; then
        if ! kaynak_al "$D" "$URL" "$DAL" "$BILESEN" "$KAYNAK_AD" "$KAYNAK_SURUM"; then
            # PARDUSM_KAYNAK_ESNEK=1 (yalnızca deneysel Halium derlemeleri): kaynak
            # yayımlayan tarafta bozuksa (ör. Droidian aynı adlı farklı orig tarball'ı
            # yeniden yayımlamış) ikili yine katı doğrulanır, kaynak depoya ALINMAZ ve
            # eksik-kaynaklar.txt'ye yazılır. Böyle bir depo/imaj dağıtılmamalıdır.
            [ "${PARDUSM_KAYNAK_ESNEK:-0}" = 1 ] || exit 1
            echo "$KAYNAK_AD $KAYNAK_SURUM ($KAYNAK)" >> "$PARDUSM_VERI/depo/eksik-kaynaklar.txt"
            echo "   UYARI: kaynak $KAYNAK_AD $KAYNAK_SURUM alınamadı; eksik-kaynaklar.txt'ye yazıldı (DAĞITILAMAZ)"
            rm -rf "$D/k"
        fi
    fi
done
