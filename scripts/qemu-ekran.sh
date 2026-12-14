#!/bin/bash
# QEMU sanal telefonu açıp Phosh'tan gerçek ekran görüntüleri alır
# (tanıtım videosu için: tanitim/ekranlar/NN_Altyazı.png, 720x1440).
# İmaj değişmez (snapshot kipi). Önce: sudo ./build.sh qemu && ./scripts/qemu-test.sh
#
# Kullanım: ./scripts/qemu-ekran.sh [hedef-klasör]
set -euo pipefail
KOK="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
CIKTI="${PARDUSM_CIKTI:-/srv/pardusm/cikti}/qemu"
IMAJ="$CIKTI/pardusm-qemu-rootfs.img"
HEDEF="${1:-$KOK/tanitim/ekranlar}"
SURE="${PARDUSM_TEST_SURE:-1200}"
PIN="$(sed -n 's/^PAROLA=//p' "$KOK/config/pardusm.conf" | tr -d '"' || true)"
PIN="${PIN:-147147}"
[ -f "$IMAJ" ] || { echo "İmaj yok: $IMAJ  (önce: sudo ./build.sh qemu)"; exit 1; }

IS=$(mktemp -d)
SOKET="$IS/monitor.sock"
GUNLUK="$CIKTI/test-seri.log"   # qemu-test.sh --degerlendir okur
mkdir -p "$HEDEF"
: > "$GUNLUK"
# İlk açılış genişletmesi denenebilsin (qemu-test.sh ile aynı; seyrek dosya)
[ "$(stat -c %s "$IMAJ")" -ge $((8*1024*1024*1024)) ] || truncate -s 8G "$IMAJ"

HIZLANDIRMA=(-cpu max)
[ "$(uname -m)" = "aarch64" ] && [ -w /dev/kvm ] && HIZLANDIRMA=(-enable-kvm -cpu host)

qemu-system-aarch64 \
    -M virt "${HIZLANDIRMA[@]}" -smp 4 -m "${PARDUSM_RAM:-1536}" \
    -kernel "$CIKTI/vmlinuz" -initrd "$CIKTI/initrd.img" \
    -append "$(cat "$CIKTI/cmdline.txt")" \
    -drive if=virtio,format=raw,file="$IMAJ",snapshot=on \
    -netdev user,id=ag0 -device virtio-net-pci,netdev=ag0 \
    -device virtio-gpu-pci,xres=720,yres=1440 -display none \
    -device virtio-keyboard-pci -device virtio-tablet-pci \
    -serial file:"$GUNLUK" -monitor unix:"$SOKET",server,nowait -nodefaults &
QEMU_PID=$!
trap 'kill $QEMU_PID 2>/dev/null || true; rm -rf "$IS"' EXIT

# HMP komutu gönderir (socat gerekmesin diye python)
hmp() {
    python3 - "$SOKET" "$*" <<'PY'
import socket, sys, time
s = socket.socket(socket.AF_UNIX)
s.connect(sys.argv[1])
time.sleep(0.2); s.recv(65536)
s.sendall((sys.argv[2] + "\n").encode())
time.sleep(0.6)
s.close()
PY
}
tus() { for t in "$@"; do hmp "sendkey $t"; sleep 0.25; done; }
cek() { # no altyazı
    local dosya="$HEDEF/$1_$2.png"
    # PPM her QEMU derlemesinde vardır (PNG için libpng gerekir); öykünmede yazmak sürebilir
    rm -f "$IS/ekran.ppm"
    hmp "screendump $IS/ekran.ppm"
    for _ in $(seq 1 30); do [ -s "$IS/ekran.ppm" ] && break; sleep 1; done
    sleep 1
    [ -s "$IS/ekran.ppm" ] || { echo "HATA: ekran görüntüsü alınamadı"; exit 1; }
    python3 -c 'import sys; from PIL import Image; Image.open(sys.argv[1]).save(sys.argv[2])' "$IS/ekran.ppm" "$dosya"
    echo "  $dosya"
}

echo "QEMU başladı (pid $QEMU_PID); Phosh'un açılması bekleniyor…"
BASLA=$(date +%s)
until grep -aq 'PARDUSM-DURUM' "$GUNLUK"; do
    kill -0 "$QEMU_PID" 2>/dev/null || { echo "HATA: QEMU kapandı"; tail -n 30 "$GUNLUK"; exit 1; }
    [ $(( $(date +%s) - BASLA )) -lt "$SURE" ] || { echo "HATA: zaman aşımı"; exit 1; }
    sleep 5
done
sleep 25   # arayüzün oturması için (öykünme yavaş)

# Sanal dokunmatik ekranda kaydırma (virtio-tablet: mutlak koordinat 0..32767)
kaydir() { # x y1 y2
    hmp "mouse_move $1 $2"; sleep 0.3
    hmp "mouse_button 1"
    local y
    for y in $(seq "$2" -2500 "$3"); do hmp "mouse_move $1 $y"; done
    hmp "mouse_move $1 $3"; sleep 0.3
    hmp "mouse_button 0"
}
ARA="$CIKTI/ekran-ara"; rm -rf "$ARA"; mkdir -p "$ARA"
ara() { local h="$HEDEF"; HEDEF="$ARA"; cek "$1" "$2"; HEDEF="$h"; }

echo "Ekran görüntüleri:"
cek 01 "Kilit ekranı"
# Kilidi aç: yukarı kaydır (PIN tuş takımı açılır), PIN'i yaz, Enter
kaydir 16384 31000 9000; sleep 6
ara a1 "kaydirma-sonrasi"
for ((i = 0; i < ${#PIN}; i++)); do tus "${PIN:$i:1}"; done
ara a2 "pin-yazildi"
tus ret; sleep 60            # öykünmede PAM doğrulaması ve oturum açılması yavaş
ara a3 "kilit-acildi"
cek 02 "Hoş Geldin uygulaması"
# Uygulama listesi: alt kenardan yukarı kaydırma
kaydir 16384 32700 12000; sleep 15
cek 03 "Uygulamalar"
echo "Bitti. Videoyu üretmek için: python3 tanitim/video.py"
