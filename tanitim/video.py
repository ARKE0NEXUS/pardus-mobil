#!/usr/bin/env python3
"""Pardus Mobil sinematik tanıtım filmi: yatay 4K (3840x2160) ve dikey (1080x1920), 30 fps.

Pardus 25'in kendi renkleri (duvar kâğıdı paleti), yatayda 2.39:1 sinema
bantları, dikeyde tam ekran 9:16 kurgu, film greni, vinyet, yavaş kamera
hareketleri. Kareler PIL ile çizilir, birden çok çekirdekte paralel üretilir
ve ffmpeg'e borulanır; müzik saf Python ile sentezlenir.

Kullanım:
  python3 tanitim/video.py                       -> tanitim/cikti/pardusm-tanitim-4k.mp4
  python3 tanitim/video.py --dikey               -> tanitim/cikti/pardusm-tanitim-dikey.mp4
  python3 tanitim/video.py --onizleme 3,12,25    -> verilen saniyelerden PNG kareler
  python3 tanitim/video.py --sessiz --preset faster

Girdiler:
  tanitim/ekranlar/NN_Altyazı.png  gerçek QEMU ekranları (scripts/qemu-ekran.sh).
      Yoksa telefon sahnesi atlanır ve QEMU testi "geçti" diye anılmaz:
      film yalnızca gerçekleşmiş olanı anlatır.
  Pardus 25 duvar kâğıdı: /usr/share/backgrounds/pardus25-0_default-dark.svg
      (pardus-wallpaper-25-0) ya da PARDUSM_DUVAR=<svg|png>; rsvg-convert ile
      çizilir. Bulunamazsa aynı paletten bir degrade kullanılır.
  PARDUSM_YAPIM_SAAT: yapım süresi (saat, varsayılan 4).
"""
import argparse
import array
import glob
import math
import multiprocessing
import os
import random
import shutil
import subprocess
import sys
import wave

from PIL import Image, ImageChops, ImageDraw, ImageEnhance, ImageFilter, ImageFont

KOK = os.path.dirname(os.path.abspath(__file__))
PROJE = os.path.dirname(KOK)
DIKEY = False
W, H = 3840, 2160
S = W / 1920          # yatayda 1920x1080, dikeyde 1080x1920 tasarım birimi
FPS = 30
BANT = round((H - W / 2.39) / 2)          # yatayda sinema bandı (4K piksel)
YAZI_TIPI = "/usr/share/fonts/truetype/ubuntu/UbuntuSans[wdth,wght].ttf"


def boyut_ayarla(dikey):
    global DIKEY, W, H, S, BANT
    DIKEY = dikey
    _yazitipleri.clear()
    if dikey:
        W, H, S, BANT = 1080, 1920, 1.0, 0
    else:
        W, H, S = 3840, 2160, 2.0
        BANT = round((H - W / 2.39) / 2)


def tr_buyuk(metin):
    """Türkçe büyük harf dönüşümü (i -> İ, ı -> I)."""
    return metin.replace("i", "İ").replace("ı", "I").upper()

# Pardus 25 duvar kâğıdı paleti (pardus25-0_default-dark/light.svg)
GECE = (8, 18, 19)          # #081213
KOYU = (10, 23, 24)         # #0A1718
DERIN = (18, 41, 44)        # #12292C
PETROL = (50, 109, 117)     # #326D75
CAM = (77, 166, 178)        # #4DA6B2
BUZ = (195, 234, 241)       # #C3EAF1
BEYAZ = (237, 245, 247)     # #EDF5F7
SOLUK = (141, 179, 184)     # #8DB3B8
SIS = (92, 128, 133)

# ---------------------------------------------------------------- yazı ve şekil
_yazitipleri = {}


def font(px, agirlik=400):
    anahtar = (px, agirlik)
    if anahtar not in _yazitipleri:
        f = ImageFont.truetype(YAZI_TIPI, round(px * S))
        f.set_variation_by_axes([100, agirlik])
        _yazitipleri[anahtar] = f
    return _yazitipleri[anahtar]


def boyali(maske, renk):
    im = Image.new("RGBA", maske.size, renk + (255,))
    im.putalpha(maske)
    return im


def yazi(metin, px, agirlik=400, renk=BEYAZ, aralik=0.0):
    """aralik: harf aralığı (em oranı); başlıklarda sinematik açık yazım."""
    f = font(px, agirlik)
    ek = aralik * px * S
    genislik = sum(f.getlength(c) for c in metin) + ek * max(len(metin) - 1, 0)
    yukari, asagi = f.getmetrics()
    maske = Image.new("L", (round(genislik) + 12, yukari + asagi + 8), 0)
    d = ImageDraw.Draw(maske)
    if aralik == 0:
        d.text((6, 4), metin, font=f, fill=255)
    else:
        x = 6.0
        for c in metin:
            d.text((x, 4), c, font=f, fill=255)
            x += f.getlength(c) + ek
    return boyali(maske, renk)


def paragraf(metin, px, genislik, agirlik=400, renk=SOLUK, satir=1.42, hiza="sol"):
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
    lh = round(px * S * satir)
    maske = Image.new("L", (gen + 8, lh * (len(satirlar) - 1) + yukari + asagi + 8), 0)
    d = ImageDraw.Draw(maske)
    for i, s in enumerate(satirlar):
        x = 4 + ((gen - f.getlength(s)) / 2 if hiza == "orta" else 0)
        d.text((x, 4 + i * lh), s, font=f, fill=255)
    return boyali(maske, renk)


def sekil(w, h, ciz):
    k = 2
    pw, ph = round(w * S), round(h * S)
    m = Image.new("L", (pw * k, ph * k), 0)
    ciz(ImageDraw.Draw(m), pw * k, ph * k, S * k)
    return m.resize((pw, ph), Image.LANCZOS)


def kutu(w, h, r, renk):
    return boyali(sekil(w, h, lambda d, pw, ph, s: d.rounded_rectangle([0, 0, pw - 1, ph - 1], round(r * s), fill=255)), renk)


def logo(boy=1.0, renk=BUZ, nokta=CAM):
    """Proje işareti: yuvarlak köşeli telefon çerçevesi + nokta (özgün çizim)."""
    w, h = 118 * boy, 196 * boy

    def cerceve(d, pw, ph, s):
        t = 7 * boy * s
        d.rounded_rectangle([0, 0, pw - 1, ph - 1], round(26 * boy * s), fill=255)
        d.rounded_rectangle([t, t, pw - 1 - t, ph - 1 - t], round(19 * boy * s), fill=0)
        d.rounded_rectangle([pw * .38, ph * .08, pw * .62, ph * .08 + 5 * boy * s], round(3 * boy * s), fill=255)
    im = boyali(sekil(w, h, cerceve), renk)
    n = boyali(sekil(20 * boy, 20 * boy, lambda d, pw, ph, s: d.ellipse([0, 0, pw - 1, ph - 1], fill=255)), nokta)
    im.alpha_composite(n, (round((im.width - n.width) / 2), round(im.height * .76)))
    return im


def koy(kare, sp, x, y, alfa=1.0, hiza="sol"):
    """sp'yi tasarım biriminde (x, y) noktasına yapıştırır; hiza: sol | orta | sag."""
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
    return x * x * (3 - 2 * x)          # smoothstep: sinematik, yavaş başlayıp yavaş biter


def belir(t, t0, sure=1.2):
    return yumusak((t - t0) / sure)


def kaybol(t, t1, sure=1.0):
    return 1 - yumusak((t - t1) / sure)


# ---------------------------------------------------------------- arka planlar
def duvar_kagidi():
    """Pardus 25 koyu duvar kâğıdını hedef boyutun %12 fazlasına çizer; yoksa None."""
    aday = os.environ.get("PARDUSM_DUVAR") or "/usr/share/backgrounds/pardus25-0_default-dark.svg"
    if not os.path.exists(aday):
        return None
    gw, gh = round(W * 1.12), round(H * 1.12)
    if aday.endswith(".svg"):
        if not shutil.which("rsvg-convert"):
            return None
        png = os.path.join(KOK, "cikti", "duvar-dikey.png" if DIKEY else "duvar-4k.png")
        os.makedirs(os.path.dirname(png), exist_ok=True)
        # Dikeyde yüksekliğe göre çizerek 16:9 SVG'nin büyütülmeden keskin kırpılmasını sağla
        olcu = ["-h", str(gh)] if DIKEY else ["-w", str(gw), "-h", str(gh), "--keep-aspect-ratio"]
        subprocess.run(["rsvg-convert", *olcu, "-o", png, aday], check=True)
        aday = png
    im = Image.open(aday).convert("RGB")
    # Kapla: oranı koruyarak doldur, ortadan kırp
    o = max(gw / im.width, gh / im.height)
    im = im.resize((round(im.width * o), round(im.height * o)), Image.LANCZOS)
    x0, y0 = (im.width - gw) // 2, (im.height - gh) // 2
    return im.crop((x0, y0, x0 + gw, y0 + gh))


def degrade(gw, gh):
    kw, kh = (180, 320) if DIKEY else (320, 180)
    k = Image.new("RGB", (kw, kh))
    px = k.load()
    for y in range(kh):
        for x in range(kw):
            u, v = x / kw, y / kh
            d1 = math.exp(-(((u - .78) / .34) ** 2 + ((v - .30) / .40) ** 2))
            d2 = math.exp(-(((u - .15) / .40) ** 2 + ((v - .95) / .35) ** 2))
            px[x, y] = tuple(int(GECE[i] + (DERIN[i] - GECE[i]) * d2 * .8 + (PETROL[i] - GECE[i]) * d1 * .45)
                             for i in range(3))
    return k.filter(ImageFilter.GaussianBlur(5)).resize((gw, gh), Image.BICUBIC)


class Katman:
    """Yavaş yaklaşan (Ken Burns) arka plan."""

    def __init__(self, taban):
        self.taban = taban

    def kare(self, ilerleme, kayma=(0.0, 0.0)):
        # 1.12x tabandan 1.00x -> 1.06x yaklaşma
        o = 1.0 + 0.06 * ilerleme
        cw, ch = self.taban.width / 1.12 / o, self.taban.height / 1.12 / o
        cx = self.taban.width / 2 + kayma[0] * (self.taban.width - cw) / 2
        cy = self.taban.height / 2 + kayma[1] * (self.taban.height - ch) / 2
        kutu_ = (cx - cw / 2, cy - ch / 2, cx + cw / 2, cy + ch / 2)
        return self.taban.resize((W, H), Image.BILINEAR, box=kutu_)


def hazirla_ortak():
    global DUVAR, DUVAR_BULANIK, KARANLIK, VINYET, GRENLER, SIYAH
    gw, gh = round(W * 1.12), round(H * 1.12)
    duvar = duvar_kagidi()
    if duvar is None:
        print("Uyarı: Pardus 25 duvar kâğıdı bulunamadı, paletten degrade kullanılıyor", file=sys.stderr)
        duvar = degrade(gw, gh)
    DUVAR = Katman(ImageEnhance.Brightness(duvar).enhance(0.9))
    DUVAR_BULANIK = Katman(ImageEnhance.Brightness(duvar.filter(ImageFilter.GaussianBlur(28))).enhance(0.6))
    KARANLIK = Katman(degrade(gw, gh))
    SIYAH = Image.new("RGB", (W, H), (3, 7, 8))
    # Vinyet: köşeler %35 kararır
    kw, kh = (108, 192) if DIKEY else (192, 108)
    v = Image.new("L", (kw, kh))
    p = v.load()
    for y in range(kh):
        for x in range(kw):
            r = math.hypot((x / kw - .5) / .62, (y / kh - .5) / .62)
            p[x, y] = int(255 * (1 - 0.35 * min(1.0, max(0.0, r - .35) / .65) ** 1.6))
    v = v.resize((W, H), Image.BICUBIC)
    VINYET = Image.merge("RGB", [v, v, v])
    # Film greni: 6 değişik kare, dönüşümlü
    GRENLER = []
    bol = 10 if DIKEY else 9
    for i in range(6):
        g = Image.effect_noise((W // 2, H // 2), 34).resize((W, H), Image.BICUBIC)
        art = g.point(lambda q, b=bol: max(q - 128, 0) // b)
        eks = g.point(lambda q, b=bol: max(128 - q, 0) // b)
        GRENLER.append((Image.merge("RGB", [art] * 3), Image.merge("RGB", [eks] * 3)))


# ---------------------------------------------------------------- içerik
EKRANLAR = sorted(glob.glob(os.path.join(KOK, "ekranlar", "*.png")))
QEMU_GECTI = len(EKRANLAR) > 0
YAPIM_SAAT = os.environ.get("PARDUSM_YAPIM_SAAT", "4")


def kayit_sayisi():
    try:
        return int(subprocess.run(["git", "-C", PROJE, "rev-list", "--count", "HEAD"],
                                  capture_output=True, text=True, check=True).stdout.strip())
    except (OSError, subprocess.CalledProcessError, ValueError):
        return 0


def paket_sayisi():
    return (len(glob.glob(os.path.join(PROJE, "paketler", "*", "DEBIAN", "control")))
            + len(glob.glob(os.path.join(PROJE, "uygulamalar", "*", "Cargo.toml"))))


class Sahne:
    sure = 8.0
    arka = "karanlik"        # karanlik | duvar | bulanik
    kayma = (0.0, 0.0)

    def hazirla(self):
        pass

    def ciz(self, k, t):
        pass


class SogukAcilis(Sahne):
    """Siyah, ince bir ışık çizgisi, tek cümle."""
    sure = 7.0

    def hazirla(self):
        if DIKEY:
            self.cizgi = kutu(440, 2, 1, CAM)
            self.soz = yazi("Bir akşam. Bir fikir.", 44, 300, BUZ, aralik=0.06)
            self.soz2 = yazi("Pardus'u cebe taşımak.", 54, 500, BEYAZ, aralik=0.02)
        else:
            self.cizgi = kutu(560, 2, 1, CAM)
            self.soz = yazi("Bir akşam. Bir fikir.", 46, 300, BUZ, aralik=0.06)
            self.soz2 = yazi("Pardus'u cebe taşımak.", 64, 500, BEYAZ, aralik=0.02)

    def ciz(self, k, t):
        c = kaybol(t, self.sure - 1.2, 1.1)
        cx, cy = (540, 960) if DIKEY else (960, 538)
        e = yumusak((t - 0.6) / 2.2)
        if e > 0:
            w = max(2, round(self.cizgi.width * e))
            koy(k, self.cizgi.crop(((self.cizgi.width - w) // 2, 0, (self.cizgi.width + w) // 2, self.cizgi.height)),
                cx, cy, c, "orta")
        koy(k, self.soz, cx, cy - 83, belir(t, 1.2, 1.4) * kaybol(t, 3.6, 0.8) * c, "orta")
        koy(k, self.soz2, cx, cy - 90, belir(t, 4.0, 1.3) * c, "orta")


class Baslik(Sahne):
    sure = 9.0
    arka = "duvar"
    kayma = (0.15, -0.1)

    def hazirla(self):
        if DIKEY:
            self.logo = logo(1.15)
            self.ad = yazi("PARDUS MOBİL", 78, 300, BEYAZ, aralik=0.14)
            self.cizgi = kutu(120, 2, 1, CAM)
            self.alt = paragraf("Pardus 25 tabanlı, telefonlar için özgür işletim sistemi",
                                36, 620, 400, BUZ, 1.45, "orta")
        else:
            self.logo = logo(0.9)
            self.ad = yazi("PARDUS MOBİL", 110, 300, BEYAZ, aralik=0.16)
            self.cizgi = None
            self.alt = yazi("Pardus 25 tabanlı, telefonlar için özgür işletim sistemi", 34, 400, BUZ, aralik=0.02)

    def ciz(self, k, t):
        c = kaybol(t, self.sure - 1.3, 1.2)
        if DIKEY:
            koy(k, self.logo, 540, 560 - 16 * belir(t, 0.6, 2.2), belir(t, 0.6, 1.8) * c, "orta")
            koy(k, self.ad, 540, 880, belir(t, 1.6, 2.0) * c, "orta")
            koy(k, self.cizgi, 540, 995, belir(t, 2.3, 1.4) * c, "orta")
            koy(k, self.alt, 540, 1040, belir(t, 3.0, 1.6) * c, "orta")
        else:
            koy(k, self.logo, 960, 250 - 12 * belir(t, 0.6, 2.2), belir(t, 0.6, 1.8) * c, "orta")
            koy(k, self.ad, 960, 505, belir(t, 1.6, 2.0) * c, "orta")
            koy(k, self.alt, 960, 650, belir(t, 3.0, 1.6) * c, "orta")


class Telefon(Sahne):
    """Gerçek ekran görüntüleri tek bir telefonda, sırayla."""
    arka = "bulanik"
    kayma = (-0.2, 0.1)

    def hazirla(self):
        self.ekranlar = EKRANLAR[:3]
        self.her = 5.2
        self.sure = 1.6 + self.her * len(self.ekranlar) + 0.8
        tw, th = (490, 980) if DIKEY else (310, 620)     # ekran (tasarım birimi)
        cerceve_r = 56 if DIKEY else 48
        ekran_r = 42 if DIKEY else 34
        self.govde = kutu(tw + 28, th + 40, cerceve_r, (6, 13, 14))
        kenar = kutu(tw + 32, th + 44, cerceve_r + 2, (60, 120, 129))
        kenar.alpha_composite(self.govde, (round(2 * S), round(2 * S)))
        self.govde = kenar
        maske = sekil(tw, th, lambda d, pw, ph, s: d.rounded_rectangle([0, 0, pw - 1, ph - 1], round(ekran_r * s), fill=255))
        self.ekran_maske = maske
        self.goruntuler = []
        altyazi_px = 26 if DIKEY else 22
        for yol in self.ekranlar:
            ad = os.path.splitext(os.path.basename(yol))[0]
            alt = ad.split("_", 1)[1] if "_" in ad else ad
            ekr = Image.open(yol).convert("RGBA").resize(maske.size, Image.LANCZOS)
            ekr.putalpha(maske)
            self.goruntuler.append((ekr, yazi(tr_buyuk(alt), altyazi_px, 600, CAM, aralik=0.22)))
        # Gölge
        gw, gh = tw + 190, th + 200
        g = Image.new("L", (round(gw * S), round(gh * S)), 0)
        ImageDraw.Draw(g).rounded_rectangle([round(80 * S), round(80 * S), round((gw - 80) * S), round((gh - 80) * S)],
                                            round((cerceve_r + 8) * S), fill=150)
        self.golge = boyali(g.filter(ImageFilter.GaussianBlur(round(38 * S))), (0, 0, 0))
        # Cam üzerinde ışık süpürmesi
        b = Image.new("L", (round((220 if DIKEY else 180) * S), round((th + 240) * S)), 0)
        bd = ImageDraw.Draw(b)
        for i in range(b.width):
            bd.line([(i, 0), (i, b.height)], fill=int(34 * math.sin(math.pi * i / b.width) ** 2))
        self.isik = boyali(b.rotate(-18, expand=True, resample=Image.BICUBIC), BEYAZ)
        # Ekran göstergesi noktaları
        self.nokta_aktif = kutu(24, 6, 3, CAM)
        self.nokta_pasif = kutu(6, 6, 3, PETROL)
        if DIKEY:
            self.kicker = yazi("ARAYÜZ", 24, 600, CAM, aralik=0.32)
            self.bas = paragraf("Phosh: GNOME'un telefon arayüzü, Türkçe.", 46, 640, 300, BEYAZ, 1.22, "orta")
            self.not_ = yazi("Gerçek ekran görüntüleri · QEMU otomatik testi", 22, 400, SIS)
        else:
            self.kicker = yazi("ARAYÜZ", 22, 600, CAM, aralik=0.3)
            self.bas = paragraf("Phosh: GNOME'un telefon arayüzü, Türkçe.", 58, 640, 300, BEYAZ, 1.2)
            self.not_ = paragraf("Gerçek ekran görüntüleri. QEMU sanal telefonda, otomatik açılış testi sırasında alındı.",
                                 24, 560, 400, SIS, 1.5)

    def ciz(self, k, t):
        c = kaybol(t, self.sure - 1.0, 0.9)
        giris_ = belir(t, 0.2, 1.8)
        if DIKEY:
            koy(k, self.kicker, 540, 225, belir(t, 0.5, 1.2) * c, "orta")
            koy(k, self.bas, 540, 270, belir(t, 0.8, 1.4) * c, "orta")
            x, y = 540, 460 + 36 * (1 - giris_) - 12 * (t / self.sure)
            koy(k, self.golge, x, y - 55, 0.9 * giris_ * c, "orta")
        else:
            # Sol: başlık
            koy(k, self.kicker, 230, 330, belir(t, 0.6, 1.2) * c)
            koy(k, self.bas, 230, 372, belir(t, 0.9, 1.4) * c)
            koy(k, self.not_, 230, 600, belir(t, 1.6, 1.4) * c)
            # Sağ: telefon (2.39:1 sinema bantları içinde, alt yazı dahil görünür)
            x, y = 1290, 174 + 34 * (1 - giris_) - 10 * (t / self.sure)
            koy(k, self.golge, x, y - 55, 0.9 * giris_ * c, "orta")
        tel = self.govde.copy()
        i = min(int(max(t - 1.6, 0) // self.her), len(self.goruntuler) - 1)
        ic = max(t - 1.6, 0) - i * self.her
        ekr, alt = self.goruntuler[i]
        ox, oy = round(16 * S), round(22 * S)
        tel.alpha_composite(ekr, (ox, oy))
        if i > 0 and ic < 0.9:                     # önceki ekrandan geçiş
            once = self.goruntuler[i - 1][0].copy()
            once.putalpha(once.getchannel("A").point(lambda v, f=1 - yumusak(ic / 0.9): int(v * f)))
            tel.alpha_composite(once, (ox, oy))
        # Işık süpürmesi her ekranda bir kez geçer
        sx = round((ic / self.her) * 1.6 * tel.width - self.isik.width)
        if -self.isik.width < sx < tel.width:
            katman = Image.new("RGBA", tel.size, (0, 0, 0, 0))
            katman.alpha_composite(self.isik, (sx, -round(60 * S)) if sx >= 0 else (0, -round(60 * S)),
                                   (0, 0) if sx >= 0 else (-sx, 0))
            m = Image.new("L", tel.size, 0)
            m.paste(self.ekran_maske, (ox, oy))
            katman.putalpha(ImageChops.multiply(katman.getchannel("A"), m))
            tel.alpha_composite(katman)
        koy(k, tel, x, y, giris_ * c, "orta")
        a = belir(ic, 0.3, 0.8) * kaybol(ic, self.her - 0.7, 0.6) if i < len(self.goruntuler) - 1 \
            else belir(ic, 0.3, 0.8)
        alt_y = y + (1055 if DIKEY else 684)
        koy(k, alt, x, alt_y, a * giris_ * c, "orta")
        # Küçük sayfa göstergesi
        n = len(self.goruntuler)
        if n > 1:
            nokta_y = alt_y + (44 if DIKEY else 36)
            toplam_g = 24 + (n - 1) * 6 + (n - 1) * 12
            nx = x - toplam_g / 2
            for j in range(n):
                sp = self.nokta_aktif if j == i else self.nokta_pasif
                koy(k, sp, nx, nokta_y, giris_ * c)
                nx += (24 if j == i else 6) + 12
        if DIKEY:
            koy(k, self.not_, 540, 1610, belir(t, 1.5, 1.4) * c, "orta")


class Katmanlar(Sahne):
    """Nasıl kurulu: üç satır, tek tek."""
    sure = 11.0
    arka = "karanlik"
    SATIRLAR = [
        ("TEMEL", "Pardus 25", "Sistem paketleri doğrudan resmî Pardus deposundan."),
        ("ÜSTÜNDE", "Pardus Mobil", "Telefon arayüzü, Türkçe ayarlar, güvenlik ve kendi uygulamalarımız."),
        ("ALTINDA", "Telefonun çekirdeği", "Snapdragon 845: OnePlus 6, 6T ve Poco F1 için hazır."),
    ]

    def hazirla(self):
        if DIKEY:
            self.baslik = yazi("MİMARİ", 24, 600, CAM, aralik=0.34)
            self.ogeler = [(yazi(e, 22, 600, CAM, aralik=0.3),
                            yazi(b, 54, 300, BEYAZ),
                            paragraf(a, 30, 790, 400, SOLUK, 1.42))
                           for e, b, a in self.SATIRLAR]
            self.cizgi = kutu(2, 1020, 1, PETROL)
        else:
            self.baslik = None
            self.ogeler = [(yazi(e, 20, 600, CAM, aralik=0.3), yazi(b, 52, 300, BEYAZ), yazi(a, 26, 400, SOLUK))
                           for e, b, a in self.SATIRLAR]
            self.cizgi = kutu(1, 520, 0, PETROL)

    def ciz(self, k, t):
        c = kaybol(t, self.sure - 1.1, 1.0)
        e = yumusak((t - 0.3) / 2.5)
        if DIKEY:
            koy(k, self.baslik, 120, 330, belir(t, 0.3, 1.1) * c)
            if e > 0:
                h = max(2, round(self.cizgi.height * e))
                koy(k, self.cizgi.crop((0, 0, self.cizgi.width, h)), 120, 420, c)
            for i, (et, ba, ac) in enumerate(self.ogeler):
                a = belir(t, 0.9 + i * 1.7, 1.4) * c
                y = 435 + i * 355
                koy(k, et, 160, y, a)
                koy(k, ba, 160, y + 36, a)
                koy(k, ac, 160, y + 116, a)
        else:
            if e > 0:
                h = max(2, round(self.cizgi.height * e))
                koy(k, self.cizgi.crop((0, 0, self.cizgi.width, h)), 470, 280, c)
            for i, (et, ba, ac) in enumerate(self.ogeler):
                a = belir(t, 0.9 + i * 1.7, 1.4) * c
                y = 300 + i * 175
                koy(k, et, 440, y + 18, a, "sag")
                koy(k, ba, 520, y - 4, a)
                koy(k, ac, 522, y + 72, a)


class Sayilar(Sahne):
    """Tek akşamın sayıları; sayaçlar."""
    sure = 11.0
    arka = "duvar"
    kayma = (-0.1, 0.12)

    def hazirla(self):
        kayit = kayit_sayisi()
        self.degerler = [("~", int(YAPIM_SAAT), "", "saat", "ilk satırdan test edilmiş imaja"),
                         ("", paket_sayisi(), "", "paket", "Pardus Mobil'e özgü")]
        if kayit:
            self.degerler.insert(1, ("", kayit, "", "kayıt", "git geçmişinde"))
        self.degerler.append(("", 200, "+", "otomatik denetim", "her değişiklikte"))
        self.ust = yazi("TEK AKŞAMDA", 26 if DIKEY else 22, 600, CAM, aralik=0.34 if DIKEY else 0.32)
        if DIKEY:
            self.etiketler = [(yazi(b, 32, 500, BEYAZ), paragraf(a, 24, 380, 400, SOLUK, 1.35, "orta"))
                              for _, _, _, b, a in self.degerler]
        else:
            self.etiketler = [(yazi(b, 30, 500, BEYAZ), yazi(a, 22, 400, SOLUK)) for _, _, _, b, a in self.degerler]
        self._rakam = {}

    def rakam(self, metin):
        if metin not in self._rakam:
            self._rakam[metin] = yazi(metin, 128 if DIKEY else 132, 200, BEYAZ)
        return self._rakam[metin]

    def ciz(self, k, t):
        c = kaybol(t, self.sure - 1.2, 1.1)
        n = len(self.degerler)
        if DIKEY:
            koy(k, self.ust, 540, 380, belir(t, 0.4, 1.2) * c, "orta")
            for i, (on, deger, son, _, _) in enumerate(self.degerler):
                if n == 4:
                    x = 305 if i % 2 == 0 else 775
                    y = 560 if i < 2 else 1040
                else:
                    x = 540
                    y = 480 + i * 360
                a = belir(t, 1.0 + i * 0.5, 1.1) * c
                sayac = deger * yumusak((t - 1.0 - i * 0.5) / 2.2)
                koy(k, self.rakam(f"{on}{round(sayac)}{son}"), x, y, a, "orta")
                et, ac = self.etiketler[i]
                koy(k, et, x, y + 180, a, "orta")
                koy(k, ac, x, y + 232, a * 0.9, "orta")
        else:
            koy(k, self.ust, 960, 300, belir(t, 0.4, 1.2) * c, "orta")
            for i, (on, deger, son, _, _) in enumerate(self.degerler):
                x = 960 + (i - (n - 1) / 2) * 400
                a = belir(t, 1.0 + i * 0.5, 1.1) * c
                sayac = deger * yumusak((t - 1.0 - i * 0.5) / 2.2)
                koy(k, self.rakam(f"{on}{round(sayac)}{son}"), x, 390, a, "orta")
                et, ac = self.etiketler[i]
                koy(k, et, x, 590, a, "orta")
                koy(k, ac, x, 640, a * 0.9, "orta")


class Ilkeler(Sahne):
    """Kısa vuruşlar: her biri tek başına ekranda."""
    VURUSLAR = [
        ("GÜVENLİK", "Gelen bağlantılara varsayılan olarak kapalı."),
        ("GÜNCELLEME", "Pardus güvenlik güncellemeleri kendiliğinden."),
        ("YAZILIM", "Kendi uygulamalarımız: Rust ve GTK4."),
        ("ÖZGÜRLÜK", "Kaynak kodu açık. GPL-3.0."),
    ]
    her = 2.9

    def hazirla(self):
        vuruslar = list(self.VURUSLAR)
        if QEMU_GECTI:
            vuruslar = [("TEST", "Her imaj sanal telefonda açılıp sınanıyor.")] + vuruslar
        self.sure = self.her * len(vuruslar) + 0.6
        if DIKEY:
            self.cizgi = kutu(64, 2, 1, PETROL)
            self.ogeler = [(yazi(e, 26, 600, CAM, aralik=0.34),
                            paragraf(s, 58, 860, 300, BEYAZ, 1.25, "orta"))
                           for e, s in vuruslar]
        else:
            self.cizgi = None
            self.ogeler = [(yazi(e, 22, 600, CAM, aralik=0.32), yazi(s, 60, 300, BEYAZ)) for e, s in vuruslar]

    def ciz(self, k, t):
        i = min(int(t // self.her), len(self.ogeler) - 1)
        ic = t - i * self.her
        a = belir(ic, 0.15, 0.7) * kaybol(ic, self.her - 0.7, 0.6)
        e, s = self.ogeler[i]
        if DIKEY:
            koy(k, e, 540, 800, a, "orta")
            koy(k, self.cizgi, 540, 855, a, "orta")
            koy(k, s, 540, 895 - 10 * yumusak(ic / self.her), a, "orta")
        else:
            koy(k, e, 960, 438, a, "orta")
            koy(k, s, 960, 488 - 6 * yumusak(ic / self.her), a, "orta")


class Kapanis(Sahne):
    sure = 10.0
    arka = "duvar"
    kayma = (0.0, 0.0)

    def hazirla(self):
        dip = ("Pardus 25 tabanlı bağımsız özgür yazılım projesi (GPL-3.0) · "
               "TÜBİTAK ULAKBİM'in resmî ürünü değildir")
        if DIKEY:
            self.logo = logo(1.05)
            self.ad = yazi("PARDUS MOBİL", 76, 300, BEYAZ, aralik=0.14)
            self.slogan = yazi("Pardus'u cebe taşıyoruz.", 40, 400, BUZ, aralik=0.02)
            self.dipnot = paragraf(dip, 22, 820, 400, SIS, 1.45, "orta")
        else:
            self.logo = logo(0.75)
            self.ad = yazi("PARDUS MOBİL", 84, 300, BEYAZ, aralik=0.16)
            self.slogan = yazi("Pardus'u cebe taşıyoruz.", 40, 400, BUZ, aralik=0.02)
            self.dipnot = yazi(dip, 18, 400, SIS)

    def ciz(self, k, t):
        c = kaybol(t, self.sure - 1.8, 1.7)
        if DIKEY:
            koy(k, self.logo, 540, 560, belir(t, 0.4, 1.8) * c, "orta")
            koy(k, self.ad, 540, 845, belir(t, 1.2, 1.8) * c, "orta")
            koy(k, self.slogan, 540, 965, belir(t, 2.4, 1.6) * c, "orta")
            koy(k, self.dipnot, 540, 1480, belir(t, 3.4, 1.6) * c, "orta")
        else:
            koy(k, self.logo, 960, 300, belir(t, 0.4, 1.8) * c, "orta")
            koy(k, self.ad, 960, 500, belir(t, 1.2, 1.8) * c, "orta")
            koy(k, self.slogan, 960, 630, belir(t, 2.4, 1.6) * c, "orta")
            koy(k, self.dipnot, 960, 820, belir(t, 3.4, 1.6) * c, "orta")


def sahneler():
    liste = [SogukAcilis(), Baslik()]
    if EKRANLAR:
        liste.append(Telefon())
    liste += [Katmanlar(), Sayilar(), Ilkeler(), Kapanis()]
    for s in liste:
        s.hazirla()
    return liste


# ---------------------------------------------------------------- kare üretimi
LISTE = None


def kare(tg):
    bas = 0.0
    sahne, t = LISTE[-1], LISTE[-1].sure
    for s in LISTE:
        if tg < bas + s.sure:
            sahne, t = s, tg - bas
            break
        bas += s.sure
    ilerleme = t / sahne.sure
    if sahne.arka == "duvar":
        k = DUVAR.kare(ilerleme, sahne.kayma)
    elif sahne.arka == "bulanik":
        k = DUVAR_BULANIK.kare(ilerleme, sahne.kayma)
    else:
        k = KARANLIK.kare(ilerleme * 0.5)
    # Sahne başında ve sonunda siyahtan gelip siyaha gider (arka plan dahil)
    perde = min(yumusak(t / 0.9), yumusak((sahne.sure - t) / 0.9))
    if isinstance(sahne, SogukAcilis):
        perde = min(1.0, perde) * 0.55
    sahne.ciz(k, t)
    if perde < 0.999:
        k = Image.blend(SIYAH, k, perde)
    k = ImageChops.multiply(k, VINYET)
    art, eks = GRENLER[int(tg * FPS) % len(GRENLER)]
    k = ImageChops.subtract(ImageChops.add(k, art), eks)
    if BANT > 0:
        d = ImageDraw.Draw(k)
        d.rectangle([0, 0, W, BANT], fill=(0, 0, 0))
        d.rectangle([0, H - BANT, W, H], fill=(0, 0, 0))
    return k


def kare_bayt(i):
    return kare(i / FPS).tobytes()


# ---------------------------------------------------------------- müzik
def muzik(yol, sure, hz=44100):
    """Derin, yavaş bir film altyapısı: akor yüzeyi + alt bas + yumuşak nabız."""
    akorlar = [  # Dm9 - Bbmaj7 - F/A - C
        [73.42, 146.83, 220.00, 261.63, 329.63],
        [58.27, 116.54, 174.61, 220.00, 293.66],
        [55.00, 110.00, 174.61, 261.63, 349.23],
        [65.41, 130.81, 196.00, 246.94, 293.66],
    ]
    n = int(sure * hz)
    tampon = [0.0] * n
    parca = sure / len(akorlar)
    ortu = 3.5
    for ai, akor in enumerate(akorlar):
        bas = max(0.0, ai * parca - ortu / 2)
        son = min(sure, (ai + 1) * parca + ortu / 2)
        i0, i1 = int(bas * hz), int(son * hz)
        for fi, f in enumerate(akor):
            for ayar in ((-0.7, 0.7) if fi else (0.0,)):
                w = 2 * math.pi * (f + ayar * (1 + fi * .3)) / hz
                gen = 0.22 if fi == 0 else 0.085 / (1 + fi * .2)
                for i in range(i0, i1):
                    tt = (i - i0) / hz
                    zarf = min(1.0, tt / ortu, (son - bas - tt) / ortu)
                    zarf = 0.5 - 0.5 * math.cos(math.pi * max(zarf, 0.0))
                    tampon[i] += gen * zarf * math.sin(w * (i - i0) + fi)
    # Nabız: filmin ortasında yavaşça giren, 64 vuruş/dk'lık yumuşak alt vuruş
    aralik = 60 / 64
    nb, ns = sure * 0.30, sure * 0.86
    t0 = nb
    while t0 < ns:
        guc = 0.55 * yumusak((t0 - nb) / 8) * yumusak((ns - t0) / 4)
        for i in range(int(t0 * hz), min(n, int((t0 + 0.45) * hz))):
            tt = i / hz - t0
            frekans = 52 + 30 * math.exp(-tt * 18)
            tampon[i] += guc * math.exp(-tt * 7.5) * math.sin(2 * math.pi * frekans * tt)
        t0 += aralik
    tepe = max(abs(v) for v in tampon) or 1.0
    olcek = 0.34 * 32767 / tepe
    sol = array.array("h", bytes(2 * n))
    for i in range(n):
        tt = i / hz
        g = min(1.0, tt / 3.0, (sure - tt) / 4.0)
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
    global LISTE
    p = argparse.ArgumentParser()
    p.add_argument("--dikey", action="store_true", help="9:16 dikey kurgu (1080x1920, Reels/Shorts)")
    p.add_argument("--onizleme", help="virgülle saniyeler; PNG kare üretir")
    p.add_argument("--ffmpeg", default="ffmpeg")
    p.add_argument("--preset", default="faster",
                   help="x264 ön ayarı (kalite CRF 19 ile sabit; yavaş ön ayar yalnızca dosyayı küçültür)")
    p.add_argument("--sessiz", action="store_true", help="fon müziği ekleme")
    p.add_argument("--muzik", help="hazır WAV dosyası (varsa yeniden sentezlemez)")
    p.add_argument("--is-parcacigi", type=int, default=max(1, (os.cpu_count() or 2) - 1))
    p.add_argument("--cikti", help="çıktı MP4 yolu")
    a = p.parse_args()

    boyut_ayarla(a.dikey)
    if not a.cikti:
        ad = "pardusm-tanitim-dikey.mp4" if a.dikey else "pardusm-tanitim-4k.mp4"
        a.cikti = os.path.join(KOK, "cikti", ad)

    random.seed(25)
    hazirla_ortak()
    LISTE = sahneler()
    toplam = sum(s.sure for s in LISTE)
    os.makedirs(os.path.dirname(a.cikti), exist_ok=True)

    if a.onizleme:
        onek = "onizleme-dikey" if a.dikey else "onizleme"
        boy = (1080, 1920) if a.dikey else (1920, 1080)
        for sn in a.onizleme.split(","):
            yol = os.path.join(os.path.dirname(a.cikti), f"{onek}-{float(sn):05.1f}.png")
            im = kare(float(sn))
            if im.size != boy:
                im = im.resize(boy, Image.LANCZOS)
            im.save(yol)
            print(yol)
        print(f"Toplam süre: {toplam:.1f} sn, sahneler: "
              + ", ".join(f"{type(s).__name__} {s.sure:.1f}" for s in LISTE))
        return

    girdiler = ["-f", "rawvideo", "-pix_fmt", "rgb24", "-s", f"{W}x{H}", "-r", str(FPS), "-i", "-"]
    ses = []
    if not a.sessiz:
        wav = a.muzik or (os.path.splitext(a.cikti)[0] + ".wav")
        if not (a.muzik and os.path.exists(wav)):
            print("Müzik sentezleniyor…", flush=True)
            muzik(wav, toplam)
        girdiler += ["-i", wav]
        ses = ["-c:a", "aac", "-b:a", "192k", "-shortest"]
    komut = [a.ffmpeg, "-y", "-loglevel", "error", *girdiler,
             "-vf", "scale=out_color_matrix=bt709:out_range=tv,format=yuv420p",
             "-c:v", "libx264", "-preset", a.preset, "-crf", "19", "-tune", "film",
             "-profile:v", "high",
             "-colorspace", "bt709", "-color_primaries", "bt709", "-color_trc", "bt709",
             *ses, "-movflags", "+faststart", a.cikti]
    surec = subprocess.Popen(komut, stdin=subprocess.PIPE)
    adet = int(round(toplam * FPS))
    parti = 4 * a.is_parcacigi
    # fork: işçiler hazırlanmış sahneleri ve arka planları devralır
    with multiprocessing.get_context("fork").Pool(a.is_parcacigi) as havuz:
        for bas in range(0, adet, parti):
            for bayt in havuz.map(kare_bayt, range(bas, min(adet, bas + parti))):
                surec.stdin.write(bayt)
            if bas % (FPS * 5) < parti:
                print(f"kare {bas}/{adet} (%{100 * bas // adet})", flush=True)
    surec.stdin.close()
    kod = surec.wait()
    if kod != 0:
        sys.exit(f"ffmpeg hata kodu {kod}")
    print(f"Hazır: {a.cikti}  ({toplam:.1f} sn, {W}x{H}, {FPS} fps)")


if __name__ == "__main__":
    main()
