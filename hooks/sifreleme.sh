#!/bin/bash
# LUKS disk şifrelemesi için imaj içi ayarlar (chroot içinde, build.sh çağırır;
# yalnızca PARDUSM_SIFRELI=1 ile). Ortam: SIFRELI_UUID CIHAZ
#   - /etc/crypttab: kök LUKS2 kabı, açılışta unl0kr (dokunmatik ekran klavyesi) sorar
#   - initramfs'e cryptsetup + unl0kr (CRYPTSETUP=y: derleme anında kök henüz
#     şifreli olmadığı için kanca bunu kendiliğinden anlayamaz)
#   - QEMU: unl0kr'nin ekran ve klavyesi için virtio sürücüleri initramfs'te
set -euo pipefail
: "${SIFRELI_UUID:?}" "${CIHAZ:?}"

cat > /etc/crypttab <<EOF
# Pardus Mobil: şifreli kök dosya sistemi (açılışta unl0kr ekran klavyesiyle)
pardusm_kok UUID=$SIFRELI_UUID none luks,discard,initramfs,keyscript=/usr/share/initramfs-tools/scripts/unl0kr-keyscript
EOF

install -d /etc/cryptsetup-initramfs
if grep -q '^#\?CRYPTSETUP=' /etc/cryptsetup-initramfs/conf-hook 2>/dev/null; then
    sed -i 's/^#\?CRYPTSETUP=.*/CRYPTSETUP=y/' /etc/cryptsetup-initramfs/conf-hook
else
    echo 'CRYPTSETUP=y' >> /etc/cryptsetup-initramfs/conf-hook
fi

# unl0kr: koyu tema; parola gizli. Klavye düzeni "us": PIN rakamları her düzende aynı.
# Paket kurulmadan ÖNCE yazılır: unl0kr'nin initramfs kancası /etc/unl0kr.conf'u
# arar; paket henüz yapılandırılmamışken (conffile .dpkg-new iken) çalışırsa
# çöker. Bu yüzden paketler ana kurulumda değil burada, --force-confold ile kurulur.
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

# unl0kr'nin kancası XKB verisini kopyalamıyor: koşul ters ("test ! -d
# /usr/share/X11/xkb" — sistemde dizin VARKEN atlıyor). Veri olmadan xkbcommon
# bağlam kuramaz ve unl0kr ilk klavye olayında çöker (CI 49520357575:
# "could not create new XKB context", "Segmentation fault"). Kendi kancamız
# kopyalar; geometry/ ekran klavyesi için gereksiz.
install -Dm755 /dev/stdin /etc/initramfs-tools/hooks/pardusm-xkb <<'KANCA'
#!/bin/sh
# Pardus Mobil: unl0kr için XKB klavye verisi (hooks/sifreleme.sh yazar)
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
KANCA

case "$CIHAZ" in
    qemu|qemu-*)
        for m in virtio_gpu virtio_input evdev; do
            grep -qx "$m" /etc/initramfs-tools/modules 2>/dev/null || echo "$m" >> /etc/initramfs-tools/modules
        done
        ;;
esac

DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
    -o Dpkg::Options::=--force-confold -o Dpkg::Options::=--force-confdef \
    cryptsetup-initramfs unl0kr
apt-get clean

update-initramfs -u -k all
# Doğrulama: initramfs gerçekten cryptsetup, unl0kr ve crypttab içermeli
INITRD=$(ls -1 /boot/initrd.img-* | sort -V | tail -n1)
ICERIK=$(lsinitramfs "$INITRD")
for gerekli in sbin/cryptsetup bin/unl0kr cryptroot/crypttab usr/share/X11/xkb/rules/evdev usr/share/X11/xkb/symbols/us; do
    grep -qE "(^|/)$gerekli\$" <<<"$ICERIK" || { echo "HATA: initramfs'te $gerekli yok" >&2; exit 1; }
done
echo "sifreleme: crypttab + initramfs (cryptsetup, unl0kr) hazır"
