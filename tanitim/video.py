#!/usr/bin/env python3
"""Pardus Mobil sinematik tanıtım filmi: yatay 4K (3840x2160) ve dikey (1080x1920), 30 fps.

Pardus 25'in kendi renkleri (duvar kâğıdı paleti), yatayda 2.39:1 sinema
bantları, dikeyde tam ekran 9:16 kurgu, anamorfik ışık parlaması, yüzen ışık
zerrecikleri, film greni, vinyet, yavaş kamera hareketleri.
Fon müziği saf Python ile Hicaz/Nihavend makamında (ney, ud/kanun arpeji,
yaylı taban, bendir nabzı ve stereo salon yankısı) sentezlenir.

Kullanım:
  python3 tanitim/video.py                       -> tanitim/cikti/pardusm-tanitim-4k.mp4
  python3 tanitim/video.py --dikey               -> tanitim/cikti/pardusm-tanitim-dikey.mp4
  python3 tanitim/video.py --onizleme 3,12,25    -> verilen saniyelerden PNG kareler
  python3 tanitim/video.py --sadece-muzik out.wav
  python3 tanitim/video.py --sessiz --preset faster

Girdiler:
  tanitim/ekranlar/NN_Altyazı.png  gerçek QEMU ekranları (scripts/qemu-ekran.sh).
      Yoksa telefon sahnesi atlanır ve QEMU testi "geçti" diye anılmaz:
      film yalnızca gerçekleşmiş olanı anlatır.
  Pardus 25 duvar kâğıdı: /usr/share/backgrounds/pardus25-0_default-dark.svg
      (pardus-wallpaper-25-0) ya da PARDUSM_DUVAR=<svg|png>; rsvg-convert ile
      çizilir. Bulunamazsa aynı paletten bir degrade kullanılır.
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
ALTIN = (212, 178, 118)     # ince sıcak vurgu (Anadolu/kehribar tonu)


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


def daire(cap, renk):
    return boyali(sekil(cap, cap, lambda d, pw, ph, s: d.ellipse([0, 0, pw - 1, ph - 1], fill=255)), renk)


def parlak_nokta(cap, renk, guc=210):
    """Yumuşak optik bokeh / ışık zerreciği."""
    boy = max(8, round(cap * S))
    m = Image.new("L", (boy, boy), 0)
    p = m.load()
    r = boy / 2.0
    for y in range(boy):
        for x in range(boy):
            d = math.hypot(x - r + 0.5, y - r + 0.5) / r
            if d < 1.0:
                p[x, y] = int(guc * ((1.0 - d * d) ** 2.2))
    return boyali(m, renk)


def anamorfik_isima(w, h, renk=CAM, guc=135):
    """Sinema merceğinden sızan ince yatay ışık parlaması."""
    pw, ph = max(32, round(w * S)), max(16, round(h * S))
    kw, kh = min(pw, 240), min(ph, 64)
    m = Image.new("L", (kw, kh), 0)
    p = m.load()
    for y in range(kh):
        vy = (y / (kh - 1) - 0.5) * 2.0
        ey = math.exp(-(vy * vy) * 9.0)
        for x in range(kw):
            vx = (x / (kw - 1) - 0.5) * 2.0
            ex = math.exp(-(vx * vx) * 4.5)
            # Merkezde daha parlak ince çekirdek çizgisi
            cekirdek = math.exp(-(vy * vy) * 48.0) * math.exp(-(vx * vx) * 2.8)
            p[x, y] = min(255, int(guc * (0.55 * ex * ey + 0.75 * cekirdek)))
    m = m.resize((pw, ph), Image.BICUBIC)
    return boyali(m, renk)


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


def koy_ekle(kare, sp, x, y, alfa=1.0, hiza="orta"):
    """Işık parlamasını ekrana yumuşak toplama (screen/add benzeri) ile bindirir."""
    if alfa <= 0.004:
        return
    px, py = round(x * S), round(y * S)
    if hiza == "orta":
        px -= sp.width // 2
        py -= sp.height // 2
    elif hiza == "sag":
        px -= sp.width
    x0, y0 = max(0, px), max(0, py)
    x1, y1 = min(W, px + sp.width), min(H, py + sp.height)
    if x1 <= x0 or y1 <= y0:
        return
    parca = sp.crop((x0 - px, y0 - py, x1 - px, y1 - py))
    a = parca.getchannel("A")
    if alfa < 0.996:
        a = a.point(lambda v, f=alfa: int(v * f))
    rgb = ImageChops.multiply(parca.convert("RGB"), Image.merge("RGB", [a, a, a]))
    bolge = kare.crop((x0, y0, x1, y1))
    kare.paste(ImageChops.add(bolge, rgb), (x0, y0))


def yumusak(x):
    x = min(max(x, 0.0), 1.0)
    return x * x * (3 - 2 * x)          # smoothstep


def suzul(x):
    """Sinematik yavaşlama (ease-out quart): hızlıca girip ipek gibi yerine oturur."""
    x = min(max(x, 0.0), 1.0)
    return 1.0 - (1.0 - x) ** 4


def belir(t, t0, sure=1.2):
    return yumusak((t - t0) / sure)


def kaybol(t, t1, sure=1.0):
    return 1.0 - yumusak((t - t1) / sure)


def giris_suz(t, t0, sure=1.3, kayma=26):
    """Hem saydamlık hem zarif yukarı kayma döndürür."""
    e = suzul((t - t0) / sure)
    return belir(t, t0, sure * 0.85), (1.0 - e) * kayma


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
        olcu = ["-h", str(gh)] if DIKEY else ["-w", str(gw), "-h", str(gh), "--keep-aspect-ratio"]
        subprocess.run(["rsvg-convert", *olcu, "-o", png, aday], check=True)
        aday = png
    im = Image.open(aday).convert("RGB")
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
        o = 1.0 + 0.065 * ilerleme
        cw, ch = self.taban.width / 1.12 / o, self.taban.height / 1.12 / o
        cx = self.taban.width / 2 + kayma[0] * (self.taban.width - cw) / 2
        cy = self.taban.height / 2 + kayma[1] * (self.taban.height - ch) / 2
        kutu_ = (cx - cw / 2, cy - ch / 2, cx + cw / 2, cy + ch / 2)
        return self.taban.resize((W, H), Image.BILINEAR, box=kutu_)


def hazirla_ortak():
    global DUVAR, DUVAR_BULANIK, KARANLIK, VINYET, GRENLER, SIYAH
    global ISIMA_GENIS, ISIMA_ALTIN, ZERRELER, ZERRE_SPRITE
    gw, gh = round(W * 1.12), round(H * 1.12)
    duvar = duvar_kagidi()
    if duvar is None:
        print("Uyarı: Pardus 25 duvar kâğıdı bulunamadı, paletten degrade kullanılıyor", file=sys.stderr)
        duvar = degrade(gw, gh)
    DUVAR = Katman(ImageEnhance.Brightness(duvar).enhance(0.92))
    DUVAR_BULANIK = Katman(ImageEnhance.Brightness(duvar.filter(ImageFilter.GaussianBlur(28))).enhance(0.62))
    KARANLIK = Katman(degrade(gw, gh))
    SIYAH = Image.new("RGB", (W, H), (3, 7, 8))
    # Vinyet: köşeler %36 kararır
    kw, kh = (108, 192) if DIKEY else (192, 108)
    v = Image.new("L", (kw, kh))
    p = v.load()
    for y in range(kh):
        for x in range(kw):
            r = math.hypot((x / kw - .5) / .62, (y / kh - .5) / .62)
            p[x, y] = int(255 * (1 - 0.36 * min(1.0, max(0.0, r - .34) / .66) ** 1.6))
    v = v.resize((W, H), Image.BICUBIC)
    VINYET = Image.merge("RGB", [v, v, v])
    # Film greni: 6 değişik kare, dönüşümlü
    GRENLER = []
    bol = 10 if DIKEY else 9
    for _ in range(6):
        g = Image.effect_noise((W // 2, H // 2), 34).resize((W, H), Image.BICUBIC)
        art = g.point(lambda q, b=bol: max(q - 128, 0) // b)
        eks = g.point(lambda q, b=bol: max(128 - q, 0) // b)
        GRENLER.append((Image.merge("RGB", [art] * 3), Image.merge("RGB", [eks] * 3)))
    # Anamorfik mercek ışıması ve yüzen atmosfer zerrecikleri
    if DIKEY:
        ISIMA_GENIS = anamorfik_isima(980, 150, CAM, 130)
        ISIMA_ALTIN = anamorfik_isima(680, 110, ALTIN, 75)
    else:
        ISIMA_GENIS = anamorfik_isima(1480, 160, CAM, 135)
        ISIMA_ALTIN = anamorfik_isima(960, 110, ALTIN, 75)
    ZERRE_SPRITE = [
        parlak_nokta(14, BUZ, 95),
        parlak_nokta(22, CAM, 72),
        parlak_nokta(34, PETROL, 55),
        parlak_nokta(16, ALTIN, 62),
    ]
    rng = random.Random(2525)
    tw_d, th_d = (1080, 1920) if DIKEY else (1920, 1080)
    ZERRELER = []
    for _ in range(20):
        ZERRELER.append((
            rng.uniform(0.06, 0.94) * tw_d,    # başlangıç x
            rng.uniform(0.12, 0.92) * th_d,    # başlangıç y
            rng.uniform(6.0, 18.0),            # yukarı süzülme hızı (birim/sn)
            rng.uniform(6.0, 20.0),            # yatay salınım genliği
            rng.uniform(0.25, 0.65),           # salınım frekansı
            rng.uniform(0.0, 6.28),            # faz
            rng.randrange(len(ZERRE_SPRITE)),  # sprite seçimi
            rng.uniform(0.35, 0.85),           # temel parlaklık
        ))


def zerrecik_ciz(k, tg, guc=1.0):
    """Arka planda süzülen çok hafif optik toz zerrecikleri."""
    if guc <= 0.02:
        return
    tw_d, th_d = (1080, 1920) if DIKEY else (1920, 1080)
    ust_s, alt_s = (120, 1800) if DIKEY else (140, 940)
    aralik = alt_s - ust_s
    for x0, y0, vy, ax, fx, faz, si, parlak in ZERRELER:
        y = ust_s + ((y0 - ust_s - vy * tg) % aralik)
        x = x0 + ax * math.sin(tg * fx + faz)
        kenar = min((y - ust_s) / 110.0, (alt_s - y) / 110.0, 1.0)
        nefes = 0.65 + 0.35 * math.sin(tg * 0.9 + faz * 1.7)
        a = parlak * max(0.0, kenar) * nefes * guc
        if a > 0.03 and 20 < x < tw_d - 20:
            koy_ekle(k, ZERRE_SPRITE[si], x, y, a, "orta")


# ---------------------------------------------------------------- içerik
EKRANLAR = sorted(glob.glob(os.path.join(KOK, "ekranlar", "*.png")))
QEMU_GECTI = len(EKRANLAR) > 0


def kayit_sayisi():
    try:
        return int(subprocess.run(["git", "-C", PROJE, "rev-list", "--count", "HEAD"],
                                  capture_output=True, text=True, check=True).stdout.strip())
    except (OSError, subprocess.CalledProcessError, ValueError):
        return 0


def gun_sayisi():
    """Git geçmişinde commit bulunan farklı gün sayısı (gerçekleşen çalışma süresi)."""
    try:
        cikti = subprocess.run(["git", "-C", PROJE, "log", "--format=%ad", "--date=short"],
                               capture_output=True, text=True, check=True).stdout
        return len(set(cikti.split()))
    except (OSError, subprocess.CalledProcessError):
        return 0


def paket_sayisi():
    return (len(glob.glob(os.path.join(PROJE, "paketler", "*", "DEBIAN", "control")))
            + len(glob.glob(os.path.join(PROJE, "uygulamalar", "*", "Cargo.toml")))
            + len(glob.glob(os.path.join(PROJE, "uygulamalar", "*", "CMakeLists.txt"))))


class Sahne:
    sure = 8.0
    arka = "karanlik"        # karanlik | duvar | bulanik
    kayma = (0.0, 0.0)
    zerre = 0.75

    def hazirla(self):
        pass

    def ciz(self, k, t):
        pass


class SogukAcilis(Sahne):
    """Siyah, ince bir ışık çizgisi, tek cümle ve anamorfik nefes."""
    sure = 7.0
    zerre = 0.45

    def hazirla(self):
        if DIKEY:
            self.cizgi = kutu(460, 2, 1, CAM)
            self.parilti = kutu(140, 2, 1, BUZ)
            self.soz = yazi("Bir akşam. Bir fikir.", 44, 300, BUZ, aralik=0.07)
            self.soz2 = yazi("Pardus'u cebe taşımak.", 54, 500, BEYAZ, aralik=0.02)
        else:
            self.cizgi = kutu(620, 2, 1, CAM)
            self.parilti = kutu(180, 2, 1, BUZ)
            self.soz = yazi("Bir akşam. Bir fikir.", 46, 300, BUZ, aralik=0.07)
            self.soz2 = yazi("Pardus'u cebe taşımak.", 64, 500, BEYAZ, aralik=0.02)

    def ciz(self, k, t):
        c = kaybol(t, self.sure - 1.2, 1.1)
        cx, cy = (540, 960) if DIKEY else (960, 538)
        e = suzul((t - 0.5) / 2.2)
        # İnce anamorfik ışık nefesi
        koy_ekle(k, ISIMA_GENIS, cx, cy, 0.55 * belir(t, 0.4, 2.0) * c, "orta")
        if e > 0:
            w = max(2, round(self.cizgi.width * e))
            koy(k, self.cizgi.crop(((self.cizgi.width - w) // 2, 0, (self.cizgi.width + w) // 2, self.cizgi.height)),
                cx, cy, c, "orta")
            wp = max(2, round(self.parilti.width * e))
            koy(k, self.parilti.crop(((self.parilti.width - wp) // 2, 0, (self.parilti.width + wp) // 2, self.parilti.height)),
                cx, cy, 0.85 * c, "orta")
        a1, dy1 = giris_suz(t, 1.1, 1.3, 18)
        koy(k, self.soz, cx, cy - 84 + dy1, a1 * kaybol(t, 3.55, 0.75) * c, "orta")
        a2, dy2 = giris_suz(t, 3.95, 1.3, 22)
        koy(k, self.soz2, cx, cy - 92 + dy2, a2 * c, "orta")


class Baslik(Sahne):
    sure = 9.0
    arka = "duvar"
    kayma = (0.15, -0.1)
    zerre = 0.85

    def hazirla(self):
        if DIKEY:
            self.logo = logo(1.18)
            self.ad = yazi("PARDUS MOBİL", 78, 300, BEYAZ, aralik=0.14)
            self.cizgi = kutu(160, 2, 1, CAM)
            self.alt = paragraf("Pardus 25 tabanlı, telefonlar için özgür işletim sistemi",
                                36, 620, 400, BUZ, 1.45, "orta")
            self.etiket = yazi("ÖZGÜR YAZILIM · ARM64", 20, 600, ALTIN, aralik=0.34)
        else:
            self.logo = logo(0.92)
            self.ad = yazi("PARDUS MOBİL", 110, 300, BEYAZ, aralik=0.16)
            self.cizgi = kutu(220, 2, 1, CAM)
            self.alt = yazi("Pardus 25 tabanlı, telefonlar için özgür işletim sistemi", 34, 400, BUZ, aralik=0.02)
            self.etiket = yazi("ÖZGÜR YAZILIM · ARM64", 19, 600, ALTIN, aralik=0.34)

    def ciz(self, k, t):
        c = kaybol(t, self.sure - 1.3, 1.2)
        a_logo, dy_logo = giris_suz(t, 0.45, 1.8, 30)
        a_ad, dy_ad = giris_suz(t, 1.45, 1.8, 22)
        a_alt, dy_alt = giris_suz(t, 2.75, 1.5, 18)
        e_cz = suzul((t - 2.0) / 1.4)
        if DIKEY:
            koy_ekle(k, ISIMA_GENIS, 540, 890, 0.65 * a_ad * c, "orta")
            koy_ekle(k, ISIMA_ALTIN, 540, 670, 0.35 * a_logo * c, "orta")
            koy(k, self.logo, 540, 545 + dy_logo, a_logo * c, "orta")
            koy(k, self.ad, 540, 865 + dy_ad, a_ad * c, "orta")
            if e_cz > 0:
                w = max(2, round(self.cizgi.width * e_cz))
                koy(k, self.cizgi.crop(((self.cizgi.width - w) // 2, 0, (self.cizgi.width + w) // 2, self.cizgi.height)),
                    540, 982, c, "orta")
            koy(k, self.alt, 540, 1025 + dy_alt, a_alt * c, "orta")
            koy(k, self.etiket, 540, 1185, belir(t, 3.6, 1.3) * c, "orta")
        else:
            koy_ekle(k, ISIMA_GENIS, 960, 555, 0.62 * a_ad * c, "orta")
            koy_ekle(k, ISIMA_ALTIN, 960, 340, 0.32 * a_logo * c, "orta")
            koy(k, self.logo, 960, 232 + dy_logo, a_logo * c, "orta")
            koy(k, self.ad, 960, 488 + dy_ad, a_ad * c, "orta")
            if e_cz > 0:
                w = max(2, round(self.cizgi.width * e_cz))
                koy(k, self.cizgi.crop(((self.cizgi.width - w) // 2, 0, (self.cizgi.width + w) // 2, self.cizgi.height)),
                    960, 622, c, "orta")
            koy(k, self.alt, 960, 650 + dy_alt, a_alt * c, "orta")
            koy(k, self.etiket, 960, 730, belir(t, 3.6, 1.3) * c, "orta")


class Telefon(Sahne):
    """Gerçek ekran görüntüleri tek bir telefonda, sırayla."""
    arka = "bulanik"
    kayma = (-0.2, 0.1)
    zerre = 0.6

    def hazirla(self):
        self.ekranlar = EKRANLAR[:4]
        self.her = 5.2
        self.sure = 1.6 + self.her * len(self.ekranlar) + 0.8
        tw, th = (490, 980) if DIKEY else (310, 620)     # ekran (tasarım birimi)
        cerceve_r = 56 if DIKEY else 48
        ekran_r = 42 if DIKEY else 34
        # İnce metalik çerçeve + ahize çizgisi + iç gölge
        govde = kutu(tw + 28, th + 40, cerceve_r, (6, 13, 14))
        dis = kutu(tw + 32, th + 44, cerceve_r + 2, (74, 144, 154))
        dis.alpha_composite(govde, (round(2 * S), round(2 * S)))
        ahize = kutu(tw * 0.22, 4, 2, (36, 68, 73))
        dis.alpha_composite(ahize, (round((dis.width - ahize.width) / 2), round(10 * S)))
        self.govde = dis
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
        gw, gh = tw + 200, th + 210
        g = Image.new("L", (round(gw * S), round(gh * S)), 0)
        ImageDraw.Draw(g).rounded_rectangle([round(85 * S), round(85 * S), round((gw - 85) * S), round((gh - 85) * S)],
                                            round((cerceve_r + 10) * S), fill=165)
        self.golge = boyali(g.filter(ImageFilter.GaussianBlur(round(40 * S))), (0, 0, 0))
        # Cam üzerinde ışık süpürmesi
        b = Image.new("L", (round((220 if DIKEY else 180) * S), round((th + 240) * S)), 0)
        bd = ImageDraw.Draw(b)
        for i in range(b.width):
            bd.line([(i, 0), (i, b.height)], fill=int(36 * math.sin(math.pi * i / b.width) ** 2))
        self.isik = boyali(b.rotate(-18, expand=True, resample=Image.BICUBIC), BEYAZ)
        # Ekran göstergesi noktaları (aktif çubuk içinde dolum göstergesi)
        self.nokta_zemin = kutu(30, 6, 3, (30, 66, 72))
        self.nokta_aktif = kutu(30, 6, 3, CAM)
        self.nokta_pasif = kutu(6, 6, 3, PETROL)
        self.cizgi_sol = kutu(56, 2, 1, ALTIN)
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
        giris_ = suzul((t - 0.15) / 1.9)
        yuzme = math.sin(t * 0.85) * 5.0
        if DIKEY:
            ak, dyk = giris_suz(t, 0.4, 1.2, 18)
            ab, dyb = giris_suz(t, 0.7, 1.4, 20)
            koy(k, self.kicker, 540, 222 + dyk, ak * c, "orta")
            koy(k, self.bas, 540, 268 + dyb, ab * c, "orta")
            x, y = 540, 458 + 44 * (1 - giris_) + yuzme
            koy_ekle(k, ISIMA_GENIS, x, y + 510, 0.35 * giris_ * c, "orta")
            koy(k, self.golge, x, y - 55, 0.92 * giris_ * c, "orta")
        else:
            ak, dyk = giris_suz(t, 0.5, 1.2, 18)
            ab, dyb = giris_suz(t, 0.8, 1.4, 22)
            an, dyn = giris_suz(t, 1.4, 1.4, 18)
            koy(k, self.kicker, 230, 316 + dyk, ak * c)
            koy(k, self.bas, 230, 358 + dyb, ab * c)
            koy(k, self.cizgi_sol, 230, 565, belir(t, 1.2, 1.1) * c)
            koy(k, self.not_, 230, 594 + dyn, an * c)
            x, y = 1290, 174 + 42 * (1 - giris_) + yuzme
            koy_ekle(k, ISIMA_GENIS, x, y + 330, 0.35 * giris_ * c, "orta")
            koy(k, self.golge, x, y - 55, 0.92 * giris_ * c, "orta")
        tel = self.govde.copy()
        i = min(int(max(t - 1.6, 0) // self.her), len(self.goruntuler) - 1)
        ic = max(t - 1.6, 0) - i * self.her
        ekr, alt = self.goruntuler[i]
        ox, oy = round(16 * S), round(22 * S)
        tel.alpha_composite(ekr, (ox, oy))
        if i > 0 and ic < 0.85:                     # önceki ekrandan geçiş
            once = self.goruntuler[i - 1][0].copy()
            once.putalpha(once.getchannel("A").point(lambda v, f=1 - yumusak(ic / 0.85): int(v * f)))
            tel.alpha_composite(once, (ox, oy))
        # Camda ışık süpürmesi her ekranda bir kez geçer
        sx = round((ic / self.her) * 1.65 * tel.width - self.isik.width)
        if -self.isik.width < sx < tel.width:
            katman = Image.new("RGBA", tel.size, (0, 0, 0, 0))
            katman.alpha_composite(self.isik, (sx, -round(60 * S)) if sx >= 0 else (0, -round(60 * S)),
                                   (0, 0) if sx >= 0 else (-sx, 0))
            m = Image.new("L", tel.size, 0)
            m.paste(self.ekran_maske, (ox, oy))
            katman.putalpha(ImageChops.multiply(katman.getchannel("A"), m))
            tel.alpha_composite(katman)
        koy(k, tel, x, y, giris_ * c, "orta")
        a = belir(ic, 0.25, 0.75) * kaybol(ic, self.her - 0.65, 0.55) if i < len(self.goruntuler) - 1 \
            else belir(ic, 0.25, 0.75)
        alt_y = y + (1055 if DIKEY else 684)
        koy(k, alt, x, alt_y, a * giris_ * c, "orta")
        # Sayfa göstergesi + canlı ilerleme dolumu
        n = len(self.goruntuler)
        if n > 1:
            nokta_y = alt_y + (44 if DIKEY else 36)
            toplam_g = 30 + (n - 1) * 6 + (n - 1) * 12
            nx = x - toplam_g / 2
            dolum = min(max(ic / self.her, 0.08), 1.0)
            for j in range(n):
                if j == i:
                    koy(k, self.nokta_zemin, nx, nokta_y, giris_ * c)
                    dw = max(4, round(self.nokta_aktif.width * dolum))
                    koy(k, self.nokta_aktif.crop((0, 0, dw, self.nokta_aktif.height)), nx, nokta_y, giris_ * c)
                    nx += 30 + 12
                else:
                    koy(k, self.nokta_pasif, nx, nokta_y, giris_ * c)
                    nx += 6 + 12
        if DIKEY:
            koy(k, self.not_, 540, 1615, belir(t, 1.4, 1.4) * c, "orta")


class Katmanlar(Sahne):
    """Nasıl kurulu: mimari omurga ve ışık düğümleri."""
    sure = 11.0
    arka = "karanlik"
    zerre = 0.7
    SATIRLAR = [
        ("TEMEL", "Pardus 25", "Sistem paketleri doğrudan resmî Pardus 25 arm64 deposundan."),
        ("ÜSTÜNDE", "Pardus Mobil", "Phosh arayüzü, Türkçe ayarlar, güvenlik duvarı ve Rust uygulamaları."),
        ("ALTINDA", "Telefonun çekirdeği", "Snapdragon 845 imajı derleniyor; gerçek telefonda denenmedi."),
    ]

    def hazirla(self):
        self.dugum = daire(12, CAM)
        self.dugum_par = parlak_nokta(46, CAM, 130)
        if DIKEY:
            self.baslik = yazi("MİMARİ", 24, 600, CAM, aralik=0.34)
            self.ogeler = [(yazi(e, 22, 600, ALTIN if i == 1 else CAM, aralik=0.3),
                            yazi(b, 54, 300, BEYAZ),
                            paragraf(a, 30, 790, 400, SOLUK, 1.42))
                           for i, (e, b, a) in enumerate(self.SATIRLAR)]
            self.cizgi = kutu(2, 1020, 1, PETROL)
        else:
            self.baslik = yazi("MİMARİ", 21, 600, CAM, aralik=0.34)
            self.ogeler = [(yazi(e, 20, 600, ALTIN if i == 1 else CAM, aralik=0.3),
                            yazi(b, 52, 300, BEYAZ),
                            yazi(a, 26, 400, SOLUK))
                           for i, (e, b, a) in enumerate(self.SATIRLAR)]
            self.cizgi = kutu(2, 520, 1, PETROL)

    def ciz(self, k, t):
        c = kaybol(t, self.sure - 1.1, 1.0)
        e = suzul((t - 0.25) / 2.6)
        if DIKEY:
            koy(k, self.baslik, 120, 325, belir(t, 0.25, 1.1) * c)
            if e > 0:
                h = max(2, round(self.cizgi.height * e))
                koy(k, self.cizgi.crop((0, 0, self.cizgi.width, h)), 120, 415, c)
            for i, (et, ba, ac) in enumerate(self.ogeler):
                a, dy = giris_suz(t, 0.8 + i * 1.65, 1.4, 24)
                y = 435 + i * 355
                koy_ekle(k, self.dugum_par, 121, y + 18, 0.85 * a * c, "orta")
                koy(k, self.dugum, 121, y + 12, a * c, "orta")
                koy(k, et, 165, y + dy * 0.5, a * c)
                koy(k, ba, 165, y + 36 + dy, a * c)
                koy(k, ac, 165, y + 116 + dy, a * c)
        else:
            koy(k, self.baslik, 520, 218, belir(t, 0.25, 1.1) * c)
            if e > 0:
                h = max(2, round(self.cizgi.height * e))
                koy(k, self.cizgi.crop((0, 0, self.cizgi.width, h)), 470, 280, c)
            for i, (et, ba, ac) in enumerate(self.ogeler):
                a, dx = giris_suz(t, 0.8 + i * 1.65, 1.4, 26)
                y = 300 + i * 175
                koy_ekle(k, self.dugum_par, 471, y + 32, 0.85 * a * c, "orta")
                koy(k, self.dugum, 471, y + 26, a * c, "orta")
                koy(k, et, 434 - dx * 0.4, y + 18, a * c, "sag")
                koy(k, ba, 520 + dx, y - 4, a * c)
                koy(k, ac, 522 + dx, y + 72, a * c)


class Sayilar(Sahne):
    """Projenin sayıları (git geçmişinden); sayaçlar ve alt çizgiler."""
    sure = 11.0
    arka = "duvar"
    kayma = (-0.1, 0.12)
    zerre = 0.85

    def hazirla(self):
        kayit = kayit_sayisi()
        gun = gun_sayisi()
        self.degerler = [("", paket_sayisi(), "", "paket", "Pardus Mobil'e özgü")]
        if gun:
            self.degerler.insert(0, ("", gun, "", "gün", "ilk satırdan test edilmiş imaja"))
        if kayit:
            self.degerler.insert(1, ("", kayit, "", "kayıt", "git geçmişinde"))
        self.degerler.append(("", 200, "+", "otomatik denetim", "her değişiklikte"))
        self.ust = yazi("SAYILARLA", 26 if DIKEY else 22, 600, ALTIN, aralik=0.34 if DIKEY else 0.32)
        self.alt_cizgi = kutu(54, 2, 1, CAM)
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
            koy_ekle(k, ISIMA_GENIS, 540, 880, 0.45 * belir(t, 0.6, 1.8) * c, "orta")
            koy(k, self.ust, 540, 380, belir(t, 0.4, 1.2) * c, "orta")
            for i, (on, deger, son, _, _) in enumerate(self.degerler):
                if n == 4:
                    x = 305 if i % 2 == 0 else 775
                    y = 555 if i < 2 else 1045
                else:
                    x = 540
                    y = 480 + i * 360
                a, dy = giris_suz(t, 0.9 + i * 0.45, 1.2, 24)
                sayac = deger * suzul((t - 0.9 - i * 0.45) / 2.4)
                koy(k, self.rakam(f"{on}{round(sayac)}{son}"), x, y + dy, a * c, "orta")
                koy(k, self.alt_cizgi, x, y + 162 + dy * 0.5, a * 0.85 * c, "orta")
                et, ac = self.etiketler[i]
                koy(k, et, x, y + 184 + dy * 0.5, a * c, "orta")
                koy(k, ac, x, y + 236 + dy * 0.5, a * 0.9 * c, "orta")
        else:
            koy_ekle(k, ISIMA_GENIS, 960, 500, 0.48 * belir(t, 0.6, 1.8) * c, "orta")
            koy(k, self.ust, 960, 290, belir(t, 0.4, 1.2) * c, "orta")
            for i, (on, deger, son, _, _) in enumerate(self.degerler):
                x = 960 + (i - (n - 1) / 2) * 400
                a, dy = giris_suz(t, 0.9 + i * 0.45, 1.2, 26)
                sayac = deger * suzul((t - 0.9 - i * 0.45) / 2.4)
                koy(k, self.rakam(f"{on}{round(sayac)}{son}"), x, 385 + dy, a * c, "orta")
                koy(k, self.alt_cizgi, x, 562 + dy * 0.5, a * 0.85 * c, "orta")
                et, ac = self.etiketler[i]
                koy(k, et, x, 588 + dy * 0.5, a * c, "orta")
                koy(k, ac, x, 638 + dy * 0.5, a * 0.9 * c, "orta")


class Ilkeler(Sahne):
    """Kısa vuruşlar: her biri tek başına, anamorfik ışık darbesiyle."""
    VURUSLAR = [
        ("GÜVENLİK", "Gelen bağlantılara varsayılan olarak kapalı."),
        ("GÜNCELLEME", "Pardus güvenlik güncellemeleri kendiliğinden."),
        ("YAZILIM", "Kendi uygulamalarımız: Rust ve GTK4."),
        ("ÖZGÜRLÜK", "Kaynak kodu açık. GPL-3.0."),
    ]
    her = 2.9
    zerre = 0.65

    def hazirla(self):
        vuruslar = list(self.VURUSLAR)
        if QEMU_GECTI:
            vuruslar = [("TEST", "Her imaj sanal telefonda açılıp sınanıyor.")] + vuruslar
        self.sure = self.her * len(vuruslar) + 0.6
        self.cizgi = kutu(84 if DIKEY else 110, 2, 1, ALTIN)
        if DIKEY:
            self.ogeler = [(yazi(e, 26, 600, CAM, aralik=0.34),
                            paragraf(s, 58, 860, 300, BEYAZ, 1.25, "orta"))
                           for e, s in vuruslar]
        else:
            self.ogeler = [(yazi(e, 22, 600, CAM, aralik=0.32), yazi(s, 60, 300, BEYAZ)) for e, s in vuruslar]

    def ciz(self, k, t):
        i = min(int(t // self.her), len(self.ogeler) - 1)
        ic = t - i * self.her
        a = belir(ic, 0.12, 0.65) * kaybol(ic, self.her - 0.65, 0.55)
        e_cz = suzul((ic - 0.1) / 0.8)
        dy = (1.0 - suzul((ic - 0.1) / 0.9)) * 20.0
        e, s = self.ogeler[i]
        cx, cy = (540, 860) if DIKEY else (960, 490)
        koy_ekle(k, ISIMA_GENIS, cx, cy + 45, 0.42 * a, "orta")
        if DIKEY:
            koy(k, e, 540, 795 + dy * 0.5, a, "orta")
            if e_cz > 0:
                w = max(2, round(self.cizgi.width * e_cz))
                koy(k, self.cizgi.crop(((self.cizgi.width - w) // 2, 0, (self.cizgi.width + w) // 2, self.cizgi.height)),
                    540, 852, a, "orta")
            koy(k, s, 540, 892 + dy - 8 * yumusak(ic / self.her), a, "orta")
        else:
            koy(k, e, 960, 424 + dy * 0.5, a, "orta")
            if e_cz > 0:
                w = max(2, round(self.cizgi.width * e_cz))
                koy(k, self.cizgi.crop(((self.cizgi.width - w) // 2, 0, (self.cizgi.width + w) // 2, self.cizgi.height)),
                    960, 466, a, "orta")
            koy(k, s, 960, 492 + dy - 6 * yumusak(ic / self.her), a, "orta")


class Kapanis(Sahne):
    sure = 10.0
    arka = "duvar"
    kayma = (0.0, 0.0)
    zerre = 0.8

    def hazirla(self):
        dip = ("Pardus 25 tabanlı bağımsız özgür yazılım projesi (GPL-3.0) · "
               "TÜBİTAK ULAKBİM'in resmî ürünü değildir")
        if DIKEY:
            self.logo = logo(1.08)
            self.ad = yazi("PARDUS MOBİL", 76, 300, BEYAZ, aralik=0.14)
            self.cizgi = kutu(140, 2, 1, ALTIN)
            self.slogan = yazi("Pardus'u cebe taşıyoruz.", 40, 400, BUZ, aralik=0.02)
            self.dipnot = paragraf(dip, 22, 820, 400, SIS, 1.45, "orta")
        else:
            self.logo = logo(0.78)
            self.ad = yazi("PARDUS MOBİL", 84, 300, BEYAZ, aralik=0.16)
            self.cizgi = kutu(180, 2, 1, ALTIN)
            self.slogan = yazi("Pardus'u cebe taşıyoruz.", 40, 400, BUZ, aralik=0.02)
            self.dipnot = yazi(dip, 18, 400, SIS)

    def ciz(self, k, t):
        c = kaybol(t, self.sure - 1.8, 1.7)
        al, dyl = giris_suz(t, 0.35, 1.7, 26)
        aa, dya = giris_suz(t, 1.1, 1.7, 20)
        as_, dys = giris_suz(t, 2.2, 1.5, 16)
        e_cz = suzul((t - 1.8) / 1.3)
        if DIKEY:
            koy_ekle(k, ISIMA_GENIS, 540, 860, 0.62 * aa * c, "orta")
            koy_ekle(k, ISIMA_ALTIN, 540, 660, 0.36 * al * c, "orta")
            koy(k, self.logo, 540, 545 + dyl, al * c, "orta")
            koy(k, self.ad, 540, 835 + dya, aa * c, "orta")
            if e_cz > 0:
                w = max(2, round(self.cizgi.width * e_cz))
                koy(k, self.cizgi.crop(((self.cizgi.width - w) // 2, 0, (self.cizgi.width + w) // 2, self.cizgi.height)),
                    540, 945, c, "orta")
            koy(k, self.slogan, 540, 980 + dys, as_ * c, "orta")
            koy(k, self.dipnot, 540, 1480, belir(t, 3.2, 1.6) * c, "orta")
        else:
            koy_ekle(k, ISIMA_GENIS, 960, 540, 0.62 * aa * c, "orta")
            koy_ekle(k, ISIMA_ALTIN, 960, 380, 0.34 * al * c, "orta")
            koy(k, self.logo, 960, 290 + dyl, al * c, "orta")
            koy(k, self.ad, 960, 492 + dya, aa * c, "orta")
            if e_cz > 0:
                w = max(2, round(self.cizgi.width * e_cz))
                koy(k, self.cizgi.crop(((self.cizgi.width - w) // 2, 0, (self.cizgi.width + w) // 2, self.cizgi.height)),
                    960, 604, c, "orta")
            koy(k, self.slogan, 960, 634 + dys, as_ * c, "orta")
            koy(k, self.dipnot, 960, 825, belir(t, 3.2, 1.6) * c, "orta")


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
    perde = min(yumusak(t / 0.9), yumusak((sahne.sure - t) / 0.9))
    if isinstance(sahne, SogukAcilis):
        perde = min(1.0, perde) * 0.65
    zerrecik_ciz(k, tg, sahne.zerre * perde)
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
        # Sinema çerçevesinde çok ince camgöbeği kenar çizgisi
        d.line([(0, BANT), (W, BANT)], fill=(22, 50, 54), width=2)
        d.line([(0, H - BANT - 1), (W, H - BANT - 1)], fill=(22, 50, 54), width=2)
    return k


def kare_bayt(i):
    return kare(i / FPS).tobytes()


# ---------------------------------------------------------------- Türk sinematik film müziği
# Re (D) Hicaz / Anadolu sinema dizisi (Hz)
NOTALAR = {
    "D2": 73.42, "A2": 110.00, "Bb2": 116.54, "C3": 130.81,
    "D3": 146.83, "Eb3": 155.56, "F#3": 185.00, "G3": 196.00, "A3": 220.00, "Bb3": 233.08, "C4": 261.63,
    "D4": 293.66, "Eb4": 311.13, "F#4": 369.99, "G4": 392.00, "A4": 440.00, "Bb4": 466.16, "C5": 523.25,
    "D5": 587.33, "Eb5": 622.25, "F#5": 739.99, "G5": 783.99, "A5": 880.00,
}


def muzik(yol, sure, hz=44100):
    """Hicaz makamında modern Anadolu film müziği: yaylı taban + ney + ud/kanun + bendir + stereo yankı."""
    n = int(sure * hz)
    sol = [0.0] * n
    sag = [0.0] * n
    rng = random.Random(25)

    def ekle_pan(i, deger, pan):
        # pan: -1.0 (sol) .. +1.0 (sağ)
        sol[i] += deger * (0.5 - 0.35 * pan)
        sag[i] += deger * (0.5 + 0.35 * pan)

    # 1. YAYLI / TANBUR DEM TABANI (Re pedalı + Hicaz armoni döngüsü)
    # 8 bölümlü akor yürüyüşü: Dm - Eb/D - Gm/D - A(b9)/D - Dm - Bb - Gm - A/D
    akorlar = [
        [73.42, 146.83, 220.00, 293.66],          # Re dem (D5)
        [73.42, 155.56, 233.08, 311.13],          # Mi bemol/Re (Hicaz rengi)
        [73.42, 146.83, 196.00, 293.66, 369.99],  # Hicaz yükselme (F#)
        [73.42, 146.83, 220.00, 311.13, 369.99],  # Karar gerilimi
        [73.42, 146.83, 220.00, 293.66],          # Re karar
        [58.27, 116.54, 196.00, 293.66],          # Si bemol genişleme
        [73.42, 146.83, 196.00, 233.08, 392.00],  # Sol minör
        [73.42, 146.83, 220.00, 293.66],          # Sakin Re kapanış
    ]
    parca = sure / len(akorlar)
    ortu = 3.2
    for ai, akor in enumerate(akorlar):
        bas = max(0.0, ai * parca - ortu / 2)
        son = min(sure, (ai + 1) * parca + ortu / 2)
        i0, i1 = int(bas * hz), int(son * hz)
        uz = max(son - bas, 0.1)
        for fi, f in enumerate(akor):
            gen = 0.19 if fi == 0 else (0.11 if fi == 1 else 0.068 / (1 + fi * 0.25))
            # Stereo genişlik için sol ve sağda çok hafif akort farkı
            wl = 2.0 * math.pi * (f - (0.0 if fi == 0 else 0.45)) / hz
            wr = 2.0 * math.pi * (f + (0.0 if fi == 0 else 0.45)) / hz
            for i in range(i0, i1):
                tt = (i - i0) / hz
                z = min(1.0, tt / ortu, (uz - tt) / ortu)
                z = 0.5 - 0.5 * math.cos(math.pi * max(z, 0.0))
                # Sıcak yaylı tınısı (temel + yumuşak 2. ve 3. armonik)
                pl = wl * (i - i0) + fi * 0.7
                pr = wr * (i - i0) + fi * 1.1
                sl = math.sin(pl) + 0.26 * math.sin(2.0 * pl) + 0.07 * math.sin(3.0 * pl)
                sr = math.sin(pr) + 0.26 * math.sin(2.0 * pr) + 0.07 * math.sin(3.0 * pr)
                sol[i] += gen * z * sl
                sag[i] += gen * z * sr

    # 2. NEY EZGİSİ (Re Hicaz: üflemeli, hafif nefes hışırtılı, vibratolu ve çarpmalı)
    # (başlangıç_oranı, süre_sn, nota, önceki_nota_kayma, gürlük)
    olcek_z = sure / 81.1
    ney_cumleleri = [
        # Açılış ve Başlık: dingin, vakur Anadolu çağrısı
        (2.0, 2.4, "A4", "G4", 0.55),
        (4.5, 1.4, "G4", "A4", 0.52),
        (6.0, 2.2, "F#4", "G4", 0.62),
        (8.3, 1.5, "Eb4", "F#4", 0.65),
        (9.9, 3.6, "D4", "Eb4", 0.72),
        # Telefon sahnesi: sıcak, akıcı Hicaz motifleri
        (16.8, 1.6, "D4", None, 0.58),
        (18.5, 1.5, "F#4", "Eb4", 0.66),
        (20.1, 1.4, "G4", "F#4", 0.70),
        (21.6, 2.4, "A4", "G4", 0.76),
        (24.2, 1.2, "Bb4", "A4", 0.68),
        (25.5, 1.3, "A4", "Bb4", 0.64),
        (26.9, 1.6, "G4", "A4", 0.62),
        (28.6, 1.8, "F#4", "G4", 0.66),
        (30.5, 1.4, "Eb4", "F#4", 0.62),
        (32.0, 2.8, "D4", "Eb4", 0.66),
        # Mimari: dingin yükseliş
        (37.2, 1.8, "A4", "G4", 0.64),
        (39.1, 1.5, "C5", "Bb4", 0.70),
        (40.7, 1.4, "Bb4", "C5", 0.66),
        (42.2, 2.5, "A4", "G4", 0.72),
        # Sayılar ve İlkeler: yüksek oktavda gururlu, coşkulu doruk
        (46.8, 1.6, "A4", None, 0.72),
        (48.5, 1.4, "Bb4", "A4", 0.76),
        (50.0, 1.5, "C5", "Bb4", 0.82),
        (51.6, 2.8, "D5", "C5", 0.90),
        (54.8, 1.3, "Eb5", "D5", 0.85),
        (56.2, 1.4, "D5", "Eb5", 0.82),
        (57.7, 1.3, "C5", "D5", 0.78),
        (59.1, 1.5, "Bb4", "C5", 0.76),
        (60.7, 2.6, "A4", "G4", 0.82),
        (63.6, 1.3, "G4", "A4", 0.74),
        (65.0, 1.5, "F#4", "G4", 0.78),
        (66.6, 1.4, "Eb4", "F#4", 0.72),
        (68.1, 2.4, "D4", "Eb4", 0.74),
        # Kapanış: huzurlu, akılda kalan veda
        (72.0, 1.6, "A4", "G4", 0.56),
        (73.7, 1.3, "G4", "A4", 0.52),
        (75.1, 1.5, "F#4", "G4", 0.54),
        (76.7, 1.3, "Eb4", "F#4", 0.50),
        (78.1, 3.2, "D4", "Eb4", 0.58),
    ]
    nefes_filtre = 0.0
    for bas_r, uz_r, nota, onceki, gur in ney_cumleleri:
        bas = bas_r * olcek_z
        uz = uz_r * olcek_z
        if bas >= sure - 0.3:
            continue
        uz = min(uz, sure - bas)
        i0, i1 = int(bas * hz), min(n, int((bas + uz) * hz))
        f_hedef = NOTALAR[nota]
        f_bas = NOTALAR[onceki] if onceki else f_hedef * 0.985
        faz = 0.0
        for i in range(i0, i1):
            tt = (i - i0) / hz
            # Doğal nefes zarfı: yumuşak giriş, hafif nefes dalgası, yumuşak sönüm
            giris = min(1.0, tt / 0.24)
            cikis = min(1.0, (uz - tt) / 0.38)
            zarf = math.sin(0.5 * math.pi * max(giris, 0.0)) * math.sin(0.5 * math.pi * max(cikis, 0.0))
            # Portamento (ilk 0.18 sn içinde hedef perdeye süzülür) + gecikmeli vibrato
            kayma = math.exp(-tt * 16.0)
            vib_guc = min(1.0, max(0.0, (tt - 0.28) / 0.5)) * 0.0075
            f_an = (f_hedef + (f_bas - f_hedef) * kayma) * (1.0 + vib_guc * math.sin(2.0 * math.pi * 5.2 * tt))
            faz += 2.0 * math.pi * f_an / hz
            # Sıcak üflemeli tını + yumuşak nefes hışırtısı
            nefes_filtre = 0.84 * nefes_filtre + 0.16 * (rng.random() * 2.0 - 1.0)
            tini = (math.sin(faz) + 0.24 * math.sin(2.0 * faz) + 0.065 * math.sin(3.0 * faz)
                    + 0.075 * nefes_filtre)
            ekle_pan(i, 0.20 * gur * zarf * tini, -0.14)

    # 3. UD / KANUN TEZENE ARPEJİ (Hicaz dizisinde zarif mızrap dokunuşları)
    vurus = 60.0 / 76.0   # 76 BPM ağırbaşlı sinema temposu
    arpej_kaliplari = [
        ["D3", "A3", "D4", "Eb4", "F#4", "A4", "G4", "F#4"],
        ["D3", "A3", "Eb4", "G4", "A4", "Bb4", "A4", "G4"],
        ["D3", "G3", "D4", "F#4", "G4", "A4", "F#4", "Eb4"],
        ["D3", "A3", "D4", "F#4", "A4", "D5", "A4", "F#4"],
    ]
    t_arp = 7.2 * olcek_z
    adim = 0
    while t_arp < sure - 4.5:
        kalip = arpej_kaliplari[(adim // 8) % len(arpej_kaliplari)]
        nota = kalip[adim % len(kalip)]
        f = NOTALAR[nota]
        # Dinamik yay: ortada daha canlı, açılış/kapanışta fısıltı gibi
        oran = t_arp / sure
        dinamik = 0.45 + 0.55 * math.sin(math.pi * min(max((oran - 0.08) / 0.84, 0.0), 1.0))
        # Her 4. adımda hafif nefes boşluğu bırak (robotik olmasın)
        if adim % 8 != 7:
            i0 = int(t_arp * hz)
            i1 = min(n, int((t_arp + 1.35) * hz))
            w = 2.0 * math.pi * f / hz
            pan = 0.28 if (adim % 2 == 0) else -0.22
            for i in range(i0, i1):
                tt = (i - i0) / hz
                atk = min(1.0, tt / 0.008)
                # Gerçek telli sönüm: üst armonikler daha hızlı söner
                ses_t = (math.exp(-tt * 3.1) * math.sin(w * (i - i0))
                         + 0.44 * math.exp(-tt * 6.2) * math.sin(2.0 * w * (i - i0))
                         + 0.16 * math.exp(-tt * 10.5) * math.sin(3.0 * w * (i - i0)))
                ekle_pan(i, 0.095 * dinamik * atk * ses_t, pan)
        t_arp += vurus * 0.5
        adim += 1

    # 4. BENDİR / ÇERÇEVE DAVUL NABZI (Anadolu ritmi: Düm . . tek | . düm tek .)
    # Telefon sahnesinden sonra usulca girer, kapanıştan önce çekilir
    nb, ns = sure * 0.21, sure * 0.87
    t_davul = nb
    v_no = 0
    while t_davul < ns:
        guc = 0.85 * yumusak((t_davul - nb) / 7.5) * yumusak((ns - t_davul) / 5.0)
        slot = v_no % 8
        i0 = int(t_davul * hz)
        if slot in (0, 5):  # DÜM (derin, sıcak bendir gövdesi)
            v_guc = guc * (1.0 if slot == 0 else 0.65)
            i1 = min(n, int((t_davul + 0.50) * hz))
            faz = 0.0
            for i in range(i0, i1):
                tt = (i - i0) / hz
                frek = 54.0 + 44.0 * math.exp(-tt * 20.0)
                faz += 2.0 * math.pi * frek / hz
                v = v_guc * 0.30 * math.exp(-tt * 7.8) * (math.sin(faz) + 0.18 * math.sin(2.0 * faz))
                ekle_pan(i, v, 0.0)
        elif slot in (3, 6):  # TEK (yumuşak kasnak dokunuşu)
            v_guc = guc * (0.48 if slot == 3 else 0.36)
            i1 = min(n, int((t_davul + 0.16) * hz))
            for i in range(i0, i1):
                tt = (i - i0) / hz
                v = v_guc * 0.16 * (math.exp(-tt * 28.0) * math.sin(2.0 * math.pi * 225.0 * tt)
                                    + 0.35 * math.exp(-tt * 55.0) * (rng.random() * 2.0 - 1.0))
                ekle_pan(i, v, 0.25)
        t_davul += vurus * 0.5
        v_no += 1

    # 5. STEREO SALON YANKISI (çoklu gecikme ağı: kuru sesi sinema salonuna taşır)
    yanki_sol = list(sol)
    yanki_sag = list(sag)
    gecikmeler = [
        (int(0.037 * hz), 0.22, False),
        (int(0.067 * hz), 0.18, True),
        (int(0.113 * hz), 0.14, False),
        (int(0.179 * hz), 0.10, True),
        (int(0.257 * hz), 0.07, False),
    ]
    for d_ornek, kazanc, capraz in gecikmeler:
        if capraz:
            for i in range(d_ornek, n):
                yanki_sol[i] += kazanc * sag[i - d_ornek]
                yanki_sag[i] += kazanc * sol[i - d_ornek]
        else:
            for i in range(d_ornek, n):
                yanki_sol[i] += kazanc * sol[i - d_ornek]
                yanki_sag[i] += kazanc * sag[i - d_ornek]

    # Yumuşak mastering sınırlayıcı + giriş/çıkış solması
    tepe = max(max(abs(v) for v in yanki_sol), max(abs(v) for v in yanki_sag), 1e-6)
    olcek = 0.85 / tepe
    stereo = array.array("h", bytes(4 * n))
    for i in range(n):
        tt = i / hz
        g = min(1.0, tt / 2.2, (sure - tt) / 3.8)
        g = max(g, 0.0)
        vl = math.tanh(yanki_sol[i] * olcek * 1.15) * 0.82 * g
        vr = math.tanh(yanki_sag[i] * olcek * 1.15) * 0.82 * g
        stereo[2 * i] = int(max(-32767, min(32767, vl * 32767)))
        stereo[2 * i + 1] = int(max(-32767, min(32767, vr * 32767)))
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
    p.add_argument("--sadece-muzik", help="yalnızca fon müziğini verilen WAV dosyasına üret")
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

    if a.sadece_muzik:
        os.makedirs(os.path.dirname(os.path.abspath(a.sadece_muzik)), exist_ok=True)
        muzik(a.sadece_muzik, 81.1)
        print(f"Hazır: {a.sadece_muzik}")
        return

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
            print("Türk sinematik film müziği sentezleniyor…", flush=True)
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
