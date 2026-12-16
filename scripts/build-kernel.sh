#!/bin/bash
# Builds the Pardus Mobil kernel from verified Debian/Mobian source inside a
# Pardus 25 arm64 chroot using `make bindeb-pkg` + config/cekirdek/<family>.ek.
# Usage: sudo ./scripts/build-kernel.sh [--family <family>] [--hardening] <output-dir>
set -euo pipefail
ROOT_DIR="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
# shellcheck source=../config/pardusm.conf
source "$ROOT_DIR/config/pardusm.conf"

ARCH="${PARDUSM_ARCH:-$MIMARI}"
RELEASE="${RELEASE:-$SURUM}"
REPO="${REPO:-$DEPO}"
COMPONENTS="${COMPONENTS:-$BILESENLER}"
BUILD_MIRROR="${BUILD_MIRROR:-${DERLEME_AYNASI:-}}"
PM_DATA_DIR="${PARDUSM_DATA:-$PARDUSM_VERI}"

FAMILY="${PARDUSM_KERNEL_FAMILY:-${PARDUSM_CEKIRDEK_AILE:-sdm845}}"
HARDENING="${PARDUSM_KERNEL_HARDENING:-0}"
OUT_DIR=""
while [ $# -gt 0 ]; do
    case "$1" in
        --family|--aile)
            [ $# -ge 2 ] || { echo "ERROR: --family requires a value" >&2; exit 2; }
            FAMILY="$2"; shift 2 ;;
        --hardening|--sertlestir)
            HARDENING=1; shift ;;
        -h|--help|--yardim)
            echo "Usage: sudo $0 [--family <family>] [--hardening] <output-dir>"
            echo "Available kernel fragments: $(find "$ROOT_DIR/config/cekirdek" -maxdepth 1 -name '*.ek' -printf '%f\n' | sed 's/\.ek$//' | sort | tr '\n' ' ')"
            exit 0 ;;
        -*)
            echo "ERROR: unknown option: $1" >&2; exit 2 ;;
        *)
            [ -z "$OUT_DIR" ] || { echo "ERROR: unexpected argument: $1" >&2; exit 2; }
            OUT_DIR="$1"; shift ;;
    esac
done
[ -n "$OUT_DIR" ] || { echo "Usage: sudo $0 [--family <family>] <output-dir>" >&2; exit 2; }
[[ "$FAMILY" =~ ^[a-z0-9][a-z0-9-]*$ ]] || { echo "ERROR: invalid SoC family: $FAMILY" >&2; exit 2; }
FRAG_FILE="$ROOT_DIR/config/cekirdek/$FAMILY.ek"
[ -f "$FRAG_FILE" ] || { echo "ERROR: kernel config fragment not found: $FRAG_FILE" >&2; exit 1; }

[ "$(id -u)" -eq 0 ] || { echo "Root privileges required: sudo $0 --family $FAMILY $OUT_DIR" >&2; exit 1; }
command -v mmdebstrap >/dev/null || { echo "ERROR: mmdebstrap not found" >&2; exit 1; }
mkdir -p "$OUT_DIR"
OUT_DIR="$(cd "$OUT_DIR" && pwd)"
POOL_DIR="$PM_DATA_DIR/depo/www/pool"

DSC=$(find "$POOL_DIR" -name "linux-*-${FAMILY}_*.dsc" | sort -V | tail -n1)
BIN_DEB=$(find "$POOL_DIR" -name "linux-image-*-${FAMILY}_*_${ARCH}.deb" ! -name '*-pardusm-*' | sort -V | tail -n1)
[ -n "$DSC" ] || { echo "ERROR: $FAMILY kernel source package not found in pool (run fetch-external-pkgs.sh first)" >&2; exit 1; }
[ -n "$BIN_DEB" ] || { echo "ERROR: $FAMILY kernel binary package not found in pool" >&2; exit 1; }
echo ">> SoC family: $FAMILY ($ARCH)"
echo ">> Source: ${DSC##*/}"
echo ">> Base config: ${BIN_DEB##*/}"

WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
mkdir -p "$WORK/build" "$WORK/out"
awk '/^Files:/{f=1;next} /^$/||/^[^ ]/{f=0} f&&NF>=3{print $3}' "$DSC" | while read -r f; do
    cp "$(dirname "$DSC")/$f" "$WORK/build/"
done
cp "$DSC" "$BIN_DEB" "$WORK/build/"
grep -vE '^\s*(#|$)' "$FRAG_FILE" > "$WORK/build/fragment.txt"
if [ "$HARDENING" = "1" ] || [ "$HARDENING" = "true" ]; then
    KSPP_FRAG="$ROOT_DIR/config/cekirdek/kspp-hardening.ek"
    [ -f "$KSPP_FRAG" ] || { echo "ERROR: KSPP fragment not found: $KSPP_FRAG" >&2; exit 1; }
    grep -vE '^\s*(#|$)' "$KSPP_FRAG" >> "$WORK/build/fragment.txt"
    echo ">> Kernel hardening: enabled (config/cekirdek/kspp-hardening.ek)"
fi

cat > "$WORK/build-inner.sh" <<'SH'
#!/bin/sh
set -eu
cd /build
echo "gcc: $(gcc --version | head -n1)"
dpkg-source --no-check -x ./*.dsc src >/dev/null
mkdir bin && dpkg-deb -x ./linux-image-*.deb bin
cd src
rm -rf debian
cp ../bin/boot/config-* .config
echo "Base kernel config: $(ls ../bin/boot/config-*)"
while read -r cfg_arg; do
    # shellcheck disable=SC2086
    ./scripts/config $cfg_arg
done < ../fragment.txt
make olddefconfig >/dev/null
echo "Fragment settings:"
grep -E '^CONFIG_(LOCALVERSION|LRU_GEN|LRU_GEN_ENABLED|PSI|TCP_CONG_BBR|SECURITY_LANDLOCK|SLAB_FREELIST_HARDENED|ARM64_PTR_AUTH)=' .config | sed 's/^/  /' || true
KREL=$(make -s kernelrelease)
echo ">> Kernel release: $KREL (building with $(nproc) cores)"
START=$(date +%s)
make -j"$(nproc)" bindeb-pkg KDEB_PKGVERSION="$(make -s kernelversion)-1pardusm1" \
    KBUILD_BUILD_USER=pardusm KBUILD_BUILD_HOST=pardus-mobil >/build/build.log 2>&1 \
    || { tail -n 80 /build/build.log; exit 1; }
echo ">> Build duration: $(( $(date +%s) - START )) sec"
mkdir -p /build/out
cp ../linux-image-*pardusm*.deb ../linux-headers-*pardusm*.deb /build/out/ 2>/dev/null || true
cp .config "/build/out/config-$KREL"
tail -n 20 /build/build.log > /build/out/build-tail.log
SH

echo ">> Starting Pardus 25 $ARCH kernel build chroot"
PARDUSM_ARCH="$ARCH" bash "$ROOT_DIR/scripts/update-index.sh" >/dev/null
KEYRING=$(PARDUSM_ARCH="$ARCH" bash "$ROOT_DIR/scripts/pardus-key.sh")
B_REPO="${BUILD_MIRROR:+$BUILD_MIRROR/pardus}"
B_REPO="${B_REPO:-$REPO}"

mmdebstrap \
    --architectures="$ARCH" \
    --variant=apt \
    --hook-dir=/usr/share/mmdebstrap/hooks/merged-usr \
    --keyring="$KEYRING" \
    --include="build-essential,bc,bison,flex,libssl-dev,libelf-dev,dwarves,kmod,cpio,rsync,dpkg-dev,fakeroot,python3,zstd,xz-utils,debhelper" \
    --aptopt='Acquire::Retries "5"' \
    --customize-hook="mkdir -p \"\$1/build\" && cp -a '$WORK/build/.' \"\$1/build/\" && cp '$WORK/build-inner.sh' \"\$1/build-inner.sh\"" \
    --customize-hook="chroot \"\$1\" sh /build-inner.sh" \
    --customize-hook="sync-out /build/out '$WORK/out'" \
    "$RELEASE-deb" /dev/null \
    "deb $B_REPO $RELEASE $COMPONENTS" "deb $B_REPO $RELEASE-deb $COMPONENTS"

cp "$WORK/out/"* "$OUT_DIR/"
ls "$OUT_DIR"/linux-image-*pardusm*.deb >/dev/null 2>&1 || { echo "ERROR: kernel package was not produced" >&2; exit 1; }
{
    echo "Pardus Mobil $FAMILY kernel (experimental; verify on device)"
    echo "Source package: ${DSC##*/} (signature + SHA256 verified)"
    echo "Base config: ${BIN_DEB##*/}"
    echo "Fragment: config/cekirdek/$FAMILY.ek"
    [ "$HARDENING" = "1" ] || [ "$HARDENING" = "true" ] && echo "Hardening: config/cekirdek/kspp-hardening.ek"
    for d in "$OUT_DIR"/*.deb; do echo "$(basename "$d")  $(sha256sum "$d" | cut -d' ' -f1)"; done
} > "$OUT_DIR/REPORT.txt"
cat "$OUT_DIR/REPORT.txt"
