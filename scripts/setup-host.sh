#!/bin/bash
# Prepares the build host (Debian/Ubuntu or WSL). Only needed once.
set -euo pipefail
[ "$(id -u)" -eq 0 ] || exec sudo "$0" "$@"

apt-get update
apt-get install -y --no-install-recommends \
    mmdebstrap qemu-user-static binfmt-support arch-test cryptsetup-bin \
    qemu-system-arm qemu-efi-aarch64 qemu-system-x86 ovmf ipxe-qemu \
    e2fsprogs dosfstools mtools fdisk curl ca-certificates xz-utils gzip \
    mkbootimg android-sdk-libsparse-utils fastboot

# WSL does not always register binfmt handlers at boot; trigger explicitly
if [ ! -e /proc/sys/fs/binfmt_misc/qemu-aarch64 ]; then
    mountpoint -q /proc/sys/fs/binfmt_misc || mount -t binfmt_misc binfmt_misc /proc/sys/fs/binfmt_misc
    systemctl restart systemd-binfmt 2>/dev/null || update-binfmts --enable qemu-aarch64 || true
fi

if arch-test arm64 >/dev/null 2>&1; then
    echo "Ready: arm64 emulation is working."
else
    echo "WARNING: arm64 emulation failed (arch-test arm64 returned non-zero)." >&2
    exit 1
fi
