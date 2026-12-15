#!/bin/bash
# uygulamalar/<ad>/ altındaki Rust uygulamalarını Pardus 25 arm64 chroot'unda,
# yalnızca Pardus deposundaki Rust paketleriyle (librust-*-dev) derler ve .deb yapar.
# Crate'ler internetten (crates.io) İNDİRİLMEZ: cargo --offline, kaynak olarak
# Debian'ın /usr/share/cargo/registry dizinini kullanır. Böylece paketler, dağıttığımız
# işletim sisteminin kendi kütüphane sürümleriyle ve denetlenebilir kaynaklarla derlenir.
#
# Kullanım: sudo ./scripts/uygulama-chroot-derle.sh <çıktı-dizini> [ad ...]
#   ad verilmezse uygulamalar/ altındaki bütün Cargo projeleri derlenir.
#   (arm64 makinede öykünmesiz; x86'da binfmt qemu-aarch64 ile çalışır ama yavaştır)
set -euo pipefail
KOK="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
# shellcheck source=../config/pardusm.conf
source "$KOK/config/pardusm.conf"
CIKTI="${1:?çıktı dizini}"; shift
ADLAR=("$@")
if [ ${#ADLAR[@]} -eq 0 ]; then
    for c in "$KOK"/uygulamalar/*/Cargo.toml; do ADLAR+=("$(basename "$(dirname "$c")")"); done
fi
for AD in "${ADLAR[@]}"; do
    [ -f "$KOK/uygulamalar/$AD/Cargo.toml" ] || { echo "HATA: uygulamalar/$AD/Cargo.toml yok"; exit 1; }
done
[ "$(id -u)" -eq 0 ] || { echo "root gerekli: sudo $0 $CIKTI ${ADLAR[*]}"; exit 1; }
command -v mmdebstrap >/dev/null || { echo "HATA: mmdebstrap yok"; exit 1; }
mkdir -p "$CIKTI"
CIKTI="$(cd "$CIKTI" && pwd)"

# Rust araç zinciri ve gtk-rs / libadwaita-rs / gtk4-layer-shell crate'leri Pardus deposundan
DERLEME_PAKETLERI="cargo,rustc,gcc,libc6-dev,pkgconf,librust-gtk4-dev,librust-libadwaita-dev,libgtk-4-dev,libadwaita-1-dev,librust-gtk4-layer-shell-dev,libgtk4-layer-shell-dev"

bash "$KOK/scripts/indeks-guncelle.sh" >/dev/null
ANAHTAR=$(bash "$KOK/scripts/pardus-anahtar.sh")
D_DEPO="${DERLEME_AYNASI:+$DERLEME_AYNASI/pardus}"; D_DEPO="${D_DEPO:-$DEPO}"

IS=$(mktemp -d); trap 'rm -rf "$IS"' EXIT
# Kaynakları derleme dışı dosyalar olmadan kopyala; Cargo.lock crates.io sürümlerini
# sabitler, Pardus'taki sürümlerle yeniden çözülmesi için çıkarılır.
mkdir -p "$IS/kaynak/.cargo" "$IS/cikan"
for AD in "${ADLAR[@]}"; do
    mkdir -p "$IS/kaynak/$AD"
    tar -C "$KOK/uygulamalar/$AD" --exclude=./target --exclude=./Cargo.lock -cf - . | tar -C "$IS/kaynak/$AD" -xf -
done
cat > "$IS/kaynak/.cargo/config.toml" <<'TOML'
# Yalnızca Pardus/Debian paketlerindeki crate'ler (librust-*-dev)
[source.crates-io]
replace-with = "pardus"

[source.pardus]
directory = "/usr/share/cargo/registry"

[net]
offline = true
TOML

cat > "$IS/derle.sh" <<'SH'
#!/bin/sh
set -eu
export CARGO_HOME=/derleme/.cargo-ev
echo "rustc: $(rustc --version)"
mkdir -p /derleme/cikan
for AD in "$@"; do
    echo ">> $AD"
    cd "/derleme/$AD"
    cargo build --release --offline
    cargo test --release --offline
    printf 'Kullanılan crate sürümleri (Pardus paketleri):'
    awk -F'"' '/^name = /{ad=$2} /^version = /&&ad~/^(gtk4|libadwaita|gtk4-layer-shell|glib|gio)$/{printf "  %s %s", ad, $2} END{print ""}' Cargo.lock
    cp "target/release/$AD" /derleme/cikan/
    cp Cargo.lock "/derleme/cikan/$AD-pardus.Cargo.lock"

    # Lisans ve kaynak izi (GPL/MIT uyumu, docs/KAYNAK-KODU.md): ikiliye statik
    # bağlanan her crate için lisans, yazarlar ve onu sağlayan Pardus/Debian kaynak
    # paketi. uygulama-paketle.sh bunları copyright'a ve Static-Built-Using'e yazar.
    L="/derleme/cikan/$AD-lisans"
    mkdir -p "$L"
    : > "$L/crateler.tsv"
    awk -F'"' '/^\[\[package\]\]/{ad="";s=0} /^name = /{ad=$2} /^version = /{v=$2}
               /^source = /{s=1} /^$/{if(ad!=""&&s)print ad, v; ad=""}
               END{if(ad!=""&&s)print ad, v}' Cargo.lock |
    while read -r c v; do
        d="/usr/share/cargo/registry/$c-$v"
        if [ ! -d "$d" ]; then echo "UYARI: $d yok (lisans izi eksik)" >&2; continue; fi
        lis=$(sed -n 's/^license *= *"\(.*\)"$/\1/p' "$d/Cargo.toml" | head -n1)
        yazar=$(awk '/^authors *= *\[/{f=1} f{print} f&&/\]/{exit}' "$d/Cargo.toml" |
                tr -d '\n' | sed 's/^authors *= *\[//; s/,* *\]$//; s/"//g; s/  */ /g; s/^ //')
        paket=$(dpkg -S "$d" 2>/dev/null | head -n1 | cut -d: -f1)
        kaynak=$(dpkg-query -W -f='${source:Package}\t${source:Version}' "$paket" 2>/dev/null) ||
            kaynak=$(printf '?\t?')
        # Boş alan "-": sekme IFS boşluğu sayıldığından okurken boş alanlar kayardı
        printf '%s\t%s\t%s\t%s\t%s\n' "$c" "$v" "${lis:-?}" "${yazar:--}" "$kaynak" >> "$L/crateler.tsv"
        for f in "$d"/LICENSE* "$d"/LICENCE* "$d"/COPYING* "$d"/UNLICENSE*; do
            if [ -f "$f" ]; then cp "$f" "$L/$c-$v.${f##*/}"; fi
        done
    done
    echo "lisans izi: $(wc -l < "$L/crateler.tsv") crate"
done
SH

echo ">> Pardus 25 arm64 derleme chroot'u: ${ADLAR[*]}"
mmdebstrap \
    --architectures="$MIMARI" \
    --variant=apt \
    --hook-dir=/usr/share/mmdebstrap/hooks/merged-usr \
    --keyring="$ANAHTAR" \
    --include="$DERLEME_PAKETLERI" \
    --aptopt='Acquire::Retries "5"' \
    --customize-hook="mkdir -p \"\$1/derleme\" && cp -a '$IS/kaynak/.' \"\$1/derleme/\" && cp '$IS/derle.sh' \"\$1/derle.sh\"" \
    --customize-hook="chroot \"\$1\" sh /derle.sh ${ADLAR[*]}" \
    --customize-hook="sync-out /derleme/cikan '$IS/cikan'" \
    "$SURUM-deb" /dev/null \
    "deb $D_DEPO $SURUM $BILESENLER" "deb $D_DEPO $SURUM-deb $BILESENLER"

for AD in "${ADLAR[@]}"; do
    [ -x "$IS/cikan/$AD" ] || { echo "HATA: $AD için derlenmiş ikili çıkmadı"; exit 1; }
    cp "$IS/cikan/$AD-pardus.Cargo.lock" "$CIKTI/"
    [ -s "$IS/cikan/$AD-lisans/crateler.tsv" ] || { echo "HATA: $AD için crate lisans izi çıkmadı"; exit 1; }
    bash "$KOK/scripts/uygulama-paketle.sh" "$AD" "$IS/cikan/$AD" "$CIKTI" "" "$IS/cikan/$AD-lisans"
done
echo ">> Bitti:"; ls -1 "$CIKTI"/*.deb
