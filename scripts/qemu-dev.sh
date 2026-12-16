#!/bin/bash
# Pardus Mobil KVM-accelerated developer VM launcher.
# Launches phone (720x1440), tablet (1280x800), or smart-board (1920x1080)
# form factors with SSH port forwarding, audio, tablet input, and optional 9p share.
#
# Usage:
#   ./scripts/qemu-dev.sh [options]
#   ./scripts/qemu-dev.sh --device amd64-uefi --screen board --ram 4096
#   ./scripts/qemu-dev.sh --share "$PWD" --ssh-port 2222
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
# shellcheck source=../config/pardusm.conf
source "$ROOT_DIR/config/pardusm.conf"

PM_DATA_DIR="${PARDUSM_DATA:-$PARDUSM_VERI}"
PM_USER="${PM_USER:-${KULLANICI:-pardus}}"
DEVICE="${PARDUSM_DEVICE:-${PARDUSM_CIHAZ:-qemu-amd64}}"
SCREEN="phone"
RAM="${PARDUSM_RAM:-2048}"
CORES="${PARDUSM_SMP:-4}"
SSH_PORT="2222"
SHARE_DIR=""
PERSISTENT=0
HEADLESS=0
DRY_RUN=0

usage() {
    cat <<'EOF'
Usage: ./scripts/qemu-dev.sh [options]

Options:
  --device <name>    qemu-amd64 (default), amd64-uefi, or qemu (arm64)
  --screen <profile> phone (720x1440), tablet (1280x800), or board (1920x1080)
  --ram <MB>         Memory size in MiB (default: 2048)
  --cores <N>        Virtual CPU cores (default: 4)
  --ssh-port <port>  Forward 127.0.0.1:<port> -> guest :22 (0 = off, default: 2222)
  --share <dir>      Share host directory into guest via virtio-9p (tag: pardusm)
  --persistent       Persist guest writes directly to the image (default: snapshot)
  --headless         No graphical window; serial console only (-nographic)
  --dry-run          Print the generated QEMU command and exit
  -h, --help         Show this help message

Inside the guest, mount the shared 9p directory with:
  sudo mkdir -p /mnt/pardusm && sudo mount -t 9p -o trans=virtio,version=9p2000.L pardusm /mnt/pardusm
EOF
}

while [ $# -gt 0 ]; do
    case "$1" in
        --device|--cihaz)       [ $# -ge 2 ] || { echo "ERROR: --device requires a value" >&2; exit 2; }; DEVICE="$2"; shift 2 ;;
        --screen|--ekran)       [ $# -ge 2 ] || { echo "ERROR: --screen requires a value" >&2; exit 2; }; SCREEN="$2"; shift 2 ;;
        --ram)                  [ $# -ge 2 ] || { echo "ERROR: --ram requires a value" >&2; exit 2; }; RAM="$2"; shift 2 ;;
        --cores|--cekirdek)     [ $# -ge 2 ] || { echo "ERROR: --cores requires a value" >&2; exit 2; }; CORES="$2"; shift 2 ;;
        --ssh-port)             [ $# -ge 2 ] || { echo "ERROR: --ssh-port requires a value" >&2; exit 2; }; SSH_PORT="$2"; shift 2 ;;
        --share|--paylas)       [ $# -ge 2 ] || { echo "ERROR: --share requires a value" >&2; exit 2; }; SHARE_DIR="$2"; shift 2 ;;
        --persistent|--kalici)  PERSISTENT=1; shift ;;
        --headless|--ekransiz)  HEADLESS=1; shift ;;
        --dry-run|--deneme)     DRY_RUN=1; shift ;;
        -h|--help|--yardim)     usage; exit 0 ;;
        *) echo "ERROR: unknown option: $1" >&2; exit 2 ;;
    esac
done

case "$SCREEN" in
    phone|telefon) XRES=720;  YRES=1440 ;;
    tablet)        XRES=1280; YRES=800  ;;
    board|tahta)   XRES=1920; YRES=1080 ;;
    *) echo "ERROR: invalid screen profile: $SCREEN (phone | tablet | board)" >&2; exit 2 ;;
esac

[[ "$RAM" =~ ^[0-9]+$ ]]      || { echo "ERROR: invalid --ram: $RAM" >&2; exit 2; }
[[ "$CORES" =~ ^[0-9]+$ ]]    || { echo "ERROR: invalid --cores: $CORES" >&2; exit 2; }
[[ "$SSH_PORT" =~ ^[0-9]+$ ]] || { echo "ERROR: invalid --ssh-port: $SSH_PORT" >&2; exit 2; }

OUT_DIR="${PARDUSM_OUT:-${PARDUSM_CIKTI:-$PM_DATA_DIR/cikti}}/$DEVICE"
MACHINE=()
ACCEL=(-cpu max)
BOOT_ARGS=()
IMG=""

case "$DEVICE" in
    qemu-amd64)
        QEMU_BIN="qemu-system-x86_64"
        MACHINE=(-M q35)
        [ "$(uname -m)" = x86_64 ] && [ -r /dev/kvm ] && [ -w /dev/kvm ] && ACCEL=(-enable-kvm -cpu host)
        IMG="$OUT_DIR/pardusm-$DEVICE-rootfs.img"
        CMDLINE="root=/dev/vda rw"
        [ -f "$OUT_DIR/cmdline.txt" ] && CMDLINE="$(cat "$OUT_DIR/cmdline.txt")"
        BOOT_ARGS=(-kernel "$OUT_DIR/vmlinuz" -initrd "$OUT_DIR/initrd.img" -append "$CMDLINE")
        ;;
    amd64-uefi)
        QEMU_BIN="qemu-system-x86_64"
        MACHINE=(-M q35)
        [ "$(uname -m)" = x86_64 ] && [ -r /dev/kvm ] && [ -w /dev/kvm ] && ACCEL=(-enable-kvm -cpu host)
        IMG="$OUT_DIR/pardusm-$DEVICE-disk.img"
        OVMF=""
        for fw in /usr/share/OVMF/OVMF_CODE_4M.fd /usr/share/OVMF/OVMF_CODE.fd /usr/share/ovmf/OVMF.fd; do
            if [ -f "$fw" ]; then OVMF="$fw"; break; fi
        done
        if [ -z "$OVMF" ] && [ "$DRY_RUN" -eq 0 ]; then
            echo "ERROR: OVMF UEFI firmware not found (install package: ovmf)" >&2; exit 1
        fi
        BOOT_ARGS=(-drive "if=pflash,format=raw,readonly=on,file=${OVMF:-/usr/share/OVMF/OVMF_CODE_4M.fd}")
        ;;
    qemu)
        QEMU_BIN="qemu-system-aarch64"
        MACHINE=(-M virt)
        [ "$(uname -m)" = aarch64 ] && [ -r /dev/kvm ] && [ -w /dev/kvm ] && ACCEL=(-enable-kvm -cpu host)
        IMG="$OUT_DIR/pardusm-$DEVICE-rootfs.img"
        CMDLINE="root=/dev/vda rw"
        [ -f "$OUT_DIR/cmdline.txt" ] && CMDLINE="$(cat "$OUT_DIR/cmdline.txt")"
        BOOT_ARGS=(-kernel "$OUT_DIR/vmlinuz" -initrd "$OUT_DIR/initrd.img" -append "$CMDLINE")
        ;;
    *)
        echo "ERROR: unsupported device for dev VM: $DEVICE (qemu-amd64 | amd64-uefi | qemu)" >&2
        exit 2
        ;;
esac

if [ "$DRY_RUN" -eq 0 ]; then
    command -v "$QEMU_BIN" >/dev/null || { echo "ERROR: $QEMU_BIN not found (install qemu-system-x86 / qemu-system-arm)" >&2; exit 1; }
    [ -f "$IMG" ] || { echo "ERROR: image not found: $IMG (run: sudo ./build.sh $DEVICE)" >&2; exit 1; }
    if [ "$DEVICE" != amd64-uefi ]; then
        [ -f "$OUT_DIR/vmlinuz" ] && [ -f "$OUT_DIR/initrd.img" ] || { echo "ERROR: vmlinuz/initrd.img missing under $OUT_DIR" >&2; exit 1; }
    fi
fi

DRIVE_OPT="if=virtio,format=raw,file=$IMG"
[ "$PERSISTENT" -eq 0 ] && DRIVE_OPT="$DRIVE_OPT,snapshot=on"

NET_OPT="user,id=net0"
[ "$SSH_PORT" -gt 0 ] && NET_OPT="$NET_OPT,hostfwd=tcp:127.0.0.1:${SSH_PORT}-:22"

CMD=(
    "$QEMU_BIN"
    "${MACHINE[@]}" "${ACCEL[@]}"
    -smp "$CORES" -m "$RAM"
    "${BOOT_ARGS[@]}"
    -drive "$DRIVE_OPT"
    -netdev "$NET_OPT" -device "virtio-net-pci,netdev=net0"
    -device "virtio-gpu-pci,xres=$XRES,yres=$YRES"
    -device virtio-keyboard-pci -device virtio-tablet-pci
    -device intel-hda -device hda-duplex
)

if [ -n "$SHARE_DIR" ]; then
    if [ "$DRY_RUN" -eq 0 ] && [ ! -d "$SHARE_DIR" ]; then
        echo "ERROR: share directory does not exist: $SHARE_DIR" >&2; exit 1
    fi
    CMD+=(-virtfs "local,path=$SHARE_DIR,mount_tag=pardusm,security_model=mapped-xattr")
fi

if [ "$HEADLESS" -eq 1 ]; then
    CMD+=(-display none -serial mon:stdio)
else
    CMD+=(-display "gtk,gl=off" -serial mon:stdio)
fi

if [ "$DRY_RUN" -eq 1 ]; then
    printf 'CMD:'
    for arg in "${CMD[@]}"; do
        case "$arg" in
            *[[:space:]\"\'\$\\\`]*) printf ' %q' "$arg" ;;
            *) printf ' %s' "$arg" ;;
        esac
    done
    printf '\n'
    exit 0
fi

echo "==> Pardus Mobil dev VM ($DEVICE, ${XRES}x${YRES}, ${RAM} MiB RAM, ${CORES} CPU)"
[ "$PERSISTENT" -eq 0 ] && echo "    Mode: snapshot (image file unmodified)"
[ "$SSH_PORT" -gt 0 ] && echo "    SSH: ssh -p $SSH_PORT $PM_USER@127.0.0.1 (if sshd is active in guest)"
[ -n "$SHARE_DIR" ] && echo "    9p share: $SHARE_DIR -> mount -t 9p -o trans=virtio,version=9p2000.L pardusm /mnt/pardusm"
exec "${CMD[@]}"
