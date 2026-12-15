"""QEMU sanal telefonu denetleme araçları: QMP (ekran, klavye, dokunmatik) ve
qemu-guest-agent (misafirde komut). scripts/qemu-ekran.sh kullanır."""
import base64
import json
import os
import random
import socket
import tempfile
import time

from PIL import Image, ImageChops, ImageStat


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
            bekle = 0.05
            while time.time() < son:
                d = self.istek("guest-exec-status", {"pid": pid})
                if d.get("exited"):
                    cikti = base64.b64decode(d.get("out-data", "")).decode("utf-8", "replace")
                    if d.get("exitcode", 0) != 0 and d.get("err-data"):
                        hata = base64.b64decode(d.get("err-data", "")).decode("utf-8", "replace").strip()
                        if hata:
                            print(f"  QGA stderr ({d.get('exitcode')}): {hata[:200]}", flush=True)
                    return d.get("exitcode", -1), cikti
                time.sleep(bekle)
                bekle = min(0.5, bekle * 1.5)
            print(f"  QGA zaman aşımı ({zaman} sn): {komut[:80]}", flush=True)
        except (OSError, TimeoutError, ConnectionError, RuntimeError, KeyError) as h:
            print(f"  QGA uyarısı: {h}", flush=True)
            self._kapat()
        return None


def kullanici_komutu(kullanici, komut):
    """Komutu kullanıcının oturum D-Bus'ına bağlı olarak (root'tan) çalıştıran kabuk satırı.

    Oturumdan açılan uygulamalar compositor'ün (phoc) ortamını devralır; çizici seçimi
    (GSK_RENDERER, pardusm-cihaz-qemu) ve güncel WAYLAND_DISPLAY oradan alınır."""
    return (
        f"u=$(id -u {kullanici}) && p=$(pgrep -n -x phoc 2>/dev/null || true) && "
        "gsk=$([ -n \"$p\" ] && tr '\\0' '\\n' < /proc/$p/environ 2>/dev/null | grep '^GSK_RENDERER=' || true) && "
        "wl=$(ls -1t /run/user/$u/wayland-[0-9] 2>/dev/null | head -n1 | xargs -r basename || true) && "
        "runuser -u " + kullanici + " -- env "
        "XDG_RUNTIME_DIR=/run/user/$u DBUS_SESSION_BUS_ADDRESS=unix:path=/run/user/$u/bus "
        "${gsk:+$gsk} WAYLAND_DISPLAY=${wl:-wayland-0} " + komut
    )


def kilit_komutu(kullanici):
    """Phosh'un org.gnome.ScreenSaver arayüzü (GetActive): kilitliyse 'yes'.

    Phosh logind LockedHint'i güncellemiyor (QEMU'da kilitliyken 'no' okundu);
    yedek olarak yine de ona bakılır ve kaynağı 'kaynak=' ile yazılır."""
    ekran_koruyucu = kullanici_komutu(
        kullanici,
        "busctl --user call org.gnome.ScreenSaver /org/gnome/ScreenSaver "
        "org.gnome.ScreenSaver GetActive")
    return (
        f"r=$({ekran_koruyucu} 2>/dev/null); "
        "case \"$r\" in \"b true\") echo 'yes kaynak=ScreenSaver'; exit 0;; "
        "\"b false\") echo 'no kaynak=ScreenSaver'; exit 0;; esac; "
        f"s=$(loginctl show-user {kullanici} -p Display --value 2>/dev/null); "
        "[ -n \"$s\" ] && echo \"$(loginctl show-session \"$s\" -p LockedHint --value) kaynak=LockedHint\""
    )


def kilit_kaynakli(qga, kullanici):
    """('yes' | 'no' | None, kaynak)"""
    sonuc = qga.calistir(kilit_komutu(kullanici))
    if not sonuc or sonuc[0] != 0:
        return None, "-"
    parcalar = sonuc[1].split()
    deger = parcalar[0] if parcalar else ""
    kaynak = parcalar[1].split("=", 1)[-1] if len(parcalar) > 1 else "-"
    return (deger if deger in ("yes", "no") else None), kaynak


def kilit_durumu(qga, kullanici):
    """'yes' / 'no' ya da bilinmiyorsa None."""
    return kilit_kaynakli(qga, kullanici)[0]


def ekrani_kilitle(qga, kullanici):
    """Phosh'u kilitler (ScreenSaver.Lock; olmazsa loginctl lock-session)."""
    kilitle = kullanici_komutu(
        kullanici,
        "busctl --user call org.gnome.ScreenSaver /org/gnome/ScreenSaver "
        "org.gnome.ScreenSaver Lock")
    return qga.calistir(
        f"{kilitle} || loginctl lock-session \"$(loginctl show-user {kullanici} -p Display --value)\"")


def surec_var_mi(qga, ad):
    """Misafirde bu programın (ör. pardusm-merkez) süreci var mı? (True / False / None)"""
    sonuc = qga.calistir(f"pgrep -f '(^|/){ad}( |$)' >/dev/null")
    return None if sonuc is None else sonuc[0] == 0


class Qmp:
    def __init__(self, yol, is_dizini=None):
        self._dizin_bizim = is_dizini is None
        self.is_dizini = is_dizini or tempfile.mkdtemp(prefix="pardusm-qmp-")
        self.s = socket.socket(socket.AF_UNIX)
        self.s.settimeout(60)
        # QEMU soketi başladıktan biraz sonra oluşturur (CI 49529804597'de
        # disk-ac yardımcısı ondan önce bağlanmaya çalıştı)
        son = time.time() + 60
        while True:
            try:
                self.s.connect(yol)
                break
            except (FileNotFoundError, ConnectionRefusedError):
                if time.time() > son:
                    raise
                time.sleep(1)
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
        ppm = os.path.join(self.is_dizini, "ekran.ppm")
        if os.path.exists(ppm):
            os.remove(ppm)
        self.komut("screendump", {"filename": ppm})
        for _ in range(20):
            if os.path.exists(ppm) and os.path.getsize(ppm) > 0:
                break
            time.sleep(0.5)
        if not os.path.exists(ppm) or os.path.getsize(ppm) == 0:
            raise RuntimeError("ekran görüntüsü alınamadı")
        for _ in range(3):
            try:
                with Image.open(ppm) as ham:
                    im = ham.convert("RGB")
                    im.load()
                break
            except (OSError, ValueError):
                time.sleep(0.2)
        else:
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
        if self._dizin_bizim and os.path.isdir(self.is_dizini):
            for f in os.listdir(self.is_dizini):
                try:
                    os.remove(os.path.join(self.is_dizini, f))
                except OSError:
                    pass
            try:
                os.rmdir(self.is_dizini)
            except OSError:
                pass


def parlaklik(im):
    return sum(ImageStat.Stat(im).mean) / 3.0


def fark(a, b):
    return sum(ImageStat.Stat(ImageChops.difference(a, b)).mean) / 3.0


def disk_kilidini_ac(q, qga, parola, ara=None, sure=900):
    """Şifreli imaj (LUKS): initramfs'teki unl0kr ekranına disk parolasını yazar.

    İlk aydınlık ekran unl0kr kabul edilir; parola yalnızca ekran hâlâ ona
    benziyorsa (yanlış parola ya da yazılmadı) yeniden yazılır, böylece
    sistem açıldıktan sonra Phosh kilit ekranına tuş gönderilmez.
    Sistem açılıp qemu-guest-agent yanıt verince True döner."""
    son = time.time() + sure
    ornek = None
    deneme = 0
    while time.time() < son:
        time.sleep(8)
        if qga.hazir():
            print(f"  disk kilidi açıldı ({deneme} deneme); qemu-guest-agent yanıt veriyor", flush=True)
            return True
        try:
            im = q.cek()
        except RuntimeError:
            continue
        p = parlaklik(im)
        if ornek is None:
            if p < 3.0:
                continue   # unl0kr henüz çizmedi
            time.sleep(3)
            ornek = q.cek()
            if ara:
                ornek.save(os.path.join(ara, "d0_disk-sifresi.png"))
        elif fark(im, ornek) >= 4.0:
            continue       # ekran değişti: açılış sürüyor
        if deneme >= 3:
            print("  HATA: disk parolası 3 kez kabul edilmedi", flush=True)
            return False
        deneme += 1
        print(f"  unl0kr disk parolası yazılıyor (deneme {deneme}, parlaklık={p:.1f})", flush=True)
        for ch in parola:
            q.tus(ch, tut=90)
            time.sleep(0.3)
        q.tus("ret")
        time.sleep(20)     # argon2id anahtar türetme + açılış
    print("  HATA: disk kilidi zaman aşımı", flush=True)
    return False


if __name__ == "__main__":
    import sys
    if len(sys.argv) == 6 and sys.argv[1] == "disk-ac":
        _q = Qmp(sys.argv[2])
        _qga = Qga(sys.argv[3])
        try:
            sys.exit(0 if disk_kilidini_ac(_q, _qga, sys.argv[4], sys.argv[5]) else 1)
        finally:
            _q.kapat()
            _qga._kapat()
    print("Kullanım: qemu_qmp.py disk-ac <qmp-soketi> <qga-soketi> <parola> <ara-dizin>", file=sys.stderr)
    sys.exit(2)
