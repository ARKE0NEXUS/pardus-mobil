#!/bin/bash
# Runs INSIDE the target root filesystem (chroot). build.sh passes:
# PM_USER PM_PASSWORD PM_HOSTNAME PM_LOCALE PM_TIMEZONE PM_KEYMAP PM_ROOT_LABEL PM_DEVICE [PM_SHELL]
set -euo pipefail

PM_USER="${PM_USER:-${KULLANICI:?}}"
PM_HOSTNAME="${PM_HOSTNAME:-${MAKINE_ADI:?}}"
PM_LOCALE="${PM_LOCALE:-${DIL:?}}"
PM_TIMEZONE="${PM_TIMEZONE:-${SAAT_DILIMI:?}}"
PM_KEYMAP="${PM_KEYMAP:-${KLAVYE:?}}"
PM_ROOT_LABEL="${PM_ROOT_LABEL:-${KOK_ETIKET:?}}"
PM_DEVICE="${PM_DEVICE:-${CIHAZ:?}}"
PM_SHELL="${PM_SHELL:-${KABUK:-0}}"

echo ">> Locale and timezone: $PM_LOCALE / $PM_TIMEZONE"
sed -i -E "s/^# *(${PM_LOCALE//./\\.} .*)/\1/; s/^# *(en_US\.UTF-8 .*)/\1/" /etc/locale.gen
locale-gen
update-locale LANG="$PM_LOCALE"
ln -sf "/usr/share/zoneinfo/$PM_TIMEZONE" /etc/localtime
echo "$PM_TIMEZONE" > /etc/timezone

cat > /etc/default/keyboard <<EOF
XKBMODEL="pc105"
XKBLAYOUT="$PM_KEYMAP"
XKBVARIANT=""
XKBOPTIONS=""
BACKSPACE="guess"
EOF

echo ">> Hostname: $PM_HOSTNAME"
echo "$PM_HOSTNAME" > /etc/hostname
cat > /etc/hosts <<EOF
127.0.0.1	localhost
127.0.1.1	$PM_HOSTNAME
::1		localhost ip6-localhost ip6-loopback
EOF

cat > /etc/fstab <<EOF
LABEL=$PM_ROOT_LABEL	/	ext4	defaults,noatime	0	1
EOF

echo ">> User: $PM_USER"
if ! id "$PM_USER" >/dev/null 2>&1; then
    useradd -m -s /bin/bash -u 1000 "$PM_USER"
fi
if [ -s /tmp/.password ]; then
    chpasswd < /tmp/.password
    rm -f /tmp/.password
elif [ -s /tmp/.parola ]; then
    chpasswd < /tmp/.parola
    rm -f /tmp/.parola
else
    PM_PASS_VAL="${PM_PASSWORD:-${PAROLA:-}}"
    echo "$PM_USER:${PM_PASS_VAL:?PM_PASSWORD or /tmp/.password is required}" | chpasswd
fi

# Default password hash digest: pardusm-parola-denetle uses this (root-only) file
# to detect whether the user has changed the factory PIN yet.
install -d -m 0755 /var/lib/pardusm
( umask 077; printf '%s:%s\n' "$PM_USER" "$(getent shadow "$PM_USER" | cut -d: -f2)" \
    > /var/lib/pardusm/varsayilan-parola )

# Security: UID 1000 is intentionally NOT added to the generic "input" group
# so unprivileged apps cannot sniff touch/keyboard PIN events; the hardware
# power key is granted via udev uaccess rules instead.
for grp in sudo video audio render netdev plugdev dialout bluetooth feedbackd; do
    getent group "$grp" >/dev/null && usermod -aG "$grp" "$PM_USER"
done

echo ">> Phosh session will run as $PM_USER"
if [ -f /usr/lib/systemd/system/phosh.service ] || [ -f /lib/systemd/system/phosh.service ]; then
    mkdir -p /etc/systemd/system/phosh.service.d
    # Locale, theme, and rootfs resize belong in pardusm-ayarlar; only the
    # image-specific user override lives here.
    cat > /etc/systemd/system/phosh.service.d/user.conf <<EOF
[Service]
User=$PM_USER
EOF
    systemctl enable phosh.service
else
    echo "WARNING: phosh.service not found" >&2
fi

# Experimental Pardus Mobil shell (pardusm-kabuk.service): shares UID 1000 and
# conflicts with Phosh, so it is disabled by default (switchable from the app
# grid or enabled at boot via PARDUSM_SHELL=1).
if [ -f /usr/lib/systemd/system/pardusm-kabuk.service ]; then
    mkdir -p /etc/systemd/system/pardusm-kabuk.service.d
    cat > /etc/systemd/system/pardusm-kabuk.service.d/user.conf <<EOF
[Service]
User=$PM_USER
EOF
    if [ "$PM_SHELL" = 1 ]; then
        echo ">> Default boot session: Pardus Mobil shell (Phosh on standby)"
        systemctl disable phosh.service 2>/dev/null || true
        systemctl enable pardusm-kabuk.service
    fi
elif [ "$PM_SHELL" = 1 ]; then
    echo "ERROR: PM_SHELL=1 requested, but pardusm-kabuk is not installed" >&2
    exit 1
fi

systemctl set-default graphical.target
systemctl enable NetworkManager.service ModemManager.service 2>/dev/null || true

dpkg -s pardusm-ayarlar >/dev/null || { echo "ERROR: pardusm-ayarlar is not installed" >&2; exit 1; }
systemctl is-enabled pardusm-genislet.service >/dev/null \
    || { echo "ERROR: pardusm-genislet.service is not enabled" >&2; exit 1; }

cat > /etc/pardusm-release <<EOF
PARDUSM_DEVICE=$PM_DEVICE
PARDUSM_CIHAZ=$PM_DEVICE
PARDUSM_BUILD=$(date -u +%Y-%m-%dT%H:%MZ)
EOF

apt-get clean
rm -rf /var/lib/apt/lists/* /tmp/*
echo ">> Customization complete"
