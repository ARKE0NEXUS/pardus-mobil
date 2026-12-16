#!/bin/bash
# In-image LUKS2 disk encryption setup (executed in chroot by build.sh when
# PARDUSM_ENCRYPTED=1). Env: ENCRYPTED_UUID PM_DEVICE
#   - /etc/crypttab: root LUKS2 container unlocked at boot via unl0kr OSK
#   - initramfs: cryptsetup + unl0kr (CRYPTSETUP=y is explicit because the build
#     chroot root is not encrypted yet)
#   - QEMU: include virtio_gpu/virtio_input/evdev in initramfs for unl0kr
set -euo pipefail

ENCRYPTED_UUID="${ENCRYPTED_UUID:-${SIFRELI_UUID:?}}"
PM_DEVICE="${PM_DEVICE:-${CIHAZ:?}}"

cat > /etc/crypttab <<EOF
# Pardus Mobil: encrypted root filesystem (unlocked at boot via unl0kr)
pardusm_kok UUID=$ENCRYPTED_UUID none luks,discard,initramfs,keyscript=/usr/share/initramfs-tools/scripts/unl0kr-keyscript
EOF

install -d /etc/cryptsetup-initramfs
if grep -q '^#\?CRYPTSETUP=' /etc/cryptsetup-initramfs/conf-hook 2>/dev/null; then
    sed -i 's/^#\?CRYPTSETUP=.*/CRYPTSETUP=y/' /etc/cryptsetup-initramfs/conf-hook
else
    echo 'CRYPTSETUP=y' >> /etc/cryptsetup-initramfs/conf-hook
fi

# unl0kr config: dark theme, obscured passphrase, "us" layout so PIN digits stay
# consistent across locales. Written BEFORE installing unl0kr because its
# initramfs hook fails if /etc/unl0kr.conf is missing while dpkg still holds
# a .dpkg-new file.
cat > /etc/unl0kr.conf <<'EOF'
[general]
animations=false

[keyboard]
autohide=false
layout=us
popovers=true

[textarea]
obscured=true

[theme]
default=breezy-dark
alternate=breezy-light
EOF

# Upstream unl0kr's initramfs hook skips XKB data when /usr/share/X11/xkb exists
# on the host (inverted check), causing xkbcommon to fail on the first key
# event. Install our own hook to copy XKB data (excluding unused geometry/).
install -Dm755 /dev/stdin /etc/initramfs-tools/hooks/pardusm-xkb <<'HOOK'
#!/bin/sh
# Pardus Mobil: bundle XKB keyboard data for unl0kr (written by hooks/encrypt.sh)
set -e
case "$1" in prereqs) echo "unl0kr"; exit 0 ;; esac
. /usr/share/initramfs-tools/hook-functions
[ -e "$DESTDIR/usr/share/X11/xkb/rules/evdev" ] && exit 0
mkdir -p "$DESTDIR/usr/share/X11/xkb"
cd /usr/share/X11/xkb/
for d in *; do
    [ "$d" = geometry ] && continue
    cp -rL "$d" "$DESTDIR/usr/share/X11/xkb/"
done
HOOK

case "$PM_DEVICE" in
    qemu|qemu-*)
        for mod in virtio_gpu virtio_input evdev; do
            grep -qx "$mod" /etc/initramfs-tools/modules 2>/dev/null || echo "$mod" >> /etc/initramfs-tools/modules
        done
        ;;
esac

DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
    -o Dpkg::Options::=--force-confold -o Dpkg::Options::=--force-confdef \
    cryptsetup-initramfs unl0kr
apt-get clean

update-initramfs -u -k all

# Verify initramfs actually bundles cryptsetup, unl0kr, crypttab, and XKB data
INITRD=$(ls -1 /boot/initrd.img-* | sort -V | tail -n1)
CONTENTS=$(lsinitramfs "$INITRD")
for required in sbin/cryptsetup bin/unl0kr cryptroot/crypttab usr/share/X11/xkb/rules/evdev usr/share/X11/xkb/symbols/us; do
    grep -qE "(^|/)$required\$" <<<"$CONTENTS" || { echo "ERROR: missing $required in initramfs" >&2; exit 1; }
done
echo "encrypt: crypttab + initramfs (cryptsetup, unl0kr) ready"
