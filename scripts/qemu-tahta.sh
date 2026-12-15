#!/bin/bash
# Pardus Mobil kabuğunu QEMU'da "akıllı tahta / tablet" ekranında sınar: 1920x1080 yatay.
# Aynı kabuk büyük dokunmatik ekranda kendini uyarlamalı (simge ölçeği 1.5, 4-10 sütun,
# ortalanmış ızgara). Ölçüt: kabuğun kilit ekranı PIN ile açılır VE ana ekran günlüğünde
# "düzen: akıllı-tahta" VE ekran aydınlık, sabit. Ekran: tanitim/ekranlar/09_*.png
# İmaj değişmez (snapshot kipi). Önce: sudo ./build.sh qemu
#
# Kullanım: ./scripts/qemu-tahta.sh [hedef-klasör]
set -euo pipefail
KOK="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
CIHAZ="${PARDUSM_CIHAZ:-qemu}"
CIKTI="${PARDUSM_CIKTI:-/srv/pardusm/cikti}/$CIHAZ"
IMAJ="$CIKTI/pardusm-$CIHAZ-rootfs.img"
HEDEF="${1:-$KOK/tanitim/ekranlar}"
SURE="${PARDUSM_TEST_SURE:-1200}"
GEN="${PARDUSM_TAHTA_GEN:-1920}"
YUK="${PARDUSM_TAHTA_YUK:-1080}"
KULLANICI="$(sed -n 's/^KULLANICI=//p' "$KOK/config/pardusm.conf" | tr -d '"' || true)"
KULLANICI="${KULLANICI:-pardus}"
[ -f "$IMAJ" ] || { echo "İmaj yok: $IMAJ  (önce: sudo ./build.sh qemu)"; exit 1; }
if [ "$(head -c 4 "$IMAJ" | tr -d '\0')" = "LUKS" ]; then
    echo "Şifreli imaj: akıllı tahta sınaması yalnızca şifresiz imajda yapılır (atlandı)"
    exit 0
fi

IS=$(mktemp -d)
SOKET="$IS/qmp.sock"
QGA="$IS/qga.sock"
GUNLUK="$CIKTI/tahta-seri.log"
mkdir -p "$HEDEF"
: > "$GUNLUK"

HIZLANDIRMA=(-cpu max)
if [ "$CIHAZ" = qemu-amd64 ]; then
    QEMU_BIN=qemu-system-x86_64
    MAKINE=(-M q35)
    [ "$(uname -m)" = "x86_64" ] && [ -w /dev/kvm ] && HIZLANDIRMA=(-enable-kvm -cpu host)
else
    QEMU_BIN=qemu-system-aarch64
    MAKINE=(-M virt)
    [ "$(uname -m)" = "aarch64" ] && [ -w /dev/kvm ] && HIZLANDIRMA=(-enable-kvm -cpu host)
fi

"$QEMU_BIN" \
    "${MAKINE[@]}" "${HIZLANDIRMA[@]}" -smp 4 -m "${PARDUSM_RAM:-1536}" \
    -kernel "$CIKTI/vmlinuz" -initrd "$CIKTI/initrd.img" \
    -append "$(cat "$CIKTI/cmdline.txt")" \
    -drive if=virtio,format=raw,file="$IMAJ",snapshot=on \
    -netdev user,id=ag0 -device virtio-net-pci,netdev=ag0 \
    -device virtio-gpu-pci,xres="$GEN",yres="$YUK" -display none \
    -device virtio-keyboard-pci -device virtio-tablet-pci \
    -device virtio-serial-pci \
    -chardev socket,path="$QGA",server=on,wait=off,id=qga0 \
    -device virtserialport,chardev=qga0,name=org.qemu.guest_agent.0 \
    -serial file:"$GUNLUK" -qmp unix:"$SOKET",server,nowait -nodefaults &
QEMU_PID=$!
trap 'kill $QEMU_PID 2>/dev/null || true; sleep 1; kill -9 $QEMU_PID 2>/dev/null || true; rm -rf "$IS"' EXIT

echo "QEMU (${GEN}x${YUK}) başladı (pid $QEMU_PID); sistemin açılması bekleniyor…"
BASLA=$(date +%s)
until grep -aq 'PARDUSM-DURUM .*PARDUSM-DURUM-SON' "$GUNLUK" || grep -aq 'PARDUSM-DURUM .*basarisiz=' "$GUNLUK"; do
    kill -0 "$QEMU_PID" 2>/dev/null || { echo "HATA: QEMU kapandı"; tail -n 30 "$GUNLUK"; exit 1; }
    [ $(( $(date +%s) - BASLA )) -lt "$SURE" ] || { echo "HATA: zaman aşımı"; exit 1; }
    sleep 5
done

python3 - "$SOKET" "$IS" "$HEDEF" "$QGA" "$KULLANICI" "$KOK/scripts" "$GEN" "$YUK" <<'PY'
import os
import sys
import time

soket_yolu, is_dizini, hedef, qga_yolu, kullanici, betikler, gen, yuk = sys.argv[1:9]
sys.path.insert(0, betikler)
from qemu_qmp import Qga, Qmp, fark, parlaklik  # noqa: E402

q = Qmp(soket_yolu, is_dizini)
qga = Qga(qga_yolu)
PIN = "258369"


def kabuk(komut, zaman=60):
    r = qga.calistir(komut, zaman)
    return (r[0], r[1].strip()) if r else (-1, "")


def gunluk(desen, bas):
    return kabuk(f"journalctl -b --since @{bas} -o cat -t pardusm-kabuk | grep -a '{desen}' | tail -n 1")[1]


def bekle(desen, bas, sure):
    bitis = time.time() + sure
    while time.time() < bitis:
        satir = gunluk(desen, bas)
        if satir:
            return satir
        time.sleep(3)
    return ""


try:
    for _ in range(24):
        if qga.hazir():
            break
        time.sleep(5)
    else:
        print("HATA: qemu-guest-agent yanıt vermiyor", flush=True)
        sys.exit(2)
    # Varsayılan parola değişsin (yoksa kabuk oturumu Hoş Geldin'i açar)
    pkod, _ = kabuk(f"printf '%s:%s\\n' {kullanici} {PIN} | chpasswd")
    print(f"  parola ayarı: kod={pkod}", flush=True)
    # KVM'siz yavaş öykünmede tuş tekrarı rakamları çiftleyebilir; kapat
    kabuk(
        f"su - {kullanici} -c '"
        "export XDG_RUNTIME_DIR=/run/user/$(id -u) DBUS_SESSION_BUS_ADDRESS=unix:path=/run/user/$(id -u)/bus; "
        "gsettings set org.gnome.desktop.peripherals.keyboard repeat false; "
        "gsettings set org.gnome.desktop.session idle-delay 0'"
    )
    for _ in range(15):
        if kabuk("test -e /run/pardusm/varsayilan-parola")[0] != 0:
            break
        time.sleep(2)
    # Debian phosh'un /usr/share/phosh/phoc.ini dosyası QEMU Virtual-1 çıktısını
    # 720x1440 scale=2 telefon boyutuna zorlar; akıllı tahta sınaması için (yalnızca
    # snapshot misafirde) /etc/phosh/phoc.ini ile 1920x1080 scale=1 ayarlanır.
    cikti_kodu, cikti_adi = kabuk(
        "out=$(ls -1 /sys/class/drm 2>/dev/null | grep -E '^card[0-9]+-' | head -n1 | sed 's/^card[0-9]*-//'); "
        "out=${out:-Virtual-1}; mkdir -p /etc/phosh; "
        f"printf '[core]\\nxwayland = false\\n\\n[output:%s]\\nmode = {gen}x{yuk}\\nscale = 1\\n' \"$out\" "
        "> /etc/phosh/phoc.ini; echo \"$out\""
    )
    print(f"  phoc tahta ayarı: çıktı={cikti_adi or '?'} mod={gen}x{yuk} ölçek=1 (kod={cikti_kodu})", flush=True)
    bas = kabuk("date +%s")[1] or "0"
    kabuk("systemctl start pardusm-kabuk.service", 120)
    print("  kabuk başlatıldı (Phosh durdu)", flush=True)

    kilit = bekle("PARDUSM-KILIT hazır", bas, 300)
    print("  " + (kilit or "HATA: kilit ekranı gelmedi"), flush=True)
    if "kilitli=evet" not in kilit:
        sys.exit(3)
    time.sleep(4)
    q.cek(os.path.join(hedef, "10_Akıllı tahta kilit ekranı.png"))
    for ch in PIN:
        q.tus(ch, tut=50)
        time.sleep(0.4)
    q.tus("ret")
    acildi = bekle("PARDUSM-KILIT açıldı", bas, 60)
    print("  " + (acildi or "HATA: kilit açılmadı"), flush=True)
    if not acildi:
        tani = kabuk(f"journalctl -b --since @{bas} -o cat -t pardusm-kabuk | tail -n 20")[1]
        if tani:
            print("  (tanı) kilit günlüğü:\n    " + tani.replace("\n", "\n    "), flush=True)
        sys.exit(4)

    duzen = bekle("PARDUSM-KABUK düzen", bas, 120)
    print("  " + (duzen or "HATA: ana ekranın düzen satırı gelmedi"), flush=True)
    son = None
    im_tahta = None
    for tur in range(30):
        time.sleep(3)
        im = q.cek()
        s = fark(im, son) if son is not None else 99.0
        p = parlaklik(im)
        print(f"  ana ekran #{tur + 1}: {im.size[0]}x{im.size[1]}, kararlılık={s:.2f}, parlaklık={p:.1f}",
              flush=True)
        son = im
        if s < 1.0 and p >= 6.0:
            im_tahta = im
            break
    if im_tahta is None or "akıllı-tahta" not in duzen:
        print("HATA: akıllı tahta düzeni doğrulanamadı", flush=True)
        if son is not None:
            son.save(os.path.join(hedef, "k9_tahta-son-ekran.png"))
        sys.exit(5)
    y = os.path.join(hedef, "09_Akıllı tahta ve tablet (yatay).png")
    im_tahta.save(y)
    print(f"  {y}", flush=True)
    print("  akıllı tahta sınaması GEÇTİ (aynı kabuk 1920x1080 yatay ekranda kendini uyarladı)", flush=True)
finally:
    q.kapat()
    qga._kapat()
PY
echo "Bitti."
