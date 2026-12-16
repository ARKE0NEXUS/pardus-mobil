#!/bin/bash
# Builds applications under uygulamalar/<name>/ inside a clean Pardus 25 chroot
# using ONLY Pardus archive dependencies (no crates.io network fetches), runs
# unit tests, collects license notices, and outputs Debian packages.
# Usage: sudo ./scripts/build-apps-chroot.sh <output-dir> [app ...]
set -euo pipefail
ROOT_DIR="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
# shellcheck source=../config/pardusm.conf
source "$ROOT_DIR/config/pardusm.conf"

ARCH="${PARDUSM_ARCH:-${PARDUSM_MIMARI:-$MIMARI}}"
RELEASE="${RELEASE:-$SURUM}"
REPO="${REPO:-$DEPO}"
COMPONENTS="${COMPONENTS:-$BILESENLER}"
BUILD_MIRROR="${BUILD_MIRROR:-${DERLEME_AYNASI:-}}"

OUT_DIR="${1:?output directory is required}"
shift
APPS=("$@")
if [ ${#APPS[@]} -eq 0 ]; then
    for manifest in "$ROOT_DIR"/uygulamalar/*/Cargo.toml "$ROOT_DIR"/uygulamalar/*/CMakeLists.txt; do
        [ -f "$manifest" ] && APPS+=("$(basename "$(dirname "$manifest")")")
    done
fi
for app in "${APPS[@]}"; do
    [ -f "$ROOT_DIR/uygulamalar/$app/Cargo.toml" ] || [ -f "$ROOT_DIR/uygulamalar/$app/CMakeLists.txt" ] \
        || { echo "ERROR: neither Cargo.toml nor CMakeLists.txt found under uygulamalar/$app" >&2; exit 1; }
done
[ "$(id -u)" -eq 0 ] || { echo "Root privileges required: sudo $0 $OUT_DIR ${APPS[*]}" >&2; exit 1; }
command -v mmdebstrap >/dev/null || { echo "ERROR: mmdebstrap not found" >&2; exit 1; }
mkdir -p "$OUT_DIR"
OUT_DIR="$(cd "$OUT_DIR" && pwd)"

BUILD_DEPS="cargo,rustc,gcc,g++,cmake,libc6-dev,pkgconf,librust-gtk4-dev,librust-libadwaita-dev,libgtk-4-dev,libadwaita-1-dev,qt6-base-dev,qt6-wayland-dev,liblayershellqtinterface-dev,libwayland-dev,libpam0g-dev"

PARDUSM_ARCH="$ARCH" bash "$ROOT_DIR/scripts/update-index.sh" >/dev/null
KEYRING=$(PARDUSM_ARCH="$ARCH" bash "$ROOT_DIR/scripts/pardus-key.sh")
B_REPO="${BUILD_MIRROR:+$BUILD_MIRROR/pardus}"
B_REPO="${B_REPO:-$REPO}"

WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
mkdir -p "$WORK/src/.cargo" "$WORK/out"
for app in "${APPS[@]}"; do
    mkdir -p "$WORK/src/$app"
    # Exclude Cargo.lock so offline build resolves strictly against /usr/share/cargo/registry
    tar -C "$ROOT_DIR/uygulamalar/$app" --exclude=./target --exclude=./build --exclude=./Cargo.lock -cf - . \
        | tar -C "$WORK/src/$app" -xf -
done
cat > "$WORK/src/.cargo/config.toml" <<'TOML'
[source.crates-io]
replace-with = "pardus"

[source.pardus]
directory = "/usr/share/cargo/registry"

[net]
offline = true
TOML

cat > "$WORK/build-inner.sh" <<'SH'
#!/bin/sh
set -eu
export CARGO_HOME=/build/.cargo-home
echo "rustc: $(rustc --version); $(g++ --version | head -n1); cmake $(cmake --version | head -n1 | cut -d" " -f3)"
mkdir -p /build/out
for app in "$@"; do
    echo ">> $app"
    cd "/build/$app"
    if [ -f CMakeLists.txt ]; then
        echo "Qt $(dpkg-query -W -f='${Version}' qt6-base-dev), layer-shell-qt $(dpkg-query -W -f='${Version}' liblayershellqtinterface-dev)"
        cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_COMPILE_WARNING_AS_ERROR=ON
        cmake --build build -j"$(nproc)"
        ctest --test-dir build --output-on-failure
        if readelf -d "build/$app" | grep -E 'libQt6(Qml|Quick)'; then
            echo "ERROR: $app must not link QML or Qt Quick" >&2
            exit 1
        fi
        readelf -d "build/$app" | sed -n 's/.*(NEEDED).*\[\(.*\)\]/  needed: \1/p'
        strip -o "/build/out/$app" "build/$app"
        continue
    fi
    cargo build --release --offline
    cargo test --release --offline
    printf 'Crate versions used:'
    awk -F'"' '/^name = /{n=$2} /^version = /&&n~/^(gtk4|libadwaita|gtk4-layer-shell|glib|gio)$/{printf "  %s %s", n, $2} END{print ""}' Cargo.lock
    cp "target/release/$app" /build/out/
    cp Cargo.lock "/build/out/$app-pardus.Cargo.lock"

    LIC_DIR="/build/out/$app-licenses"
    mkdir -p "$LIC_DIR"
    : > "$LIC_DIR/crates.tsv"
    awk -F'"' '/^\[\[package\]\]/{n="";s=0} /^name = /{n=$2} /^version = /{v=$2}
               /^source = /{s=1} /^$/{if(n!=""&&s)print n, v; n=""}
               END{if(n!=""&&s)print n, v}' Cargo.lock |
    while read -r crate ver; do
        reg="/usr/share/cargo/registry/$crate-$ver"
        if [ ! -d "$reg" ]; then echo "WARNING: $reg not found (missing license metadata)" >&2; continue; fi
        lic=$(sed -n 's/^license *= *"\(.*\)"$/\1/p' "$reg/Cargo.toml" | head -n1)
        authors=$(awk '/^authors *= *\[/{f=1} f{print} f&&/\]/{exit}' "$reg/Cargo.toml" |
                  tr -d '\n' | sed 's/^authors *= *\[//; s/,* *\]$//; s/"//g; s/  */ /g; s/^ //')
        pkg=$(dpkg -S "$reg" 2>/dev/null | head -n1 | cut -d: -f1)
        src_pkg=$(dpkg-query -W -f='${source:Package}\t${source:Version}' "$pkg" 2>/dev/null) ||
            src_pkg=$(printf '?\t?')
        printf '%s\t%s\t%s\t%s\t%s\n' "$crate" "$ver" "${lic:-?}" "${authors:--}" "$src_pkg" >> "$LIC_DIR/crates.tsv"
        for f in "$reg"/LICENSE* "$reg"/LICENCE* "$reg"/COPYING* "$reg"/UNLICENSE*; do
            if [ -f "$f" ]; then cp "$f" "$LIC_DIR/$crate-$ver.${f##*/}"; fi
        done
    done
    echo "license trace: $(wc -l < "$LIC_DIR/crates.tsv") crates"
done
SH

echo ">> Starting Pardus 25 $ARCH app build chroot: ${APPS[*]}"
mmdebstrap \
    --architectures="$ARCH" \
    --variant=apt \
    --hook-dir=/usr/share/mmdebstrap/hooks/merged-usr \
    --keyring="$KEYRING" \
    --include="$BUILD_DEPS" \
    --aptopt='Acquire::Retries "5"' \
    --customize-hook="mkdir -p \"\$1/build\" && cp -a '$WORK/src/.' \"\$1/build/\" && cp '$WORK/build-inner.sh' \"\$1/build-inner.sh\"" \
    --customize-hook="chroot \"\$1\" sh /build-inner.sh ${APPS[*]}" \
    --customize-hook="sync-out /build/out '$WORK/out'" \
    "$RELEASE-deb" /dev/null \
    "deb $B_REPO $RELEASE $COMPONENTS" "deb $B_REPO $RELEASE-deb $COMPONENTS"

for app in "${APPS[@]}"; do
    [ -x "$WORK/out/$app" ] || { echo "ERROR: compiled binary missing for $app" >&2; exit 1; }
    if [ -f "$ROOT_DIR/uygulamalar/$app/CMakeLists.txt" ]; then
        bash "$ROOT_DIR/scripts/package-app.sh" "$app" "$WORK/out/$app" "$OUT_DIR"
        continue
    fi
    cp "$WORK/out/$app-pardus.Cargo.lock" "$OUT_DIR/"
    [ -s "$WORK/out/$app-licenses/crates.tsv" ] || { echo "ERROR: crate license trace missing for $app" >&2; exit 1; }
    bash "$ROOT_DIR/scripts/package-app.sh" "$app" "$WORK/out/$app" "$OUT_DIR" "" "$WORK/out/$app-licenses"
done
echo ">> Done:"; ls -1 "$OUT_DIR"/*.deb
