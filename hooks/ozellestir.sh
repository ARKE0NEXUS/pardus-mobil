#!/bin/bash
# Kök dosya sisteminin İÇİNDE (chroot) çalışır. build.sh şu değişkenleri verir:
# KULLANICI PAROLA MAKINE_ADI DIL SAAT_DILIMI KLAVYE KOK_ETIKET CIHAZ [KABUK]
set -euo pipefail

echo ">> Dil ve saat: $DIL / $SAAT_DILIMI"
sed -i -E "s/^# *(${DIL//./\\.} .*)/\1/; s/^# *(en_US\.UTF-8 .*)/\1/" /etc/locale.gen
locale-gen
update-locale LANG="$DIL"
ln -sf "/usr/share/zoneinfo/$SAAT_DILIMI" /etc/localtime
echo "$SAAT_DILIMI" > /etc/timezone

cat > /etc/default/keyboard <<EOF
XKBMODEL="pc105"
XKBLAYOUT="$KLAVYE"
XKBVARIANT=""
XKBOPTIONS=""
BACKSPACE="guess"
EOF

echo ">> Makine adı: $MAKINE_ADI"
echo "$MAKINE_ADI" > /etc/hostname
cat > /etc/hosts <<EOF
127.0.0.1	localhost
127.0.1.1	$MAKINE_ADI
::1		localhost ip6-localhost ip6-loopback
EOF

cat > /etc/fstab <<EOF
LABEL=$KOK_ETIKET	/	ext4	defaults,noatime	0	1
EOF

echo ">> Kullanıcı: $KULLANICI"
if ! id "$KULLANICI" >/dev/null 2>&1; then
    useradd -m -s /bin/bash -u 1000 "$KULLANICI"
fi
if [ -s /tmp/.parola ]; then
    chpasswd < /tmp/.parola
    rm -f /tmp/.parola
else
    echo "$KULLANICI:${PAROLA:?PAROLA veya /tmp/.parola gerekli}" | chpasswd
fi
# Varsayılan parolanın özeti: pardusm-parola-denetle değiştirilip
# değiştirilmediğini buna bakarak anlar (yalnızca root okur).
install -d -m 0755 /var/lib/pardusm
( umask 077; printf '%s:%s\n' "$KULLANICI" "$(getent shadow "$KULLANICI" | cut -d: -f2)" \
    > /var/lib/pardusm/varsayilan-parola )
# Güvenlik: UID 1000 genel "input" grubuna konmaz (uygulamaların dokunmatik/klavyeden
# tuş/PIN dinlemesini engellemek için); donanım güç düğmesi udev uaccess ile açılır.
for g in sudo video audio render netdev plugdev dialout bluetooth feedbackd; do
    getent group "$g" >/dev/null && usermod -aG "$g" "$KULLANICI"
done

echo ">> Phosh oturumu $KULLANICI ile açılacak"
if [ -f /usr/lib/systemd/system/phosh.service ] || [ -f /lib/systemd/system/phosh.service ]; then
    mkdir -p /etc/systemd/system/phosh.service.d
    # Dil, tema, disk genişletme: pardusm-ayarlar paketinde. Burada sadece
    # bu imaja özgü kullanıcı ayarı var.
    cat > /etc/systemd/system/phosh.service.d/kullanici.conf <<EOF
[Service]
User=$KULLANICI
EOF
    systemctl enable phosh.service
else
    echo "UYARI: phosh.service bulunamadı" >&2
fi
# Deneysel Pardus Mobil kabuğu (pardusm-kabuk.service): aynı kullanıcı. Phosh ile çakışır;
# varsayılan olarak etkin DEĞİL (uygulama ızgarasından "Pardus Mobil kabuğu" ile geçilir).
# KABUK=1 (PARDUSM_KABUK=1 ile derleme): açılışta kabuk gelir, Phosh yedekte kalır.
if [ -f /usr/lib/systemd/system/pardusm-kabuk.service ]; then
    mkdir -p /etc/systemd/system/pardusm-kabuk.service.d
    cat > /etc/systemd/system/pardusm-kabuk.service.d/kullanici.conf <<EOF
[Service]
User=$KULLANICI
EOF
    if [ "${KABUK:-0}" = 1 ]; then
        echo ">> Açılış oturumu: Pardus Mobil kabuğu (Phosh yedekte)"
        systemctl disable phosh.service 2>/dev/null || true
        systemctl enable pardusm-kabuk.service
    fi
elif [ "${KABUK:-0}" = 1 ]; then
    echo "HATA: KABUK=1 ama pardusm-kabuk kurulu değil" >&2
    exit 1
fi
systemctl set-default graphical.target
systemctl enable NetworkManager.service ModemManager.service 2>/dev/null || true

# pardusm-ayarlar kurulu ve servisi etkin mi?
dpkg -s pardusm-ayarlar >/dev/null || { echo "HATA: pardusm-ayarlar kurulu değil" >&2; exit 1; }
systemctl is-enabled pardusm-genislet.service >/dev/null \
    || { echo "HATA: pardusm-genislet.service etkin değil" >&2; exit 1; }

cat > /etc/pardusm-release <<EOF
PARDUSM_CIHAZ=$CIHAZ
PARDUSM_DERLEME=$(date -u +%Y-%m-%dT%H:%MZ)
EOF

apt-get clean
rm -rf /var/lib/apt/lists/* /tmp/*
echo ">> Özelleştirme tamam"
