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
QGA="$IS/qga.sock"      # qemu-guest-agent (pardusm-cihaz-qemu >= 0.1.3)
KULLANICI="$(sed -n 's/^KULLANICI=//p' "$KOK/config/pardusm.conf" | tr -d '"' || true)"
KULLANICI="${KULLANICI:-pardus}"
GUNLUK="$CIKTI/test-seri.log"   # qemu-test.sh --degerlendir okur
ARA="$CIKTI/ekran-ara"
mkdir -p "$HEDEF" "$ARA"
rm -f "$HEDEF"/*.png "$ARA"/*.png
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
    -device virtio-serial-pci \
    -chardev socket,path="$QGA",server=on,wait=off,id=qga0 \
    -device virtserialport,chardev=qga0,name=org.qemu.guest_agent.0 \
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
sleep 10   # Phosh başlangıç arayüzünün çizilmesi için

echo "Ekran görüntüleri (QMP klavye + canlı doğrulama):"
python3 - "$SOKET" "$IS" "$HEDEF" "$ARA" "$PIN" "$QGA" "$KULLANICI" <<'PY'
import base64
import json
import os
import random
import socket
import sys
import time
from PIL import Image, ImageChops, ImageStat

soket_yolu, is_dizini, hedef, ara, pin, qga_yolu, kullanici = sys.argv[1:8]


class Qga:
    """qemu-guest-agent istemcisi: misafirde komut çalıştırır (guest-exec).

    Ajan geç açılabilir ya da hiç olmayabilir (eski imaj); her hata
    'ajan yok' sayılır ve çağıran ekran sezgisine geri döner."""

    def __init__(self, yol):
        self.yol = yol
        self.s = None
        self.tampon = b""

    def _kapat(self):
        if self.s is not None:
            try:
                self.s.close()
            except OSError:
                pass
        self.s = None
        self.tampon = b""

    def _gonder(self, mesaj):
        self.s.sendall((json.dumps(mesaj) + "\n").encode("utf-8"))

    def _yanit(self, son):
        """Sonraki JSON yanıtını döndürür (0xFF ayraçlarını ve bozuk satırları atlar)."""
        while True:
            while b"\n" not in self.tampon:
                kalan = son - time.time()
                if kalan <= 0:
                    raise TimeoutError("QGA yanıt vermedi")
                self.s.settimeout(kalan)
                parca = self.s.recv(65536)
                if not parca:
                    raise ConnectionError("QGA bağlantısı kapandı")
                self.tampon += parca
            satir, self.tampon = self.tampon.split(b"\n", 1)
            satir = satir.strip(b"\xff \r\t")
            if not satir:
                continue
            try:
                return json.loads(satir.decode("utf-8"))
            except ValueError:
                continue

    def esitle(self, zaman=5):
        """guest-sync: eski, yanıtsız kalmış istekleri ayıklar."""
        if self.s is None:
            self.s = socket.socket(socket.AF_UNIX)
            self.s.settimeout(zaman)
            self.s.connect(self.yol)
        kimlik = random.randint(1, 2**31 - 1)
        self._gonder({"execute": "guest-sync", "arguments": {"id": kimlik}})
        son = time.time() + zaman
        while self._yanit(son).get("return") != kimlik:
            pass

    def hazir(self):
        try:
            self.esitle()
            return True
        except (OSError, TimeoutError, ConnectionError):
            self._kapat()
            return False

    def istek(self, ad, arg=None, zaman=10):
        mesaj = {"execute": ad}
        if arg is not None:
            mesaj["arguments"] = arg
        self._gonder(mesaj)
        son = time.time() + zaman
        while True:
            y = self._yanit(son)
            if "error" in y:
                raise RuntimeError(f"QGA {ad}: {y['error']}")
            if "return" in y:
                return y["return"]

    def calistir(self, komut, zaman=30):
        """Komutu misafirde root olarak çalıştırır; (çıkış kodu, stdout) ya da None."""
        try:
            if self.s is None:
                self.esitle()
            pid = self.istek("guest-exec", {
                "path": "/bin/sh", "arg": ["-c", komut], "capture-output": True,
            })["pid"]
            son = time.time() + zaman
            while time.time() < son:
                d = self.istek("guest-exec-status", {"pid": pid})
                if d.get("exited"):
                    cikti = base64.b64decode(d.get("out-data", "")).decode("utf-8", "replace")
                    return d.get("exitcode", -1), cikti
                time.sleep(0.5)
        except (OSError, TimeoutError, ConnectionError, RuntimeError, KeyError) as h:
            print(f"  QGA uyarısı: {h}", flush=True)
            self._kapat()
        return None


# Phosh kilitlenince logind oturumuna LockedHint=yes yazar, kilit açılınca no.
KILIT_KOMUTU = (
    f"s=$(loginctl show-user {kullanici} -p Display --value 2>/dev/null); "
    f"[ -n \"$s\" ] || s=$(loginctl list-sessions --no-legend | "
    f"awk '$3==\"{kullanici}\" {{print $1; exit}}'); "
    "[ -n \"$s\" ] && loginctl show-session \"$s\" -p LockedHint --value"
)


def kilit_durumu(qga):
    """'yes' / 'no' ya da bilinmiyorsa None."""
    sonuc = qga.calistir(KILIT_KOMUTU)
    if not sonuc or sonuc[0] != 0:
        return None
    deger = sonuc[1].strip()
    return deger if deger in ("yes", "no") else None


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
qga = Qga(qga_yolu)
ajan = False
for _ in range(12):
    if qga.hazir():
        ajan = True
        break
    time.sleep(5)
print("  qemu-guest-agent: " + ("hazır" if ajan else "yanıt yok (eski imaj?); ekran sezgisi kullanılacak"),
      flush=True)
try:
    # 1. Phosh kilit saat ekranının tamamen çizilmesini bekle (yükleme halkasını atla)
    im1 = None
    for tur in range(18):
        if tur % 3 == 0:
            q.tus("shift")
        time.sleep(4)
        im1 = q.cek()
        p = parlaklik(im1)
        print(f"  kilit ekranı bekleme #{tur + 1}: parlaklık={p:.1f}", flush=True)
        if p >= 1.8:
            time.sleep(2)
            im1 = q.cek()
            break
    y1 = os.path.join(hedef, "01_Kilit ekranı.png")
    im1.save(y1)
    print(f"  {y1}  (parlaklık={parlaklik(im1):.1f})", flush=True)

    # Kilit durumu logind'den okunabiliyorsa (kilitliyken 'yes') kesin ölçüt odur
    ilk_kilit = kilit_durumu(qga) if ajan else None
    ipucu = ilk_kilit == "yes"
    print(f"  logind LockedHint (kilit ekranında): {ilk_kilit or 'bilinmiyor'} -> "
          + ("kilit açılışı LockedHint ile doğrulanacak" if ipucu else "ekran sezgisi kullanılacak"),
          flush=True)

    # 2. Return ile PIN tuş takımını aç, PIN gir ve oturumun açılmasını bekle
    def tus_takimi_ac():
        q.tus("ret")
        son = im1
        for tur in range(12):
            time.sleep(2.5)
            son = q.cek()
            d = fark(son, im1)
            p = parlaklik(son)
            print(f"  tuş takımı bekleme #{tur + 1}: fark={d:.2f}, parlaklık={p:.1f}", flush=True)
            if d >= 2.0 and p >= 3.3:
                time.sleep(1.5)
                return q.cek(), True
        return son, False

    def pin_gir_ve_onayla(taban_im, girilecek=pin):
        for _ in range(2):
            q.tus("backspace", tut=80)
            time.sleep(0.2)
        for ch in girilecek:
            q.tus(ch, tut=100)
            time.sleep(0.45)
        time.sleep(2.0)
        im_pin = q.cek(os.path.join(ara, "a2_pin-yazildi.png"))
        print(f"  PIN girişi fark={fark(im_pin, taban_im):.2f}", flush=True)
        q.tus("ret")
        return im_pin

    im_a1, _ = tus_takimi_ac()
    im_a1.save(os.path.join(ara, "a1_kaydirma-sonrasi.png"))
    im_a2 = pin_gir_ve_onayla(im_a1)

    im_uyg = im_a2
    acildi = False
    yeniden_denendi = False
    for tur in range(18):
        time.sleep(5)
        im_uyg = q.cek()
        d_kilit = fark(im_uyg, im1)
        d_tus = fark(im_uyg, im_a1)
        p = parlaklik(im_uyg)
        kilit = kilit_durumu(qga) if ipucu else None
        print(f"  kilit açılış #{tur + 1}: d_kilit={d_kilit:.2f}, d_tus={d_tus:.2f}, "
              f"parlaklık={p:.1f}, LockedHint={kilit or '-'}", flush=True)
        if ipucu:
            if kilit == "no":
                acildi = True
                break
        elif p >= 14.0 or (d_kilit >= 12.0 and d_tus >= 10.0):
            acildi = True
            break
        if not yeniden_denendi and tur >= 4 and d_kilit < 2.2 and p < 3.4:
            yeniden_denendi = True
            print("  saat ekranına döndü; PIN girişi yeniden deneniyor…", flush=True)
            im_a1, _ = tus_takimi_ac()
            im_a1.save(os.path.join(ara, "a1_kaydirma-sonrasi.png"))
            im_a2 = pin_gir_ve_onayla(im_a1)

    if acildi:
        time.sleep(8)   # uygulama ızgarası simgeleri tam çizilsin
        im_uyg = q.cek()
    im_uyg.save(os.path.join(ara, "a3_kilit-acildi.png"))

    # 3. Uygulama ızgarasından Hoş Geldin (veya Pardus Mobil Merkezi) penceresini aç
    im_pencere = None
    pencere_ad = None
    if acildi:
        # 720x1440 Phosh ızgarasında ölçülen tam simge merkezleri (0..32767)
        adaylar = [
            ("Hoş Geldin uygulaması", 20480, 14900),
            ("Pardus Mobil Merkezi", 12288, 23800),
        ]
        for ad, sx, sy in adaylar:
            q.tikla(sx, sy)
            q.tasi(32767, 32767)  # imleci köşeye gizle
            for tur in range(5):
                time.sleep(5)
                den = q.cek()
                d_u = fark(den, im_uyg)
                p_u = parlaklik(den)
                print(f"  uygulama açılışı [{ad}] #{tur + 1}: fark={d_u:.2f}, parlaklık={p_u:.1f}", flush=True)
                if d_u >= 12.0 and p_u >= 14.0:
                    time.sleep(4)
                    im_pencere = q.cek()
                    pencere_ad = ad
                    break
            if im_pencere is not None:
                break

    # Ekranları tutarlı sırada kaydet (asla siyah, boş ya da yanlış adlı ekran olmasın)
    if not acildi:
        # Kilit açılmadı: ekranda hâlâ kilit/PIN var; "Uygulamalar" adıyla KAYDETME
        y2 = os.path.join(hedef, "02_PIN kilit ekranı.png")
        im_a1.save(y2)
        print(f"  {y2}  (parlaklık={parlaklik(im_a1):.1f})", flush=True)
        print("HATA: Phosh kilidi açılamadı"
              + (" (logind LockedHint hâlâ 'yes')" if ipucu else " (ekran sezgisi)")
              + f"; son ekran: {os.path.join(ara, 'a3_kilit-acildi.png')}", flush=True)
        sys.exit(2)
    print("  kilit açıldı (" + ("logind LockedHint=no" if ipucu else "ekran sezgisi") + ")", flush=True)
    if im_pencere is not None:
        y2 = os.path.join(hedef, "02_Uygulamalar.png")
        im_uyg.save(y2)
        print(f"  {y2}  (parlaklık={parlaklik(im_uyg):.1f})", flush=True)
        y3 = os.path.join(hedef, f"03_{pencere_ad}.png")
        im_pencere.save(y3)
        print(f"  {y3}  (parlaklık={parlaklik(im_pencere):.1f})", flush=True)
    else:
        # Kilit açıldı ama pencere açılmadı: 01 Kilit ekranı, 02 PIN giriş ekranı, 03 Uygulamalar
        y2 = os.path.join(hedef, "02_PIN kilit ekranı.png")
        im_a1.save(y2)
        print(f"  {y2}  (parlaklık={parlaklik(im_a1):.1f})", flush=True)
        y3 = os.path.join(hedef, "03_Uygulamalar.png")
        im_uyg.save(y3)
        print(f"  {y3}  (parlaklık={parlaklik(im_uyg):.1f})", flush=True)

    # 4. Zorunlu parola akışı (yalnızca ajan ve LockedHint varsa; imaj snapshot'ta, değişmez):
    #    varsayılan parola işareti -> Merkez yardımcısıyla rakamlı PIN -> işaret kalkar ->
    #    ekran kilitlenir -> yeni PIN klavyeden girilir -> LockedHint=no
    if ipucu:
        print("Parola akışı sınaması:", flush=True)
        sonuc = {}

        def kabuk(komut, zaman=30):
            r = qga.calistir(komut, zaman)
            return (r[0], r[1].strip()) if r else (-1, "")

        yardimci = "/usr/libexec/pardusm-merkez-yardimci"
        on = f"U=$(id -u {kullanici}) && printf '%s\\n' "
        sonuc["isaret_once"] = "var" if kabuk(
            "test -e /run/pardusm/varsayilan-parola")[0] == 0 else "yok"
        if kabuk(f"test -x {yardimci}")[0] == 0:
            kod, _ = kabuk(on + f"147147 | PKEXEC_UID=$U {yardimci} pin-ayarla")
            sonuc["basit_pin_reddi"] = "evet" if kod == 3 else f"hayir({kod})"
            yeni_pin = "258369"
            kod, _ = kabuk(on + f"{yeni_pin} | PKEXEC_UID=$U {yardimci} pin-ayarla")
            sonuc["yardimci"] = "tamam" if kod == 0 else f"hata({kod})"
        else:
            # Merkez yoksa aynı işi chpasswd ile yap (Ayarlar'ın yaptığı da budur)
            yeni_pin = "258369"
            kod, _ = kabuk(f"printf '%s:%s\\n' {kullanici} {yeni_pin} | chpasswd")
            sonuc["yardimci"] = "chpasswd" if kod == 0 else f"hata({kod})"
        isaret = "var"
        for _ in range(15):   # pardusm-parola-denetle.path /etc/shadow'u izler
            time.sleep(2)
            if kabuk("test -e /run/pardusm/varsayilan-parola")[0] != 0:
                isaret = "yok"
                break
        sonuc["isaret_sonra"] = isaret
        sonuc["hosgeldin"] = "calisiyor" if kabuk(
            "pgrep -f /usr/bin/pardusm-hosgeldin")[0] == 0 else "yok"

        kabuk(f"s=$(loginctl show-user {kullanici} -p Display --value); loginctl lock-session \"$s\"")
        kilitlendi = False
        for _ in range(15):
            time.sleep(2)
            if kilit_durumu(qga) == "yes":
                kilitlendi = True
                break
        sonuc["kilitlendi"] = "evet" if kilitlendi else "hayir"
        sonuc["yeni_pin_acti"] = "hayir"
        if kilitlendi:
            time.sleep(4)
            for deneme in range(2):
                q.tus("ret")
                time.sleep(4)
                im_t = q.cek(os.path.join(ara, f"p{deneme + 1}_yeni-pin-tus-takimi.png"))
                pin_gir_ve_onayla(im_t, yeni_pin)
                for _ in range(12):
                    time.sleep(3)
                    if kilit_durumu(qga) == "no":
                        sonuc["yeni_pin_acti"] = "evet"
                        break
                if sonuc["yeni_pin_acti"] == "evet":
                    break
                print("  yeni PIN ile açılmadı; yeniden deneniyor…", flush=True)
        satir = "PARDUSM-PAROLA-TEST " + " ".join(f"{k}={v}" for k, v in sonuc.items())
        print("  " + satir, flush=True)
        with open(os.path.join(ara, "..", "parola-test.txt"), "w", encoding="utf-8") as f:
            f.write(satir + "\n")
        beklenen = {"isaret_once": "var", "isaret_sonra": "yok", "kilitlendi": "evet",
                    "yeni_pin_acti": "evet"}
        kalan = [k for k, v in beklenen.items() if sonuc.get(k) != v]
        if sonuc.get("yardimci", "").startswith("hata") or \
                sonuc.get("basit_pin_reddi", "evet") != "evet":
            kalan.append("yardimci")
        if kalan:
            print("HATA: parola akışı sınaması kaldı: " + ", ".join(kalan), flush=True)
            sys.exit(3)
        print("  parola akışı sınaması GEÇTİ", flush=True)
finally:
    q.kapat()
    qga._kapat()
PY
echo "Bitti. Videoyu üretmek için: python3 tanitim/video.py"
