#!/bin/bash
# Pardus Mobil image builder
# Usage:   sudo ./build.sh [device]         (default device: qemu)
# Devices: cihazlar/<name>/cihaz.conf
set -euo pipefail
trap 'echo "ERROR: build.sh failed at line $LINENO (exit $?)" >&2' ERR

ROOT_DIR="$(cd "$(dirname "$(readlink -f "$0")")" && pwd)"
DEVICE="${1:-qemu}"

if [ "$(id -u)" -ne 0 ]; then
    echo "Root privileges required; re-executing with sudo..."
    exec sudo -E "$0" "$@"
fi

# Isolate rootfs mounts in a private mount namespace. If a daemon started
# during build (e.g. polkitd) propagates mounts into its own namespace, they
# remain busy after umount and resize2fs will corrupt the image.
if [ -z "${PARDUSM_PRIVATE_NS:-}" ] && command -v unshare >/dev/null; then
    export PARDUSM_PRIVATE_NS=1
    exec unshare --mount --propagation private -- bash "$(readlink -f "$0")" "$@"
fi

# shellcheck source=config/pardusm.conf
source "$ROOT_DIR/config/pardusm.conf"
DEVICE_DIR="$ROOT_DIR/cihazlar/$DEVICE"
[ -f "$DEVICE_DIR/cihaz.conf" ] || { echo "ERROR: device config not found: $DEVICE_DIR/cihaz.conf"; exit 1; }
# shellcheck disable=SC1091
source "$DEVICE_DIR/cihaz.conf"

# Normalize config keys from pardusm.conf / cihaz.conf to English identifiers
RELEASE="${RELEASE:-${SURUM:?}}"
ARCH="${ARCH:-${MIMARI:?}}"
REPO="${REPO:-${DEPO:?}}"
SECURITY_REPO="${SECURITY_REPO:-${GUVENLIK_DEPO:?}}"
COMPONENTS="${COMPONENTS:-${BILESENLER:?}}"
BUILD_MIRROR="${BUILD_MIRROR:-${DERLEME_AYNASI:-}}"
PM_DATA_DIR="${PARDUSM_DATA:-${PARDUSM_VERI:?}}"
PM_REPO_BRANCH="${PARDUSM_REPO_BRANCH:-${PARDUSM_DEPO_DALI:?}}"
PM_REPO_URL="${PARDUSM_REPO_URL:-${PARDUSM_DEPO_URL:-}}"
PM_USER="${PM_USER:-${KULLANICI:?}}"
PM_PASSWORD="${PM_PASSWORD:-${PAROLA:?}}"
PM_HOSTNAME="${PM_HOSTNAME:-${MAKINE_ADI:?}}"
PM_LOCALE="${PM_LOCALE:-${DIL:?}}"
PM_TIMEZONE="${PM_TIMEZONE:-${SAAT_DILIMI:?}}"
PM_KEYMAP="${PM_KEYMAP:-${KLAVYE:?}}"
PM_ROOT_LABEL="${PM_ROOT_LABEL:-${KOK_ETIKET:?}}"
OUTPUT_TYPE="${OUTPUT_TYPE:-${CIKTI_TURU:?}}"
DEVICE_PACKAGES="${DEVICE_PACKAGES:-${CIHAZ_PAKETLERI:-${CEKIRDEK_PAKETLERI:-} ${EK_PAKETLER:-}}}"
KERNEL_CMDLINE="${KERNEL_CMDLINE:-${CEKIRDEK_KOMUT:-}}"
APT_PIN="${APT_PIN:-${APT_SABIT:-}}"
ANDROID_MODELS="${ANDROID_MODELS:-${ANDROID_MODELLER:-}}"
ANDROID_BOOT_LIMIT_MB="${ANDROID_BOOT_LIMIT_MB:-${ANDROID_BOOT_SINIR_MB:-64}}"

# Keep work and output directories on native Linux storage (/srv) rather than
# /mnt/c or /var/tmp (WSL /mnt/c is slow/perm-broken; /var/tmp is pruned every 30d).
WORK="${PARDUSM_WORK:-${PARDUSM_IS:-$PM_DATA_DIR/is}}/$DEVICE"
OUT="${PARDUSM_OUT:-${PARDUSM_CIKTI:-$PM_DATA_DIR/cikti}}/$DEVICE"
ROOTFS="$WORK/rootfs"
mkdir -p "$WORK" "$OUT"

step() { printf '\n\033[1;33m==> %s\033[0m\n' "$*"; }

# Free-space check: under WSL, 'df /' reports the virtual VHD size, while the
# real physical limit is the host C: drive (/mnt/c).
free_mb() { echo $(( $(df --output=avail -k "$1" | tail -n1) / 1024 )); }
REQUIRED_MB=$(( ${PARDUSM_REQUIRED_GB:-${PARDUSM_GEREKEN_GB:-2}} * 1024 ))
MIN_FREE_MB="${PARDUSM_MIN_FREE_MB:-${PARDUSM_ALT_SINIR_MB:-1024}}"
for check_path in /mnt/c "$WORK"; do
    [ -d "$check_path" ] || continue
    if [ "$(free_mb "$check_path")" -lt "$REQUIRED_MB" ]; then
        echo "ERROR: only $(free_mb "$check_path") MB free on $check_path; at least $REQUIRED_MB MB required."
        exit 1
    fi
done

ROOT_IMG="$OUT/pardusm-$DEVICE-rootfs.img"
detach_mounts() {
    if mountpoint -q "$ROOTFS" 2>/dev/null; then
        umount -R "$ROOTFS" 2>/dev/null || {
            echo "Rootfs busy; stopping leftover processes inside chroot..." >&2
            fuser -k -TERM -m "$ROOTFS" 2>/dev/null || true
            sleep 3
            fuser -k -KILL -m "$ROOTFS" 2>/dev/null || true
            sleep 1
            umount -R "$ROOTFS" 2>/dev/null || umount -lR "$ROOTFS" || true
        }
    fi
    local loop_dev img_file
    for img_file in "$ROOT_IMG" "$ROOT_IMG.luks"; do
        for loop_dev in $(losetup -j "$img_file" 2>/dev/null | cut -d: -f1); do
            losetup -d "$loop_dev" 2>/dev/null || true
        done
    done
}

cleanup() {
    [ -n "${WATCHER_PID:-}" ] && kill "$WATCHER_PID" 2>/dev/null || true
    if [ -n "${MMDEBSTRAP_PID:-}" ] && kill -0 "$MMDEBSTRAP_PID" 2>/dev/null; then
        kill -TERM "$MMDEBSTRAP_PID" 2>/dev/null || true
        sleep 5
        kill -KILL "$MMDEBSTRAP_PID" 2>/dev/null || true
    fi
    if [ -n "${LUKS_MAPPER:-}" ] && [ -e "/dev/mapper/$LUKS_MAPPER" ]; then
        cryptsetup close "$LUKS_MAPPER" 2>/dev/null || true
    fi
    detach_mounts
    rm -f "$ROOT_IMG.luks"
}
trap cleanup EXIT
trap 'exit 143' TERM INT

# Background disk watchdog for WSL hosts
if [ -d /mnt/c ]; then
    (
        while sleep 10; do
            if [ "$(free_mb /mnt/c)" -lt "$MIN_FREE_MB" ]; then
                echo "ERROR: less than $MIN_FREE_MB MB free on /mnt/c; aborting build." >&2
                kill -TERM $$ 2>/dev/null || true
                exit 0
            fi
        done
    ) &
    WATCHER_PID=$!
fi

# Build options (support both English and legacy Turkish environment variables)
ENCRYPTED="${PARDUSM_ENCRYPTED:-${PARDUSM_SIFRELI:-0}}"
SHELL_DEFAULT="${PARDUSM_SHELL:-${PARDUSM_KABUK:-0}}"
KERNEL_CHOICE="${PARDUSM_KERNEL:-${PARDUSM_CEKIRDEK:-default}}"
[ "$KERNEL_CHOICE" = "varsayilan" ] && KERNEL_CHOICE="default"
case "$KERNEL_CHOICE" in
    default|mobian|pardusm) ;;
    *) echo "ERROR: invalid PARDUSM_KERNEL='$KERNEL_CHOICE' (expected: default, mobian, pardusm)" >&2; exit 1 ;;
esac

TOOLS=(mmdebstrap mkfs.ext4 curl dpkg-deb)
[ "$ENCRYPTED" = 1 ] && TOOLS+=(cryptsetup)
[ "$OUTPUT_TYPE" = uefi ] && TOOLS+=(mkfs.vfat mmd mcopy sfdisk)
for tool in "${TOOLS[@]}"; do
    command -v "$tool" >/dev/null || { echo "ERROR: '$tool' not found. Run: sudo ./scripts/setup-host.sh"; exit 1; }
done

if [ "$(dpkg --print-architecture)" != "$ARCH" ]; then
    case "$ARCH" in
        arm64) BINFMT=qemu-aarch64 ;;
        amd64) BINFMT=qemu-x86_64 ;;
        *) BINFMT="qemu-$ARCH" ;;
    esac
    [ -e "/proc/sys/fs/binfmt_misc/$BINFMT" ] || {
        echo "ERROR: binfmt handler $BINFMT for $ARCH is not registered. Run: sudo ./scripts/setup-host.sh"
        exit 1
    }
fi

# ---------------------------------------------------------------------------
step "1/6 Repository configuration ($RELEASE, $ARCH)"
TARGET_SOURCES=(
    "deb $REPO $RELEASE $COMPONENTS"
    "deb $REPO $RELEASE-deb $COMPONENTS"
    "deb $SECURITY_REPO $RELEASE-deb $COMPONENTS"
)
B_REPO="${BUILD_MIRROR:+$BUILD_MIRROR/pardus}"; B_REPO="${B_REPO:-$REPO}"
B_SEC="${BUILD_MIRROR:+$BUILD_MIRROR/guvenlik}"; B_SEC="${B_SEC:-$SECURITY_REPO}"
BUILD_SOURCES=(
    "deb $B_REPO $RELEASE $COMPONENTS"
    "deb $B_REPO $RELEASE-deb $COMPONENTS"
    "deb $B_SEC $RELEASE-deb $COMPONENTS"
)

PM_REPO="$PM_DATA_DIR/depo/www"
PM_KEY="$PM_REPO/pardusm-depo.gpg"
if [ ! -f "$PM_REPO/dists/$PM_REPO_BRANCH/InRelease" ] || [ ! -f "$PM_KEY" ]; then
    echo "ERROR: Pardus Mobil local repository missing: $PM_REPO"
    echo "       Run: ./scripts/init-repo.sh && ./scripts/build-packages.sh"
    exit 1
fi
BUILD_SOURCES+=("deb file://$PM_REPO $PM_REPO_BRANCH main")
if [ -n "$PM_REPO_URL" ]; then
    TARGET_SOURCES+=("deb [signed-by=/usr/share/keyrings/pardusm-depo.gpg] $PM_REPO_URL $PM_REPO_BRANCH main")
fi
printf '%s\n' "${BUILD_SOURCES[@]}"

# ---------------------------------------------------------------------------
step "2/6 Archive keys and package list verification"
PARDUSM_ARCH="$ARCH" bash "$ROOT_DIR/scripts/update-index.sh"
INDEX_DIR="$PM_DATA_DIR/indeks/$ARCH"
ALL_PACKAGES="$INDEX_DIR/tum.txt"

PARDUS_KEY=$(PARDUSM_ARCH="$ARCH" bash "$ROOT_DIR/scripts/pardus-key.sh")
cat "$PARDUS_KEY" "$PM_KEY" > "$WORK/keys.gpg"

read_pkg_list() { grep -hvE '^\s*(#|$)' "$@" | awk '{print $1}'; }
CUSTOM_KERNEL_PKG=""
if [ "$KERNEL_CHOICE" = pardusm ]; then
    CUSTOM_KERNEL_PKG=$(grep -E "^linux-image-[0-9].*-pardusm-${DEVICE}$" "$ALL_PACKAGES" | sort -V | tail -n1 || true)
    if [ -z "$CUSTOM_KERNEL_PKG" ]; then
        echo "ERROR: PARDUSM_KERNEL=pardusm requested, but linux-image-*-pardusm-${DEVICE} is not in the local repo." >&2
        echo "       Build with: sudo ./scripts/build-kernel.sh --family $DEVICE output && reprepro includedeb" >&2
        exit 1
    fi
    echo "Selected Pardus Mobil kernel: $CUSTOM_KERNEL_PKG"
fi

mapfile -t PACKAGES < <(
    {
        read_pkg_list "$ROOT_DIR"/config/paketler/*.list
        if [ -n "${DEVICE_PACKAGES// /}" ]; then
            # shellcheck disable=SC2086
            printf '%s\n' $DEVICE_PACKAGES
        fi
        if [ -n "$CUSTOM_KERNEL_PKG" ]; then
            printf '%s\n' "$CUSTOM_KERNEL_PKG"
        fi
    } | grep -v '^$' | sort -u
)
MISSING=()
for pkg in "${PACKAGES[@]}"; do grep -qxF "$pkg" "$ALL_PACKAGES" || MISSING+=("$pkg"); done
if [ ${#MISSING[@]} -gt 0 ]; then
    echo "ERROR: packages missing from Pardus / Pardus Mobil repos: ${MISSING[*]}"
    echo "       For internal packages run: ./scripts/build-packages.sh"
    exit 1
fi
echo "Packages to install: ${PACKAGES[*]}"

# ---------------------------------------------------------------------------
step "3/6 Root filesystem (mmdebstrap) - this takes a while"
# Install directly into a sparse loop-mounted ext4 image with 'discard' enabled
# so deleted temp files (.deb caches) reclaim space during build.
detach_mounts
rm -rf "$ROOTFS" "$ROOT_IMG" "$ROOT_IMG.luks"
mkdir -p "$ROOTFS" "$WORK"
# Pass initial password via a 0600 file rather than kernel/chroot argv
( umask 077; printf '%s:%s\n' "$PM_USER" "$PM_PASSWORD" > "$WORK/password" )
truncate -s "${PARDUSM_IMAGE_MAX_GB:-${PARDUSM_IMAJ_UST_GB:-12}}G" "$ROOT_IMG"
mkfs.ext4 -q -L "$PM_ROOT_LABEL" "$ROOT_IMG"
mount -o loop,discard "$ROOT_IMG" "$ROOTFS"
INCLUDE_CSV=$(IFS=,; echo "${PACKAGES[*]}")

DEVICE_HOOK=()
if [ -f "$DEVICE_DIR/customize.sh" ]; then
    DEVICE_HOOK=(
        --customize-hook="cp '$DEVICE_DIR/customize.sh' \"\$1/tmp/device-customize.sh\""
        --customize-hook="chroot \"\$1\" /bin/bash /tmp/device-customize.sh"
    )
elif [ -f "$DEVICE_DIR/ozellestir.sh" ]; then
    DEVICE_HOOK=(
        --customize-hook="cp '$DEVICE_DIR/ozellestir.sh' \"\$1/tmp/device-customize.sh\""
        --customize-hook="chroot \"\$1\" /bin/bash /tmp/device-customize.sh"
    )
fi

PIN_HOOK=()
if [ -n "$APT_PIN" ]; then
    for entry in $APT_PIN; do
        printf 'Package: %s\nPin: version %s\nPin-Priority: 1001\n\n' "${entry%%=*}" "${entry#*=}"
    done > "$WORK/apt-pin"
    PIN_HOOK=(
        --setup-hook="mkdir -p \"\$1/etc/apt/preferences.d\" && cp '$WORK/apt-pin' \"\$1/etc/apt/preferences.d/pardusm-build\""
        --customize-hook="rm -f \"\$1/etc/apt/preferences.d/pardusm-build\""
    )
fi

# Encryption hook MUST run before customize.sh because customize.sh clears apt lists
ENCRYPT_HOOK=()
ENCRYPTED_UUID=""
if [ "$ENCRYPTED" = 1 ]; then
    ENCRYPTED_UUID=$(cat /proc/sys/kernel/random/uuid)
    ENCRYPT_HOOK=(
        --customize-hook="cp '$ROOT_DIR/hooks/encrypt.sh' \"\$1/tmp/encrypt.sh\""
        --customize-hook="chroot \"\$1\" env ENCRYPTED_UUID='$ENCRYPTED_UUID' PM_DEVICE='$DEVICE' /bin/bash /tmp/encrypt.sh"
    )
fi

OVERLAY=()
for dir in "$ROOT_DIR/overlay" "$DEVICE_DIR/overlay"; do
    [ -d "$dir" ] && OVERLAY+=(--customize-hook="cp -a '$dir/.' \"\$1/\"")
done

# Pardus 25 (trixie base) uses merged-/usr; pass the hook explicitly because
# mmdebstrap does not map the "yirmibes" codename alias automatically.
mmdebstrap \
    --architectures="$ARCH" \
    --variant=important \
    --skip=check/empty \
    --hook-dir=/usr/share/mmdebstrap/hooks/merged-usr \
    "${PIN_HOOK[@]}" \
    --keyring="$WORK/keys.gpg" \
    --include="$INCLUDE_CSV" \
    --aptopt='Acquire::Retries "5"' \
    --dpkgopt='path-exclude=/usr/share/doc/*' \
    --dpkgopt='path-include=/usr/share/doc/*/copyright' \
    --customize-hook="chroot \"\$1\" env DEBIAN_FRONTEND=noninteractive apt-get -y -o Dpkg::Options::=--force-confold dist-upgrade" \
    "${OVERLAY[@]}" \
    "${ENCRYPT_HOOK[@]}" \
    --customize-hook="cp '$ROOT_DIR/hooks/customize.sh' \"\$1/tmp/customize.sh\"" \
    --customize-hook="( umask 077; cp '$WORK/password' \"\$1/tmp/.password\" )" \
    --customize-hook="chroot \"\$1\" env PM_USER='$PM_USER' PM_HOSTNAME='$PM_HOSTNAME' PM_LOCALE='$PM_LOCALE' PM_TIMEZONE='$PM_TIMEZONE' PM_KEYMAP='$PM_KEYMAP' PM_ROOT_LABEL='$PM_ROOT_LABEL' PM_DEVICE='$DEVICE' PM_SHELL='$SHELL_DEFAULT' /bin/bash /tmp/customize.sh" \
    "${DEVICE_HOOK[@]}" \
    --customize-hook="rm -f \"\$1/tmp/device-customize.sh\" \"\$1/tmp/.password\"" \
    --hook-dir=/usr/share/mmdebstrap/hooks/file-mirror-automount \
    "$RELEASE-deb" "$ROOTFS" "${BUILD_SOURCES[@]}" &
MMDEBSTRAP_PID=$!
wait "$MMDEBSTRAP_PID"
MMDEBSTRAP_PID=""

# Replace build mirror sources with persistent target sources
printf '%s\n' "${TARGET_SOURCES[@]}" > "$ROOTFS/etc/apt/sources.list"
rm -f "$ROOTFS"/etc/apt/sources.list.d/*.list "$ROOTFS"/etc/apt/sources.list.d/*.sources 2>/dev/null || true
if [ -n "$PM_REPO_URL" ]; then
    install -Dm644 "$PM_KEY" "$ROOTFS/usr/share/keyrings/pardusm-depo.gpg"
fi

# ---------------------------------------------------------------------------
step "4/6 Kernel, initrd, and boot artifacts"
if [ "$KERNEL_CHOICE" = pardusm ]; then
    VMLINUZ=$(find "$ROOTFS/boot" -maxdepth 1 -name "vmlinuz-*-pardusm-${DEVICE}" | sort -V | tail -n1)
else
    VMLINUZ=$(find "$ROOTFS/boot" -maxdepth 1 -name 'vmlinuz-*' ! -name '*-pardusm-*' | sort -V | tail -n1)
    [ -n "$VMLINUZ" ] || VMLINUZ=$(find "$ROOTFS/boot" -maxdepth 1 -name 'vmlinuz-*' | sort -V | tail -n1)
fi
[ -f "${VMLINUZ:-}" ] || { echo "ERROR: kernel not found (PARDUSM_KERNEL=$KERNEL_CHOICE)"; exit 1; }
KVER=${VMLINUZ##*/vmlinuz-}
INITRD="$ROOTFS/boot/initrd.img-$KVER"
[ -f "$INITRD" ] || INITRD=$(find "$ROOTFS/boot" -maxdepth 1 -name 'initrd.img-*' | sort -V | tail -n1)
[ -f "${INITRD:-}" ] || { echo "ERROR: initrd not found (kernel: $KVER)"; exit 1; }
echo "Kernel: $KVER (selection: $KERNEL_CHOICE)"

# Remove previous outputs WITHOUT touching the currently mounted $ROOT_IMG inside $OUT.
rm -f "$OUT"/pardusm-"$DEVICE"-boot-*.img "$OUT"/pardusm-"$DEVICE"-{boot,dtbo,vbmeta,disk}.img \
      "$OUT"/*.simg "$OUT"/*.luks "$OUT"/vmlinuz "$OUT"/initrd.img \
      "$OUT"/cmdline.txt "$OUT"/SHA256SUMS "$OUT"/source-packages.txt "$OUT"/kaynak-paketler.txt

# GPL compliance manifest of all installed source packages
chroot "$ROOTFS" dpkg-query -W -f='${source:Package} ${source:Version}\n' | sort -u > "$OUT/source-packages.txt"
echo "Source package manifest: $(wc -l < "$OUT/source-packages.txt") source packages"

case "$OUTPUT_TYPE" in
    qemu)
        cp "$VMLINUZ" "$OUT/vmlinuz"
        cp "$INITRD" "$OUT/initrd.img"
        echo "$KERNEL_CMDLINE" > "$OUT/cmdline.txt"
        ;;
    android)
        [ -x "$ROOTFS/usr/sbin/pardusm-bootimg" ] \
            || { echo "ERROR: device package does not provide /usr/sbin/pardusm-bootimg"; exit 1; }
        if [ -z "$ANDROID_MODELS" ]; then
            ANDROID_MODELS=$(chroot "$ROOTFS" /usr/sbin/pardusm-bootimg --list | awk '{print $1}' | tr '\n' ' ')
        fi
        for model in $ANDROID_MODELS; do
            chroot "$ROOTFS" env PARDUSM_KVER="$KVER" /usr/sbin/pardusm-bootimg --build "$model" "/tmp/boot-$model.img"
            mv "$ROOTFS/tmp/boot-$model.img" "$OUT/pardusm-$DEVICE-boot-$model.img"
            SIZE=$(stat -c %s "$OUT/pardusm-$DEVICE-boot-$model.img")
            echo "  boot-$model.img: $((SIZE / 1024 / 1024)) MB"
            if [ "$SIZE" -gt $(( ANDROID_BOOT_LIMIT_MB * 1024 * 1024 )) ]; then
                echo "WARNING: boot-$model.img exceeds ${ANDROID_BOOT_LIMIT_MB} MB; may not fit the boot partition."
                echo "         Trim initramfs via /etc/initramfs-tools/conf.d (MODULES=list)."
            fi
        done
        ;;
    uefi)
        mkdir -p "$ROOTFS/boot/efi"
        grep -q 'PARDUSM-EFI' "$ROOTFS/etc/fstab" 2>/dev/null \
            || printf 'LABEL=PARDUSM-EFI\t/boot/efi\tvfat\tumask=0077,nofail\t0\t2\n' >> "$ROOTFS/etc/fstab"
        case "$ARCH" in
            amd64) EFI_NAME=BOOTX64.EFI; SD_EFI="$ROOTFS/usr/lib/systemd/boot/efi/systemd-bootx64.efi" ;;
            arm64) EFI_NAME=BOOTAA64.EFI; SD_EFI="$ROOTFS/usr/lib/systemd/boot/efi/systemd-bootaa64.efi" ;;
            *) echo "ERROR: unsupported architecture for UEFI: $ARCH"; exit 1 ;;
        esac
        [ -f "$SD_EFI" ] || { echo "ERROR: missing systemd-boot EFI binary: $SD_EFI"; exit 1; }
        ESP_IMG="$WORK/esp.img"
        rm -f "$ESP_IMG"
        truncate -s 512M "$ESP_IMG"
        mkfs.vfat -F 32 -n PARDUSM-EFI "$ESP_IMG" >/dev/null
        mmd -i "$ESP_IMG" ::/EFI ::/EFI/BOOT ::/EFI/systemd ::/loader ::/loader/entries ::/pardusm
        mcopy -i "$ESP_IMG" "$SD_EFI" "::/EFI/BOOT/$EFI_NAME"
        mcopy -i "$ESP_IMG" "$SD_EFI" "::/EFI/systemd/$(basename "$SD_EFI")"
        mcopy -i "$ESP_IMG" "$VMLINUZ" ::/pardusm/vmlinuz
        mcopy -i "$ESP_IMG" "$INITRD" ::/pardusm/initrd.img
        printf 'default pardusm.conf\ntimeout 3\nconsole-mode max\neditor no\n' > "$WORK/loader.conf"
        printf 'title   Pardus Mobil (%s)\nlinux   /pardusm/vmlinuz\ninitrd  /pardusm/initrd.img\noptions %s\n' \
            "$KVER" "$KERNEL_CMDLINE" > "$WORK/pardusm.conf"
        mcopy -i "$ESP_IMG" "$WORK/loader.conf" ::/loader/loader.conf
        mcopy -i "$ESP_IMG" "$WORK/pardusm.conf" ::/loader/entries/pardusm.conf
        ;;
    *) echo "ERROR: unknown OUTPUT_TYPE: $OUTPUT_TYPE"; exit 1 ;;
esac

# ---------------------------------------------------------------------------
step "5/6 Shrink ext4 root image"
USED_SPACE=$(df -h --output=used "$ROOTFS" | tail -n1 | tr -d ' ')
umount "$ROOTFS"
udevadm settle 2>/dev/null || true
for loop_dev in $(losetup -j "$ROOT_IMG" | cut -d: -f1); do losetup -d "$loop_dev" 2>/dev/null || true; done
sleep 1
if [ -n "$(losetup -j "$ROOT_IMG")" ]; then
    echo "ERROR: root image is still attached to another process; refusing to shrink:" >&2
    losetup -j "$ROOT_IMG" >&2
    grep -l "$(losetup -j "$ROOT_IMG" | cut -d: -f1 | head -n1)" /proc/[0-9]*/mountinfo 2>/dev/null \
        | cut -d/ -f3 | while read -r pid; do echo "  pid $pid: $(cat "/proc/$pid/comm")" >&2; done
    exit 1
fi

e2fsck -fy "$ROOT_IMG" >/dev/null || [ $? -le 1 ]   # 1 = errors corrected
resize2fs -M "$ROOT_IMG" 2>&1 | tail -n1
e2fsck -fn "$ROOT_IMG" >/dev/null || { echo "ERROR: filesystem inconsistent after shrink" >&2; exit 1; }

# Add ~512 MB headroom (device expands to fill the partition on first boot)
BLOCK_COUNT=$(dumpe2fs -h "$ROOT_IMG" 2>/dev/null | awk -F: '/^Block count/{gsub(/ /,"",$2); print $2}')
BLOCK_SIZE=$(dumpe2fs -h "$ROOT_IMG" 2>/dev/null | awk -F: '/^Block size/{gsub(/ /,"",$2); print $2}')
SIZE_MB=$(( BLOCK_COUNT * BLOCK_SIZE / 1024 / 1024 + 512 ))
truncate -s "${SIZE_MB}M" "$ROOT_IMG"
resize2fs "$ROOT_IMG" >/dev/null 2>&1
echo "Root image: $ROOT_IMG (${SIZE_MB} MB filesystem, used $USED_SPACE)"

if [ "$ENCRYPTED" = 1 ]; then
    step "5b/6 LUKS2 encrypted container (experimental)"
    # Encrypt ext4 image into a LUKS2 container (+32 MiB header headroom).
    # Fixed argon2id parameters avoid slow CI CPU calibration blocking a phone.
    LUKS_IMG="$ROOT_IMG.luks"
    LUKS_MAPPER="pardusm_build_$$"
    rm -f "$LUKS_IMG"
    truncate -s $(( $(stat -c %s "$ROOT_IMG") + 32 * 1024 * 1024 )) "$LUKS_IMG"
    printf '%s' "$PM_PASSWORD" | cryptsetup luksFormat -q --type luks2 \
        --uuid "$ENCRYPTED_UUID" --label pardusm-sifreli \
        --cipher aes-xts-plain64 --key-size 512 \
        --pbkdf argon2id --pbkdf-memory 262144 --pbkdf-parallel 2 --pbkdf-force-iterations 4 \
        --key-file=- "$LUKS_IMG"
    printf '%s' "$PM_PASSWORD" | cryptsetup open --key-file=- "$LUKS_IMG" "$LUKS_MAPPER"
    # Never use conv=sparse on an encrypted target (unwritten sectors read as garbage)
    dd if="$ROOT_IMG" of="/dev/mapper/$LUKS_MAPPER" bs=4M conv=fsync status=none
    e2fsck -fn "/dev/mapper/$LUKS_MAPPER" >/dev/null || { cryptsetup close "$LUKS_MAPPER"; echo "ERROR: encrypted rootfs failed fsck" >&2; exit 1; }
    cryptsetup close "$LUKS_MAPPER"
    mv -f "$LUKS_IMG" "$ROOT_IMG"
    cryptsetup luksDump "$ROOT_IMG" | grep -E '^(Version|UUID|Label|	Cipher|	PBKDF)' || true
fi

# ---------------------------------------------------------------------------
step "6/6 Device-specific output ($OUTPUT_TYPE)"
case "$OUTPUT_TYPE" in
    android)
        command -v img2simg >/dev/null || { echo "ERROR: img2simg not found. Run: sudo ./scripts/setup-host.sh"; exit 1; }
        img2simg "$ROOT_IMG" "$OUT/pardusm-$DEVICE-rootfs.simg"
        ;;
    uefi)
        # Bootable GPT disk image: 1 MiB header + 512 MiB FAT32 ESP + ext4/LUKS root + 1 MiB backup GPT
        ROOT_BYTES=$(stat -c %s "$ROOT_IMG")
        ROOT_MB=$(( (ROOT_BYTES + 1048575) / 1048576 ))
        ESP_START_MB=1
        ESP_SIZE_MB=512
        ROOT_START_MB=$((ESP_START_MB + ESP_SIZE_MB))
        TOTAL_MB=$((ROOT_START_MB + ROOT_MB + 1))
        DISK_IMG="$OUT/pardusm-$DEVICE-disk.img"
        rm -f "$DISK_IMG"
        truncate -s "${TOTAL_MB}M" "$DISK_IMG"
        dd if="$WORK/esp.img" of="$DISK_IMG" bs=1M seek="$ESP_START_MB" conv=notrunc status=none
        if [ "$ENCRYPTED" = 1 ]; then
            dd if="$ROOT_IMG" of="$DISK_IMG" bs=1M seek="$ROOT_START_MB" conv=notrunc status=none
        else
            dd if="$ROOT_IMG" of="$DISK_IMG" bs=1M seek="$ROOT_START_MB" conv=notrunc,sparse status=none
        fi
        case "$ARCH" in
            amd64) ROOT_GPT_TYPE=4F68BCE3-E8CD-4DB1-96E7-FBCAF984B709 ;;
            arm64) ROOT_GPT_TYPE=B921B045-1DF0-41C3-AF44-4C6F280D3FAE ;;
            *) ROOT_GPT_TYPE=0FC63DAF-8483-4772-8E79-3D69D8477DE4 ;;
        esac
        sfdisk --no-reread --no-tell-kernel "$DISK_IMG" >/dev/null <<GPT
label: gpt
unit: sectors
first-lba: 2048
start=$((ESP_START_MB * 2048)), size=$((ESP_SIZE_MB * 2048)), type=C12A7328-F81F-11D2-BA4B-00A0C93EC93B, name="PARDUSM-EFI"
start=$((ROOT_START_MB * 2048)), size=$((ROOT_MB * 2048)), type=$ROOT_GPT_TYPE, name="pardusm-root"
GPT
        echo "UEFI disk image: $DISK_IMG (${TOTAL_MB} MB: ${ESP_SIZE_MB} MB EFI + ${ROOT_MB} MB root)"
        ;;
esac

if [ "$OUTPUT_TYPE" = android ] || [ "$OUTPUT_TYPE" = uefi ]; then
    rm -f "$ROOT_IMG"
fi

( cd "$OUT" && find . -maxdepth 1 -type f ! -name 'SHA256SUMS*' ! -name '*.log' -printf '%P\n' | sort | xargs -r sha256sum -- > SHA256SUMS.new && mv SHA256SUMS.new SHA256SUMS )

if [ -n "${SUDO_UID:-}" ]; then chown -R "$SUDO_UID:$SUDO_GID" "$OUT"; fi
step "Done. Artifacts: $OUT"
ls -lh "$OUT"
