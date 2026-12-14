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
SOKET="$IS/qmp.sock"
GUNLUK="$CIKTI/test-seri.log"   # qemu-test.sh --degerlendir okur
ARA="$CIKTI/ekran-ara"
mkdir -p "$HEDEF" "$ARA"
rm -f "$ARA"/*.png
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
    -serial file:"$GUNLUK" -qmp unix:"$SOKET",server,nowait -nodefaults &
QEMU_PID=$!
trap 'kill $QEMU_PID 2>/dev/null || true; rm -rf "$IS"' EXIT

echo "QEMU başladı (pid $QEMU_PID); Phosh'un açılması bekleniyor…"
BASLA=$(date +%s)
until grep -aq 'PARDUSM-DURUM' "$GUNLUK"; do
    kill -0 "$QEMU_PID" 2>/dev/null || { echo "HATA: QEMU kapandı"; tail -n 30 "$GUNLUK"; exit 1; }
    [ $(( $(date +%s) - BASLA )) -lt "$SURE" ] || { echo "HATA: zaman aşımı"; exit 1; }
    sleep 5
done
sleep 10   # arayüzün oturması için

echo "Ekran görüntüleri (QMP klavye + canlı durum doğrulaması):"
python3 - "$SOKET" "$IS" "$HEDEF" "$ARA" "$PIN" <<'PY'
import json
import os
import socket
import sys
import time
from PIL import Image, ImageChops, ImageStat

soket_yolu, is_dizini, hedef, ara, pin = sys.argv[1:6]


class Qmp:
    def __init__(self, yol):
        self.s = socket.socket(socket.AF_UNIX)
        self.s.settimeout(60)
        self.s.connect(yol)
        self.f = self.s.makefile("rwb", buffering=0)
        self._oku()
        self.komut("qmp_capabilities")

    def _oku(self):
        satir = self.f.readline()
        if not satir:
            raise RuntimeError("QMP bağlantısı kapandı")
        return json.loads(satir.decode("utf-8"))

    def komut(self, ad, arg=None):
        mesaj = {"execute": ad}
        if arg is not None:
            mesaj["arguments"] = arg
        self.f.write((json.dumps(mesaj) + "\n").encode("utf-8"))
        while True:
            yanit = self._oku()
            if "return" in yanit:
                return yanit["return"]
            if "error" in yanit:
                print(f"  QMP uyarısı ({ad}): {yanit['error']}", flush=True)
                return None

    def tus(self, qcode, tut=100):
        self.komut("send-key", {
            "keys": [{"type": "qcode", "data": qcode}],
            "hold-time": tut,
        })

    def tasi(self, x, y):
        self.komut("input-send-event", {"events": [
            {"type": "abs", "data": {"axis": "x", "value": int(x)}},
            {"type": "abs", "data": {"axis": "y", "value": int(y)}},
        ]})

    def dugme(self, basili):
        self.komut("input-send-event", {"events": [
            {"type": "btn", "data": {"button": "left", "down": bool(basili)}},
        ]})

    def tikla(self, x, y):
        self.tasi(x, y)
        time.sleep(0.15)
        self.dugme(True)
        time.sleep(0.18)
        self.dugme(False)

    def cek(self, dosya=None):
        ppm = os.path.join(is_dizini, "ekran.ppm")
        if os.path.exists(ppm):
            os.remove(ppm)
        self.komut("screendump", {"filename": ppm})
        for _ in range(20):
            if os.path.exists(ppm) and os.path.getsize(ppm) > 0:
                break
            time.sleep(0.5)
        if not os.path.exists(ppm) or os.path.getsize(ppm) == 0:
            raise RuntimeError("ekran görüntüsü alınamadı")
        im = Image.open(ppm).convert("RGB")
        im.load()
        if dosya:
            im.save(dosya)
            print(f"  {dosya}  (parlaklık={parlaklik(im):.1f})", flush=True)
        return im

    def kapat(self):
        try:
            self.f.close()
            self.s.close()
        except OSError:
            pass


def parlaklik(im):
    return sum(ImageStat.Stat(im).mean) / 3.0


def fark(a, b):
    return sum(ImageStat.Stat(ImageChops.difference(a, b)).mean) / 3.0


q = Qmp(soket_yolu)
try:
    # 1. Ekranı fare olmadan uyandır ve temiz kilit ekranını yakala
    im1 = None
    for _ in range(4):
        q.tus("shift")
        time.sleep(4)
        im1 = q.cek()
        if parlaklik(im1) >= 1.2:
            break
    y1 = os.path.join(hedef, "01_Kilit ekranı.png")
    im1.save(y1)
    print(f"  {y1}  (parlaklık={parlaklik(im1):.1f})", flush=True)

    # 2. Phosh kilit ekranında Return ile PIN tuş takımını aç, bekle, PIN gir, onayla
    def tus_takimi_ac():
        q.tus("ret")
        son = im1
        for tur in range(12):
            time.sleep(2.5)
            son = q.cek()
            d = fark(son, im1)
            print(f"  tuş takımı bekleme #{tur + 1}: fark={d:.2f}, parlaklık={parlaklik(son):.1f}", flush=True)
            if d >= 3.0 and parlaklik(son) >= 3.2:
                time.sleep(2.0)  # kayma animasyonu otursun
                return q.cek(), True
            if tur == 5:
                q.tus("spc")
        return son, False

    def pin_gir_ve_onayla(taban_im):
        for ch in pin:
            q.tus(ch, tut=100)
            time.sleep(0.45)
        time.sleep(2.0)
        im_pin = q.cek(os.path.join(ara, "a2_pin-yazildi.png"))
        print(f"  PIN girişi fark={fark(im_pin, taban_im):.2f}", flush=True)
        q.tus("ret")
        return im_pin

    im_a1, tus_acildi = tus_takimi_ac()
    im_a1.save(os.path.join(ara, "a1_kaydirma-sonrasi.png"))
    im_a2 = pin_gir_ve_onayla(im_a1)

    im_acik = im_a2
    acildi = False
    yeniden_denendi = False
    for tur in range(18):
        time.sleep(5)
        im_acik = q.cek()
        d_kilit = fark(im_acik, im1)
        d_tus = fark(im_acik, im_a1)
        p = parlaklik(im_acik)
        print(f"  kilit açılış #{tur + 1}: d_kilit={d_kilit:.2f}, d_tus={d_tus:.2f}, parlaklık={p:.1f}", flush=True)
        if (d_kilit >= 12.0 and d_tus >= 10.0) or p >= 14.0:
            acildi = True
            break
        # Saat ekranına geri döndüyse bir kez daha temiz dene
        if not yeniden_denendi and tur >= 4 and d_kilit < 2.2 and p < 3.4:
            yeniden_denendi = True
            print("  saat ekranına döndü; PIN girişi yeniden deneniyor…", flush=True)
            im_a1, _ = tus_takimi_ac()
            im_a1.save(os.path.join(ara, "a1_kaydirma-sonrasi.png"))
            im_a2 = pin_gir_ve_onayla(im_a1)

    if acildi:
        time.sleep(12)  # Hoş Geldin penceresi tam çizilsin
        im_acik = q.cek()
    im_acik.save(os.path.join(ara, "a3_kilit-acildi.png"))
    y2 = os.path.join(hedef, "02_Hoş Geldin uygulaması.png")
    im_acik.save(y2)
    print(f"  {y2}  (acildi={acildi}, parlaklık={parlaklik(im_acik):.1f})", flush=True)

    # 3. Uygulama listesi (Phosh genel görünümü — önce klavye, fare gerekirse köşeye çek)
    im3 = im_acik
    for ad, eylem in [
        ("meta_l", lambda: q.tus("meta_l")),
        ("alt-cubuk-tikla", lambda: (q.tikla(16384, 32300), q.tasi(32767, 32767))),
    ]:
        eylem()
        time.sleep(10)
        im3 = q.cek()
        d3 = fark(im3, im_acik)
        print(f"  uygulama listesi [{ad}]: fark={d3:.2f}, parlaklık={parlaklik(im3):.1f}", flush=True)
        if d3 >= 5.0:
            break
    y3 = os.path.join(hedef, "03_Uygulamalar.png")
    im3.save(y3)
    print(f"  {y3}  (parlaklık={parlaklik(im3):.1f})", flush=True)
finally:
    q.kapat()
PY
echo "Bitti. Videoyu üretmek için: python3 tanitim/video.py"
