#!/bin/bash
# uygulamalar/<ad>/ altındaki Rust uygulamasını Pardus 25 arm64 chroot'unda,
# yalnızca Pardus deposundaki Rust paketleriyle (librust-*-dev) derler ve .deb yapar.
# Crate'ler internetten (crates.io) İNDİRİLMEZ: cargo --offline, kaynak olarak
# Debian'ın /usr/share/cargo/registry dizinini kullanır. Böylece paket, dağıttığımız
# işletim sisteminin kendi kütüphane sürümleriyle ve denetlenebilir kaynaklarla derlenir.
#
# Kullanım: sudo ./scripts/uygulama-chroot-derle.sh <ad> <çıktı-dizini>
#   (arm64 makinede öykünmesiz; x86'da binfmt qemu-aarch64 ile çalışır ama yavaştır)
set -euo pipefail
KOK="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
# shellcheck source=../config/pardusm.conf
source "$KOK/config/pardusm.conf"
AD="${1:?uygulama adı}"; CIKTI="${2:?çıktı dizini}"
U="$KOK/uygulamalar/$AD"
[ -f "$U/Cargo.toml" ] || { echo "HATA: $U/Cargo.toml yok"; exit 1; }
[ "$(id -u)" -eq 0 ] || { echo "root gerekli: sudo $0 $*"; exit 1; }
command -v mmdebstrap >/dev/null || { echo "HATA: mmdebstrap yok"; exit 1; }
mkdir -p "$CIKTI"
CIKTI="$(cd "$CIKTI" && pwd)"

# Rust araç zinciri ve gtk-rs / libadwaita-rs crate'leri Pardus deposundan
DERLEME_PAKETLERI="cargo,rustc,gcc,libc6-dev,pkgconf,librust-gtk4-dev,librust-libadwaita-dev,libgtk-4-dev,libadwaita-1-dev"

bash "$KOK/scripts/indeks-guncelle.sh" >/dev/null
ANAHTAR=$(bash "$KOK/scripts/pardus-anahtar.sh")
D_DEPO="${DERLEME_AYNASI:+$DERLEME_AYNASI/pardus}"; D_DEPO="${D_DEPO:-$DEPO}"

IS=$(mktemp -d); trap 'rm -rf "$IS"' EXIT
# Kaynağı derleme dışı dosyalar olmadan kopyala; Cargo.lock crates.io sürümlerini
# sabitler, Pardus'taki sürümlerle yeniden çözülmesi için çıkarılır.
mkdir -p "$IS/kaynak"
tar -C "$U" --exclude=./target --exclude=./Cargo.lock -cf - . | tar -C "$IS/kaynak" -xf -
mkdir -p "$IS/kaynak/.cargo"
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
cd /derleme
export CARGO_HOME=/derleme/.cargo-ev
echo "rustc: $(rustc --version)"
cargo build --release --offline
cargo test --release --offline
echo "Kullanılan crate sürümleri (Pardus paketleri):"
awk -F'"' '/^name = /{ad=$2} /^version = /&&ad~/^(gtk4|libadwaita|glib|gio)$/{printf "  %s %s", ad, $2} END{print ""}' Cargo.lock
SH

echo ">> Pardus 25 arm64 derleme chroot'u: $DERLEME_PAKETLERI"
mmdebstrap \
    --architectures="$MIMARI" \
    --variant=apt \
    --hook-dir=/usr/share/mmdebstrap/hooks/merged-usr \
    --keyring="$ANAHTAR" \
    --include="$DERLEME_PAKETLERI" \
    --aptopt='Acquire::Retries "5"' \
    --customize-hook="mkdir -p \"\$1/derleme\" && cp -a '$IS/kaynak/.' \"\$1/derleme/\" && cp '$IS/derle.sh' \"\$1/derle.sh\"" \
    --customize-hook="chroot \"\$1\" sh /derle.sh" \
    --customize-hook="copy-out /derleme/target/release/$AD /derleme/Cargo.lock '$IS'" \
    "$SURUM-deb" /dev/null \
    "deb $D_DEPO $SURUM $BILESENLER" "deb $D_DEPO $SURUM-deb $BILESENLER"

[ -x "$IS/$AD" ] || { echo "HATA: derlenmiş ikili çıkmadı"; exit 1; }
cp "$IS/Cargo.lock" "$CIKTI/$AD-pardus.Cargo.lock"
bash "$KOK/scripts/uygulama-paketle.sh" "$AD" "$IS/$AD" "$CIKTI"
echo ">> Bitti: $(ls "$CIKTI"/*.deb)"
