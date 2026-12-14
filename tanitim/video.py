#!/usr/bin/env python3
"""Pardus Mobil tanıtım videosu üretici: 3840x2160 (4K), 30 fps, H.264 + AAC.

Kareleri PIL ile çizer, ham olarak ffmpeg'e borulayıp kodlatır; fon müziğini
saf Python ile sentezler (ek kütüphane gerekmez).

Kullanım (WSL içinde):
  python3 tanitim/video.py                          -> tanitim/cikti/pardusm-tanitim-4k.mp4
  python3 tanitim/video.py --onizleme 3,12,25       -> verilen saniyelerden PNG kareler
  python3 tanitim/video.py --ffmpeg /yol/ffmpeg --sessiz

Gerçek ekran görüntüleri: tanitim/ekranlar/NN_Altyazı.png (720x1440, QEMU'dan
scripts/qemu-ekran.sh ile alınır). Klasör boşsa "Arayüz" sahnesi atlanır ve
QEMU açılış testi "geçti" diye gösterilmez: video yalnızca gerçekleşmiş olanı anlatır.
Ortam: PARDUSM_ILETISIM="ad · e-posta" kapanış kartına iletişim satırı ekler.
"""
import argparse
import array
import glob
import math
import os
import subprocess
import sys
import wave

from PIL import Image, ImageChops, ImageDraw, ImageFont, ImageFilter

KOK = os.path.dirname(os.path.abspath(__file__))
W, H = 3840, 2160
S = W / 1920          # tasarım 1920x1080 biriminde yapılır, 2 ile ölçeklenir
FPS = 30
YAZI_TIPI = "/usr/share/fonts/truetype/ubuntu/UbuntuSans[wdth,wght].ttf"

LACIVERT = (10, 16, 30)
BEYAZ = (242, 244, 248)
SOLUK = (150, 164, 190)
AMBER = (245, 179, 1)
TURKUAZ = (46, 196, 182)
MAVI = (96, 146, 255)
KART = (19, 28, 48)
KART_KENAR = (40, 54, 84)

# ---------------------------------------------------------------- yardımcılar
_yazitipleri = {}


def font(px, agirlik=400):
    anahtar = (px, agirlik)
    if anahtar not in _yazitipleri:
        f = ImageFont.truetype(YAZI_TIPI, round(px * S))
        f.set_variation_by_axes([100, agirlik])
        _yazitipleri[anahtar] = f
    return _yazitipleri[anahtar]


def boyali(maske, renk):
    """L maskesinden tek renkli RGBA görüntü (kenar yumuşatması temiz kalır)."""
    im = Image.new("RGBA", maske.size, renk + (255,))
    im.putalpha(maske)
    return im


def yazi(metin, px, agirlik=400, renk=BEYAZ):
    f = font(px, agirlik)
    sol, _, sag, _ = f.getbbox(metin)
    yukari, asagi = f.getmetrics()
    maske = Image.new("L", (sag - sol + 6, yukari + asagi + 6), 0)
    ImageDraw.Draw(maske).text((3 - sol, 3), metin, font=f, fill=255)
    return boyali(maske, renk)


def paragraf(metin, px, genislik, agirlik=400, renk=SOLUK, aralik=1.38, hiza="sol"):
    f = font(px, agirlik)
    gen = round(genislik * S)
    satirlar, cur = [], ""
    for kelime in metin.split():
        dene = (cur + " " + kelime).strip()
        if f.getlength(dene) <= gen or not cur:
            cur = dene
        else:
            satirlar.append(cur)
            cur = kelime
    if cur:
        satirlar.append(cur)
    yukari, asagi = f.getmetrics()
    lh = round(px * S * aralik)
    maske = Image.new("L", (gen + 6, lh * (len(satirlar) - 1) + yukari + asagi + 6), 0)
    d = ImageDraw.Draw(maske)
    for i, s in enumerate(satirlar):
        x = 3
        if hiza == "orta":
            x = 3 + (gen - f.getlength(s)) / 2
        d.text((x, 3 + i * lh), s, font=f, fill=255)
    return boyali(maske, renk)


def sekil(w, h, ciz):
    """2 kat büyük çizip küçülterek kenar yumuşatmalı L maskesi üretir."""
    k = 2
    pw, ph = round(w * S), round(h * S)
    m = Image.new("L", (pw * k, ph * k), 0)
    ciz(ImageDraw.Draw(m), pw * k, ph * k, S * k)
    return m.resize((pw, ph), Image.LANCZOS)


def kutu(w, h, r, renk, kenar=None, kalinlik=1.5):
    if kenar is None:
        m = sekil(w, h, lambda d, pw, ph, s: d.rounded_rectangle([0, 0, pw - 1, ph - 1], round(r * s), fill=255))
        return boyali(m, renk)
    dis = boyali(sekil(w, h, lambda d, pw, ph, s: d.rounded_rectangle([0, 0, pw - 1, ph - 1], round(r * s), fill=255)), kenar)
    ic = sekil(w, h, lambda d, pw, ph, s: d.rounded_rectangle(
        [kalinlik * s, kalinlik * s, pw - 1 - kalinlik * s, ph - 1 - kalinlik * s], round((r - kalinlik) * s), fill=255))
    dis.alpha_composite(boyali(ic, renk))
    return dis


def daire(cap, renk):
    return boyali(sekil(cap, cap, lambda d, pw, ph, s: d.ellipse([0, 0, pw - 1, ph - 1], fill=255)), renk)


def tik(cap, zemin, isaret=LACIVERT):
    im = daire(cap, zemin)

    def ciz(d, pw, ph, s):
        d.line([(pw * .28, ph * .52), (pw * .44, ph * .68), (pw * .74, ph * .34)], fill=255,
               width=round(cap * .11 * s), joint="curve")
    im.alpha_composite(boyali(sekil(cap, cap, ciz), isaret))
    return im


def logo(boy=1.0):
    """Proje işareti: yuvarlak köşeli telefon çerçevesi + turkuaz nokta (özgün çizim)."""
    w, h = 118 * boy, 196 * boy

    def cerceve(d, pw, ph, s):
        t = 9 * boy * s
        d.rounded_rectangle([0, 0, pw - 1, ph - 1], round(26 * boy * s), fill=255)
        d.rounded_rectangle([t, t, pw - 1 - t, ph - 1 - t], round(18 * boy * s), fill=0)
        d.rounded_rectangle([pw * .36, ph * .085, pw * .64, ph * .085 + 6 * boy * s], round(3 * boy * s), fill=255)
    im = boyali(sekil(w, h, cerceve), AMBER)
    nokta = daire(22 * boy, TURKUAZ)
    im.alpha_composite(nokta, (round((im.width - nokta.width) / 2), round(im.height * .74)))
    return im


def birlestir(taban, parcalar):
    """parcalar: (sprite, x, y) tasarım biriminde; taban RGBA üzerine yapıştırır."""
    for sp, x, y in parcalar:
        taban.alpha_composite(sp, (round(x * S), round(y * S)))
    return taban


def koy(kare, sp, x, y, alfa=1.0, hiza="sol"):
    if alfa <= 0.004:
        return
    px, py = round(x * S), round(y * S)
    if hiza == "orta":
        px -= sp.width // 2
    elif hiza == "sag":
        px -= sp.width
    a = sp.getchannel("A")
    if alfa < 0.996:
        a = a.point(lambda v, f=alfa: int(v * f))
    kare.paste(sp, (px, py), a)


def yumusak(x):
    x = min(max(x, 0.0), 1.0)
    return 1 - (1 - x) ** 3


def giris(t, t0, sure=0.8, kayma=34):
    e = yumusak((t - t0) / sure)
    return e, (1 - e) * kayma


def cikis(t, sure, uzunluk=0.7):
    return 1 - yumusak((t - (sure - uzunluk)) / uzunluk)


# ---------------------------------------------------------------- arka plan
PAY = 90  # kayma payı (piksel, 4K)


def arka_plan_yap():
    kw, kh = 480, 270
    k = Image.new("RGB", (kw, kh))
    px = k.load()
    for y in range(kh):
        for x in range(kw):
            u, v = x / kw, y / kh
            r = LACIVERT[0] + 6 * v
            g = LACIVERT[1] + 8 * v
            b = LACIVERT[2] + 16 * v
            # sağ üstte amber, sol altta turkuaz, çok hafif ışıma
            d1 = math.exp(-(((u - .86) / .30) ** 2 + ((v - .12) / .36) ** 2))
            d2 = math.exp(-(((u - .10) / .34) ** 2 + ((v - .92) / .40) ** 2))
            r += 34 * d1 + 4 * d2
            g += 22 * d1 + 26 * d2
            b += 2 * d1 + 28 * d2
            px[x, y] = (int(r), int(g), int(b))
    k = k.filter(ImageFilter.GaussianBlur(6))
    k = k.resize((W + 2 * PAY, H + 2 * PAY), Image.BICUBIC)
    # bantlaşmayı önlemek için çok hafif tane
    gurultu = Image.effect_noise((W + 2 * PAY, H + 2 * PAY), 22)
    art = gurultu.point(lambda v: max(v - 128, 0) // 8)   # ±birkaç seviye
    eks = gurultu.point(lambda v: max(128 - v, 0) // 8)
    return Image.merge("RGB", [ImageChops.subtract(ImageChops.add(c, art), eks) for c in k.split()])


ARKA = None


def kare_baslat(tg):
    dx = PAY + round(PAY * .9 * math.sin(tg * 0.045))
    dy = PAY + round(PAY * .9 * math.cos(tg * 0.037))
    return ARKA.crop((dx, dy, dx + W, dy + H))


# ---------------------------------------------------------------- içerik
EKRANLAR = sorted(glob.glob(os.path.join(KOK, "ekranlar", "*.png")))
QEMU_GECTI = len(EKRANLAR) > 0
ILETISIM = os.environ.get("PARDUSM_ILETISIM", "").strip()


def ust_baslik(etiket, baslik):
    return yazi(etiket, 22, 700, AMBER), yazi(baslik, 62, 700, BEYAZ)


class Sahne:
    sure = 10.0

    def hazirla(self):
        pass

    def ciz(self, k, t):
        pass


class Acilis(Sahne):
    sure = 7.5

    def hazirla(self):
        self.logo = logo(1.0)
        self.baslik = yazi("Pardus Mobil", 128, 800)
        self.cizgi = kutu(300, 6, 3, AMBER)
        self.alt = yazi("Pardus 25 tabanlı, telefonlar için özgür yazılım işletim sistemi", 40, 400, SOLUK)

    def ciz(self, k, t):
        c = cikis(t, self.sure)
        a, dy = giris(t, 0.3, 1.1, 50)
        koy(k, self.logo, 960, 235 + dy, a * c, "orta")
        a, dy = giris(t, 0.9, 1.0)
        koy(k, self.baslik, 960, 470 + dy, a * c, "orta")
        e = yumusak((t - 1.5) / 1.1)
        if e > 0:
            w = max(1, round(self.cizgi.width * e))
            koy(k, self.cizgi.crop((0, 0, w, self.cizgi.height)), 960 - (w / S) / 2, 650, c)
        a, dy = giris(t, 1.9, 1.0)
        koy(k, self.alt, 960, 690 + dy, a * c, "orta")


class Neden(Sahne):
    sure = 10.5
    KARTLAR = [
        ("01", "Yerli ve özgür",
         "GPL-3.0 lisanslı özgür yazılım; Türkiye'nin kendi dağıtımı Pardus'un üzerine kurulu."),
        ("02", "Aynı paket deposu",
         "Sistem paketleri doğrudan resmî Pardus 25 deposundan gelir; mobil paketler imzalı ayrı bir depoda durur."),
        ("03", "Türkçe öncelikli",
         "Türkçe arayüz, Türkçe klavye ve İstanbul saati ilk açılıştan itibaren hazır."),
    ]

    def hazirla(self):
        self.etiket, self.baslik = ust_baslik("AMAÇ", "Neden Pardus Mobil?")
        self.kartlar = []
        for no, bas, ack in self.KARTLAR:
            kart = kutu(520, 400, 28, KART, KART_KENAR)
            birlestir(kart, [
                (kutu(56, 6, 3, AMBER), 48, 52),
                (yazi(no, 44, 700, AMBER), 46, 80),
                (yazi(bas, 38, 600, BEYAZ), 46, 160),
                (paragraf(ack, 27, 430), 46, 224),
            ])
            self.kartlar.append(kart)

    def ciz(self, k, t):
        c = cikis(t, self.sure)
        a, dy = giris(t, 0.2)
        koy(k, self.etiket, 150, 150 + dy, a * c)
        koy(k, self.baslik, 150, 186 + dy, a * c)
        for i, kart in enumerate(self.kartlar):
            a, dy = giris(t, 0.8 + i * 0.45, 0.9, 60)
            koy(k, kart, 150 + i * 550, 360 + dy, a * c)


class Mimari(Sahne):
    sure = 13.5
    KATMANLAR = [  # alttan üste
        ("Pardus 25 · arm64", "yirmibes · yirmibes-deb · güvenlik güncellemeleri", "Pardus deposu", MAVI),
        ("pardusm-temel · pardusm-guvenlik · pardusm-uygulamalar",
         "Türkçe ayarlar, Phosh, güvenlik duvarı, modem, ses, Telefon, Mesajlar…", "Pardus Mobil deposu", AMBER),
        ("pardusm-cihaz-<cihaz>", "Çekirdek, donanım yazılımı, boot.img aracı", "Cihaza özel", TURKUAZ),
    ]

    def hazirla(self):
        self.etiket, self.baslik = ust_baslik("MİMARİ", "Katman katman Pardus")
        self.katmanlar = []
        for bas, alt, tag, renk in self.KATMANLAR:
            kat = kutu(1400, 170, 24, KART, KART_KENAR)
            etk = yazi(tag, 22, 700, renk)
            hap = kutu(etk.width / S + 40, 46, 23, tuple(int(c * .22 + k * .78) for c, k in zip(renk, KART)))
            birlestir(hap, [(etk, 20, 7)])
            birlestir(kat, [
                (kutu(8, 110, 4, renk), 34, 30),
                (yazi(bas, 34, 600, BEYAZ), 72, 38),
                (yazi(alt, 26, 400, SOLUK), 72, 96),
                (hap, 1400 - 40 - hap.width / S, 62),
            ])
            self.katmanlar.append(kat)
        p1 = yazi("Telefonlar yeni uygulama ve ayarları", 30, 500, SOLUK)
        kod = Image.new("RGBA", (1, 1))
        kod_f = ImageFont.truetype("/usr/share/fonts/truetype/ubuntu/UbuntuSansMono[wght].ttf", round(28 * S))
        kod_f.set_variation_by_axes([600])
        sol, _, sag, _ = kod_f.getbbox("apt upgrade")
        m = Image.new("L", (sag - sol + 6, p1.height), 0)
        ImageDraw.Draw(m).text((3 - sol, 3 + round(2 * S)), "apt upgrade", font=kod_f, fill=255)
        kod = kutu(m.width / S + 32, p1.height / S + 4, 10, (40, 34, 14))
        kod.alpha_composite(boyali(m, AMBER), (round(16 * S), round(2 * S)))
        p3 = yazi("ile alır.", 30, 500, SOLUK)
        bosluk = round(12 * S)
        self.not_ = Image.new("RGBA", (p1.width + kod.width + p3.width + 2 * bosluk, kod.height), (0, 0, 0, 0))
        self.not_.alpha_composite(p1, (0, round(2 * S)))
        self.not_.alpha_composite(kod, (p1.width + bosluk, 0))
        self.not_.alpha_composite(p3, (p1.width + kod.width + 2 * bosluk, round(2 * S)))

    def ciz(self, k, t):
        c = cikis(t, self.sure)
        a, dy = giris(t, 0.2)
        koy(k, self.etiket, 150, 150 + dy, a * c)
        koy(k, self.baslik, 150, 186 + dy, a * c)
        for i, kat in enumerate(self.katmanlar):
            a, dy = giris(t, 0.9 + i * 0.9, 1.0, 70)
            koy(k, kat, 260, 690 - i * 190 + dy, a * c)
        a, dy = giris(t, 4.0)
        koy(k, self.not_, 960, 900 + dy, a * c, "orta")


class Arayuz(Sahne):
    sure = 12.5

    def hazirla(self):
        self.etiket, self.baslik = ust_baslik("ARAYÜZ", "Phosh arayüzü, QEMU sanal telefonda")
        self.telefonlar = []
        for yol in EKRANLAR[:3]:
            ad = os.path.splitext(os.path.basename(yol))[0]
            altyazi = ad.split("_", 1)[1] if "_" in ad else ad
            tel = kutu(360, 700, 46, (6, 9, 18), (70, 84, 116), 2.5)
            ekran = Image.open(yol).convert("RGB").resize((round(330 * S), round(660 * S)), Image.LANCZOS)
            m = sekil(330, 660, lambda d, pw, ph, s: d.rounded_rectangle([0, 0, pw - 1, ph - 1], round(32 * s), fill=255))
            ekran = ekran.convert("RGBA")
            ekran.putalpha(m)
            tel.alpha_composite(ekran, (round(15 * S), round(20 * S)))
            self.telefonlar.append((tel, yazi(altyazi, 28, 500, SOLUK)))
        self.gercek = yazi("Gerçek ekran görüntüleri · otomatik açılış testinden", 22, 500, (110, 124, 150))

    def ciz(self, k, t):
        c = cikis(t, self.sure)
        a, dy = giris(t, 0.2)
        koy(k, self.etiket, 150, 120 + dy, a * c)
        koy(k, self.baslik, 150, 156 + dy, a * c)
        n = len(self.telefonlar)
        for i, (tel, alt) in enumerate(self.telefonlar):
            x = 960 + (i - (n - 1) / 2) * 470
            a, dy = giris(t, 0.8 + i * 0.5, 1.1, 90)
            koy(k, tel, x, 270 + dy, a * c, "orta")
            koy(k, alt, x, 990 + dy, a * c, "orta")
        a, _ = giris(t, 2.5)
        koy(k, self.gercek, 1770, 160, a * c, "sag")


class Hazir(Sahne):
    sure = 12.5

    def hazirla(self):
        self.etiket, self.baslik = ust_baslik("BUGÜNE KADAR", "Neler hazır?")
        maddeler = [
            "Pardus 25 arm64 deposundan telefon imajı üreten derleme sistemi",
            "İmzalı Pardus Mobil apt deposu ve 11 kendi paketimiz",
            "Telefon, Mesajlar, Saat, Takvim, Kamera, Harita dâhil 20 hazır uygulama",
            "Kendi uygulamalarımız: Hoş Geldin ve Pardus Mobil Merkezi (Rust + GTK4)",
            "Güvenlik duvarı ve otomatik Pardus güvenlik güncellemeleri",
            "Snapdragon 845 cihaz paketi: OnePlus 6/6T, Poco F1",
            "200'ü aşkın otomatik kontrol" + (" ve QEMU açılış testi" if QEMU_GECTI else ""),
        ]
        self.tik = tik(46, AMBER)
        self.maddeler = [yazi(m, 34, 500, BEYAZ) for m in maddeler]

    def ciz(self, k, t):
        c = cikis(t, self.sure)
        a, dy = giris(t, 0.2)
        koy(k, self.etiket, 150, 150 + dy, a * c)
        koy(k, self.baslik, 150, 186 + dy, a * c)
        for i, m in enumerate(self.maddeler):
            a, dx = giris(t, 0.9 + i * 0.55, 0.8, 40)
            y = 320 + i * 92
            koy(k, self.tik, 190 - dx, y, a * c)
            koy(k, m, 270 + dx * .5, y - 2, a * c)


class YolHaritasi(Sahne):
    sure = 14.0

    def hazirla(self):
        self.etiket, self.baslik = ust_baslik("YOL HARİTASI", "Adım adım cebe")
        kademeler = [
            ("Derleme altyapısı", "Tamamlandı" if QEMU_GECTI else "Son aşamada", TURKUAZ if QEMU_GECTI else AMBER),
            ("Pardus Mobil deposu", "Hazır · yayın yeri seçilecek", TURKUAZ),
            ("İlk gerçek telefonlar", "Snapdragon 845 · sırada", AMBER if QEMU_GECTI else SOLUK),
            ("Geniş Android uyumu", "Halium · tasarım hazır", SOLUK),
        ]
        self.ogeler = []
        for i, (bas, durum, renk) in enumerate(kademeler):
            durum_yazi = yazi(durum, 24, 600, renk)
            hap = kutu(durum_yazi.width / S + 44, 48, 24, tuple(int(c * .20 + k * .80) for c, k in zip(renk, KART)))
            birlestir(hap, [(durum_yazi, 22, 7)])
            self.ogeler.append((
                yazi(f"KADEME {i + 1}", 22, 700, SOLUK),
                daire(44, renk), daire(20, LACIVERT),
                paragraf(bas, 36, 380, 600, BEYAZ, 1.25, "orta"),
                hap,
            ))
        self.hat = kutu(1440, 4, 2, KART_KENAR)

    def ciz(self, k, t):
        c = cikis(t, self.sure)
        a, dy = giris(t, 0.2)
        koy(k, self.etiket, 150, 150 + dy, a * c)
        koy(k, self.baslik, 150, 186 + dy, a * c)
        e = yumusak((t - 0.8) / 2.4)
        if e > 0:
            w = max(1, round(self.hat.width * e))
            koy(k, self.hat.crop((0, 0, w, self.hat.height)), 240, 538, c)
        for i, (etk, nokta, ic, bas, hap) in enumerate(self.ogeler):
            x = 240 + i * 480
            a, dy = giris(t, 1.0 + i * 0.6, 0.9, 40)
            koy(k, etk, x, 440 + dy, a * c, "orta")
            koy(k, nokta, x, 518, a * c, "orta")
            koy(k, ic, x, 530, a * c, "orta")
            koy(k, bas, x, 610 + dy, a * c, "orta")
            koy(k, hap, x, 720 + dy, a * c, "orta")


class Kapanis(Sahne):
    sure = 9.0

    def hazirla(self):
        self.logo = logo(0.8)
        self.baslik = yazi("Pardus Mobil", 110, 800)
        self.slogan = yazi("Pardus'u cebe taşıyoruz.", 46, 500, AMBER)
        self.dipnot = yazi("Pardus 25 tabanlı bağımsız özgür yazılım projesi (GPL-3.0) · TÜBİTAK ULAKBİM'in resmî ürünü değildir",
                           22, 400, (110, 124, 150))
        self.iletisim = yazi(ILETISIM, 30, 500, BEYAZ) if ILETISIM else None

    def ciz(self, k, t):
        c = cikis(t, self.sure, 1.4)
        a, dy = giris(t, 0.3, 1.0, 40)
        koy(k, self.logo, 960, 250 + dy, a * c, "orta")
        a, dy = giris(t, 0.8, 1.0)
        koy(k, self.baslik, 960, 440 + dy, a * c, "orta")
        a, dy = giris(t, 1.5, 1.0)
        koy(k, self.slogan, 960, 600 + dy, a * c, "orta")
        if self.iletisim:
            a, dy = giris(t, 2.2, 1.0)
            koy(k, self.iletisim, 960, 720 + dy, a * c, "orta")
        a, _ = giris(t, 2.6, 1.2)
        koy(k, self.dipnot, 960, 990, a * c, "orta")


def sahneler():
    liste = [Acilis(), Neden(), Mimari()]
    if EKRANLAR:
        liste.append(Arayuz())
    liste += [Hazir(), YolHaritasi(), Kapanis()]
    for s in liste:
        s.hazirla()
    return liste


def kare(liste, tg):
    k = kare_baslat(tg)
    bas = 0.0
    for s in liste:
        if tg < bas + s.sure:
            s.ciz(k, tg - bas)
            break
        bas += s.sure
    return k


# ---------------------------------------------------------------- müzik
def muzik(yol, sure, hz=44100):
    """Yavaş, yumuşak bir akor dizisi (Am9 - Fmaj7 - C - G) sentezler."""
    akorlar = [
        [110.00, 164.81, 261.63, 329.63, 493.88],
        [87.31, 174.61, 261.63, 329.63, 440.00],
        [130.81, 196.00, 261.63, 329.63, 392.00],
        [98.00, 146.83, 246.94, 293.66, 440.00],
    ]
    n = int(sure * hz)
    parca = sure / len(akorlar)
    ortu = 3.0
    sol = array.array("h", bytes(2 * n))
    tampon = [0.0] * n
    for ai, akor in enumerate(akorlar):
        bas = max(0.0, ai * parca - ortu / 2)
        son = min(sure, (ai + 1) * parca + ortu / 2)
        i0, i1 = int(bas * hz), int(son * hz)
        for fi, f in enumerate(akor):
            for ayar in (-0.6, 0.6):
                w = 2 * math.pi * (f + ayar * (1 + fi * .3)) / hz
                gen = 0.16 if fi == 0 else 0.10 / (1 + fi * .25)
                faz = fi * 1.3
                for i in range(i0, i1):
                    tt = (i - i0) / hz
                    zarf = min(1.0, tt / ortu, (son - bas - tt) / ortu)
                    zarf = 0.5 - 0.5 * math.cos(math.pi * max(zarf, 0.0))
                    tampon[i] += gen * zarf * math.sin(w * (i - i0) + faz)
    tepe = max(abs(v) for v in tampon) or 1.0
    olcek = 0.30 * 32767 / tepe
    for i in range(n):
        tt = i / hz
        g = min(1.0, tt / 2.5, (sure - tt) / 3.5)
        sol[i] = int(tampon[i] * olcek * max(g, 0.0))
    stereo = array.array("h", bytes(4 * n))
    stereo[0::2] = sol
    stereo[1::2] = sol
    with wave.open(yol, "wb") as w:
        w.setnchannels(2)
        w.setsampwidth(2)
        w.setframerate(hz)
        w.writeframes(stereo.tobytes())


# ---------------------------------------------------------------- ana akış
def main():
    global ARKA
    p = argparse.ArgumentParser()
    p.add_argument("--onizleme", help="virgülle saniyeler; PNG kare üretir")
    p.add_argument("--ffmpeg", default="ffmpeg")
    p.add_argument("--preset", default="faster",
                   help="x264 ön ayarı (kalite CRF 17 ile sabit; yavaş ön ayar yalnızca dosyayı küçültür)")
    p.add_argument("--sessiz", action="store_true", help="fon müziği ekleme")
    p.add_argument("--cikti", default=os.path.join(KOK, "cikti", "pardusm-tanitim-4k.mp4"))
    a = p.parse_args()

    ARKA = arka_plan_yap()
    liste = sahneler()
    toplam = sum(s.sure for s in liste)
    os.makedirs(os.path.dirname(a.cikti), exist_ok=True)

    if a.onizleme:
        for sn in a.onizleme.split(","):
            yol = os.path.join(os.path.dirname(a.cikti), f"onizleme-{float(sn):05.1f}.png")
            kare(liste, float(sn)).resize((1920, 1080), Image.LANCZOS).save(yol)
            print(yol)
        print(f"Toplam süre: {toplam:.1f} sn, sahne: {[type(s).__name__ for s in liste]}")
        return

    girdiler = ["-f", "rawvideo", "-pix_fmt", "rgb24", "-s", f"{W}x{H}", "-r", str(FPS), "-i", "-"]
    ses = []
    if not a.sessiz:
        wav = os.path.join(os.path.dirname(a.cikti), "muzik.wav")
        print("Müzik sentezleniyor…", flush=True)
        muzik(wav, toplam)
        girdiler += ["-i", wav]
        ses = ["-c:a", "aac", "-b:a", "192k", "-shortest"]
    komut = [a.ffmpeg, "-y", "-loglevel", "error", *girdiler,
             "-vf", "scale=out_color_matrix=bt709:out_range=tv,format=yuv420p",
             "-c:v", "libx264", "-preset", a.preset, "-crf", "17", "-tune", "animation",
             "-profile:v", "high", "-threads", "4",
             "-colorspace", "bt709", "-color_primaries", "bt709", "-color_trc", "bt709",
             *ses, "-movflags", "+faststart", a.cikti]
    surec = subprocess.Popen(komut, stdin=subprocess.PIPE)
    adet = int(round(toplam * FPS))
    for i in range(adet):
        surec.stdin.write(kare(liste, i / FPS).tobytes())
        if i % (FPS * 5) == 0:
            print(f"kare {i}/{adet} (%{100 * i // adet})", flush=True)
    surec.stdin.close()
    kod = surec.wait()
    if kod != 0:
        sys.exit(f"ffmpeg hata kodu {kod}")
    print(f"Hazır: {a.cikti}  ({toplam:.1f} sn, {W}x{H}, {FPS} fps)")


if __name__ == "__main__":
    main()
