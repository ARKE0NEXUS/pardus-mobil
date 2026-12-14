#!/bin/bash
# GitHub Actions'ın ürettiği (ya da yerelde paketlenen) uygulama .deb'lerini
# denetleyip Pardus Mobil deposuna ekler.
# Kullanım: ./scripts/uygulama-depoya-ekle.sh <paket.deb> [...]
# CI artefaktını almak (Windows/Linux'ta gh ile):
#   gh run download <çalışma-no> -R ARKE0NEXUS/pardus-mobil -n pardusm-merkez-arm64 -D <dizin>
set -euo pipefail
KOK="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
# shellcheck source=../config/pardusm.conf
source "$KOK/config/pardusm.conf"
export GNUPGHOME="$PARDUSM_VERI/gpg"
REPREPRO=(reprepro --confdir "$KOK/depo/conf" --dbdir "$PARDUSM_VERI/depo/db" --outdir "$PARDUSM_VERI/depo/www")
[ $# -gt 0 ] || { echo "kullanım: $0 <paket.deb> [...]" >&2; exit 2; }

for deb in "$@"; do
    ad=$(dpkg-deb -f "$deb" Package)
    surum=$(dpkg-deb -f "$deb" Version)
    mimari=$(dpkg-deb -f "$deb" Architecture)
    echo ">> $ad $surum ($mimari)"
    [ -f "$KOK/uygulamalar/$ad/Cargo.toml" ] || { echo "HATA: $ad uygulamalar/ altında yok"; exit 1; }
    [ "$mimari" = "$MIMARI" ] || { echo "HATA: mimari $mimari, beklenen $MIMARI"; exit 1; }
    beklenen=$(sed -n 's/^version *= *"\(.*\)"/\1/p' "$KOK/uygulamalar/$ad/Cargo.toml" | head -n1)
    [ "$surum" = "$beklenen" ] || { echo "HATA: paket sürümü $surum, Cargo.toml $beklenen"; exit 1; }
    # Liste önce değişkene alınır: pipefail altında "dpkg-deb | grep -q" erken
    # çıkan grep yüzünden SIGPIPE ile başarısız sayılır.
    liste=$(dpkg-deb -c "$deb")
    grep -q " ./usr/bin/$ad$" <<< "$liste" || { echo "HATA: /usr/bin/$ad pakette yok"; exit 1; }
    if awk '{print $2}' <<< "$liste" | grep -vqx 'root/root'; then
        echo "HATA: root:root olmayan dosya var"; exit 1
    fi
    "${REPREPRO[@]}" remove "$PARDUSM_DEPO_DALI" "$ad" >/dev/null 2>&1 || true
    "${REPREPRO[@]}" includedeb "$PARDUSM_DEPO_DALI" "$deb"
    echo "   $ad $surum depoya eklendi"
done
