#!/bin/bash
# uygulamalar/<ad>/ altındaki uygulamaları Pardus 25 arm64 chroot'unda, yalnızca Pardus
# deposundaki paketlerle derler, test eder ve .deb yapar:
#   Rust (Cargo.toml): Pardus'un Rust paketleri (librust-*-dev)
#   C++  (CMakeLists.txt): Pardus'un geliştirme paketleri (Qt 6, layer-shell-qt …)
# Crate'ler internetten (crates.io) İNDİRİLMEZ: cargo --offline, kaynak olarak
# Debian'ın /usr/share/cargo/registry dizinini kullanır. Böylece paketler, dağıttığımız
# işletim sisteminin kendi kütüphane sürümleriyle ve denetlenebilir kaynaklarla derlenir.
#
# Kullanım: sudo ./scripts/uygulama-chroot-derle.sh <çıktı-dizini> [ad ...]
#   ad verilmezse uygulamalar/ altındaki bütün Cargo ve CMake projeleri derlenir.
#   (arm64 makinede öykünmesiz; x86'da binfmt qemu-aarch64 ile çalışır ama yavaştır)
set -euo pipefail
KOK="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
# shellcheck source=../config/pardusm.conf
source "$KOK/config/pardusm.conf"
MIMARI="${PARDUSM_MIMARI:-$MIMARI}"
CIKTI="${1:?çıktı dizini}"; shift
ADLAR=("$@")
if [ ${#ADLAR[@]} -eq 0 ]; then
    for c in "$KOK"/uygulamalar/*/Cargo.toml "$KOK"/uygulamalar/*/CMakeLists.txt; do
        [ -f "$c" ] && ADLAR+=("$(basename "$(dirname "$c")")")
    done
fi
for AD in "${ADLAR[@]}"; do
    [ -f "$KOK/uygulamalar/$AD/Cargo.toml" ] || [ -f "$KOK/uygulamalar/$AD/CMakeLists.txt" ] \
        || { echo "HATA: uygulamalar/$AD altında Cargo.toml ya da CMakeLists.txt yok"; exit 1; }
done
[ "$(id -u)" -eq 0 ] || { echo "root gerekli: sudo $0 $CIKTI ${ADLAR[*]}"; exit 1; }
command -v mmdebstrap >/dev/null || { echo "HATA: mmdebstrap yok"; exit 1; }
mkdir -p "$CIKTI"
CIKTI="$(cd "$CIKTI" && pwd)"

# Rust araç zinciri ve gtk-rs / libadwaita-rs crate'leri; C++ araç zinciri, Qt 6 Widgets ve
# layer-shell-qt (kabuk). Hepsi Pardus deposundan.
DERLEME_PAKETLERI="cargo,rustc,gcc,g++,cmake,libc6-dev,pkgconf,librust-gtk4-dev,librust-libadwaita-dev,libgtk-4-dev,libadwaita-1-dev,qt6-base-dev,qt6-wayland-dev,liblayershellqtinterface-dev,libwayland-dev,libpam0g-dev"

PARDUSM_MIMARI="$MIMARI" bash "$KOK/scripts/indeks-guncelle.sh" >/dev/null
ANAHTAR=$(PARDUSM_MIMARI="$MIMARI" bash "$KOK/scripts/pardus-anahtar.sh")
D_DEPO="${DERLEME_AYNASI:+$DERLEME_AYNASI/pardus}"; D_DEPO="${D_DEPO:-$DEPO}"

IS=$(mktemp -d); trap 'rm -rf "$IS"' EXIT
# Kaynakları derleme dışı dosyalar olmadan kopyala; Cargo.lock crates.io sürümlerini
# sabitler, Pardus'taki sürümlerle yeniden çözülmesi için çıkarılır.
mkdir -p "$IS/kaynak/.cargo" "$IS/cikan"
for AD in "${ADLAR[@]}"; do
    mkdir -p "$IS/kaynak/$AD"
    tar -C "$KOK/uygulamalar/$AD" --exclude=./target --exclude=./build --exclude=./Cargo.lock -cf - . | tar -C "$IS/kaynak/$AD" -xf -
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
echo "rustc: $(rustc --version); $(g++ --version | head -n1); cmake $(cmake --version | head -n1 | cut -d" " -f3)"
mkdir -p /derleme/cikan
for AD in "$@"; do
    echo ">> $AD"
    cd "/derleme/$AD"
    if [ -f CMakeLists.txt ]; then
        # C++: uyarılar hata sayılır; birim testleri ctest ile
        echo "Qt $(dpkg-query -W -f='${Version}' qt6-base-dev), layer-shell-qt $(dpkg-query -W -f='${Version}' liblayershellqtinterface-dev)"
        cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_COMPILE_WARNING_AS_ERROR=ON
        cmake --build build -j"$(nproc)"
        ctest --test-dir build --output-on-failure
        # QML / Qt Quick kullanılmaz: ikili onlara bağlanmamalı
        if readelf -d "build/$AD" | grep -E 'libQt6(Qml|Quick)'; then
            echo "HATA: $AD QML ya da Qt Quick'e bağlı" >&2; exit 1
        fi
        readelf -d "build/$AD" | sed -n 's/.*(NEEDED).*\[\(.*\)\]/  bağlı: \1/p'
        strip -o "/derleme/cikan/$AD" "build/$AD"
        continue
    fi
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

echo ">> Pardus 25 $MIMARI derleme chroot'u: ${ADLAR[*]}"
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
    if [ -f "$KOK/uygulamalar/$AD/CMakeLists.txt" ]; then
        # C++: statik bağlı üçüncü taraf kodu yok (Qt ve ötekiler paylaşımlı kütüphane)
        bash "$KOK/scripts/uygulama-paketle.sh" "$AD" "$IS/cikan/$AD" "$CIKTI"
        continue
    fi
    cp "$IS/cikan/$AD-pardus.Cargo.lock" "$CIKTI/"
    [ -s "$IS/cikan/$AD-lisans/crateler.tsv" ] || { echo "HATA: $AD için crate lisans izi çıkmadı"; exit 1; }
    bash "$KOK/scripts/uygulama-paketle.sh" "$AD" "$IS/cikan/$AD" "$CIKTI" "" "$IS/cikan/$AD-lisans"
done
echo ">> Bitti:"; ls -1 "$CIKTI"/*.deb
