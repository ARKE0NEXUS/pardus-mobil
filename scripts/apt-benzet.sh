#!/bin/bash
# Bir cihazın paket kümesinin Pardus + Pardus Mobil depolarıyla kurulabilir olup
# olmadığını, imaj derlemeden (mmdebstrap'siz, root'suz) apt benzetimiyle denetler;
# kurulamıyorsa çözücünün ayrıntılı gerekçesini yazar.
# Kullanım: ./scripts/apt-benzet.sh <cihaz>      (ör. halium-miatoll)
# Not: arm64 makinede çalışır (GitHub ubuntu-24.04-arm); dpkg durumu boştur.
set -euo pipefail
KOK="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
# shellcheck source=../config/pardusm.conf
source "$KOK/config/pardusm.conf"
CIHAZ="${1:?cihaz adı}"
# shellcheck source=/dev/null
source "$KOK/cihazlar/$CIHAZ/cihaz.conf"

A=$(mktemp -d); trap 'rm -rf "$A"' EXIT
mkdir -p "$A"/{lists/partial,cache/archives/partial,etc/trusted.gpg.d,etc/preferences.d}
: > "$A/status"
cp "$(bash "$KOK/scripts/pardus-anahtar.sh")" "$A/etc/trusted.gpg.d/pardus.gpg"
cp "$PARDUSM_VERI/depo/www/pardusm-depo.gpg" "$A/etc/trusted.gpg.d/pardusm.gpg"
# build.sh ile aynı: APT_SABIT (paket=sürüm) için pin 1001
for s in ${APT_SABIT:-}; do
    printf 'Package: %s\nPin: version %s\nPin-Priority: 1001\n\n' "${s%%=*}" "${s#*=}"
done > "$A/etc/preferences.d/pardusm-derleme"
D_DEPO="${DERLEME_AYNASI:+$DERLEME_AYNASI/pardus}"; D_DEPO="${D_DEPO:-$DEPO}"
cat > "$A/etc/sources.list" <<EOF
deb $D_DEPO $SURUM $BILESENLER
deb $D_DEPO $SURUM-deb $BILESENLER
deb file://$PARDUSM_VERI/depo/www $PARDUSM_DEPO_DALI main
EOF
APT=(-o Dir::State="$A" -o Dir::State::status="$A/status" -o Dir::Cache="$A/cache"
     -o Dir::Etc="$A/etc" -o Dir::Etc::sourcelist="$A/etc/sources.list"
     -o Dir::Etc::sourceparts=- -o Dir::Etc::TrustedParts="$A/etc/trusted.gpg.d"
     -o Dir::Etc::preferencesparts="$A/etc/preferences.d"
     -o APT::Architecture="$MIMARI" -o APT::Architectures="$MIMARI"
     -o Debug::NoLocking=1)
apt-get "${APT[@]}" update >/dev/null
mapfile -t PAKETLER < <({ grep -hvE '^\s*(#|$)' "$KOK"/config/paketler/*.list | awk '{print $1}'
                         # shellcheck disable=SC2086
                         printf '%s\n' $CIHAZ_PAKETLERI; } | sort -u)
echo ">> apt benzetimi ($CIHAZ): ${PAKETLER[*]}"
if apt-get "${APT[@]}" install -s -o Debug::pkgProblemResolver=yes "${PAKETLER[@]}" > "$A/sonuc" 2>&1; then
    echo ">> kurulabilir: $(grep -c '^Inst ' "$A/sonuc") paket"
    exit 0
fi
grep -vE '^(Inst|Conf) ' "$A/sonuc" | tail -n 120
echo ">> KURULAMAZ (yukarıda çözücünün gerekçesi)"
exit 1
