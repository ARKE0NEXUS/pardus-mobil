#!/usr/bin/python3
"""Droidian Halium yığınının bağımlılık kapanışını hesaplar.

Verilen başlangıç paketlerinden Depends/Pre-Depends ağacını dolaşır; Pardus'ta
bulunan paketlerde durur (onlar Pardus'tan gelir), sadece Droidian'da olanları
listeler. Çıktı dis-paket-al.sh liste biçimindedir (ör. config/halium/miatoll.conf).

Sürüm farkındadır: Droidian aynı paketin birden çok sürümünü yayımlar ve en
yenileri bazen Debian testing'e göre derlenir (ör. libhybris 0.0.5.53+droidian1
"libc6 (>> 2.42)" ister, Pardus 25'te glibc 2.41 var). Sürüm kısıtı Pardus'la ya
da seçilen öteki Droidian sürümleriyle karşılanamayan sürüm elenir ve bir alt
sürüme inilir; seçim sabitlenene kadar tekrarlanır. Seçilen sürüm --conf
çıktısında 7. sütundur (dis-paket-al.sh tam o sürümü alır).

Kullanım:
  ./scripts/halium-kapanis.py [--conf] [--zorunlu=ad,ad] <paket> ...
  --zorunlu: Pardus'ta olsa da Droidian'dan alınacak paketler (ör. ofono: Halium
  Sailfish ofono'sunu ister; Debian ofono'su modemmanager ile çakışır)
  ./scripts/halium-kapanis.py --conf adaptation-hybris-api33-phone \\
      adaptation-hybris-phosh adaptation-android-generic > config/halium/<cihaz>.conf
"""
import collections
import gzip
import os
import re
import sys
import urllib.request

VERI = os.environ.get("PARDUSM_VERI", "/srv/pardusm")
DROIDIAN = "https://production.repo.droidian.org"
DAL = "trixie"
# Droidian deposu imza anahtarı: 2026-12-15 GitHub + InRelease ile doğrulandı,
# 2027-01-06'da sona eriyor (docs/KADEME4-HALIUM.md).  Ortam değişkeniyle değiştirilebilir.
DROIDIAN_PARMAK = os.environ.get("DROIDIAN_PARMAK", "B03DFCE15F8CCC2B3F4B65945E775B2A27AB0C94")


# --- Debian sürüm karşılaştırması (dpkg algoritması) ---------------------------
def _sira(c):
    if c == "~":
        return -1
    if c.isdigit():
        return 0
    if c.isalpha():
        return ord(c)
    return ord(c) + 256


def _parca_karsilastir(a, b):
    while a or b:
        a_s = re.match(r"^[^\d]*", a).group(0)
        b_s = re.match(r"^[^\d]*", b).group(0)
        for i in range(max(len(a_s), len(b_s))):
            ca = _sira(a_s[i]) if i < len(a_s) else 0
            cb = _sira(b_s[i]) if i < len(b_s) else 0
            if ca != cb:
                return -1 if ca < cb else 1
        a, b = a[len(a_s):], b[len(b_s):]
        a_d = re.match(r"^\d*", a).group(0)
        b_d = re.match(r"^\d*", b).group(0)
        if int(a_d or 0) != int(b_d or 0):
            return -1 if int(a_d or 0) < int(b_d or 0) else 1
        a, b = a[len(a_d):], b[len(b_d):]
    return 0


def surum_karsilastir(a, b):
    def bol(v):
        donem, _, kalan = v.partition(":") if ":" in v else ("0", "", v)
        ust, _, rev = kalan.rpartition("-") if "-" in kalan else (kalan, "", "0")
        return int(donem), ust, rev
    ea, ua, ra = bol(a)
    eb, ub, rb = bol(b)
    if ea != eb:
        return -1 if ea < eb else 1
    return _parca_karsilastir(ua, ub) or _parca_karsilastir(ra, rb)


def karsilar(surum, islec, hedef):
    k = surum_karsilastir(surum, hedef)
    return {"<<": k < 0, "<=": k <= 0, "=": k == 0, ">=": k >= 0, ">>": k > 0,
            "<": k <= 0, ">": k >= 0}[islec]


# --- dizinler -------------------------------------------------------------------
def paketleri_oku(veri):
    """{ad: [kayıt, ...] (sürüme göre azalan)}; sanal paketler "@ad" anahtarıyla."""
    metin = gzip.decompress(veri).decode("utf-8", "replace")
    paketler = collections.defaultdict(list)
    for blok in metin.split("\n\n"):
        alan, son = {}, None
        for satir in blok.splitlines():
            if satir.startswith((" ", "\t")) and son:
                alan[son] += " " + satir.strip()
            elif ":" in satir:
                anahtar, deger = satir.split(":", 1)
                alan[anahtar] = deger.strip()
                son = anahtar
        if "Package" not in alan:
            continue
        paketler[alan["Package"]].append(alan)
        for sanal in alan.get("Provides", "").split(","):
            sanal = sanal.strip().split(" ")[0]
            if sanal:
                paketler["@" + sanal].append(alan)
    import functools
    for liste in paketler.values():
        liste.sort(key=functools.cmp_to_key(lambda x, y: surum_karsilastir(y["Version"], x["Version"])))
    return paketler


def pardus_indeksi():
    paketler = collections.defaultdict(list)
    dizin = os.path.join(VERI, "indeks")
    for ad in sorted(os.listdir(dizin)):
        if ad.endswith(".gz") and not ad.startswith("pardusm"):
            with open(os.path.join(dizin, ad), "rb") as dosya:
                for k, v in paketler_oku_guvenli(dosya.read()).items():
                    paketler[k].extend(v)
    return paketler


def paketler_oku_guvenli(veri):
    try:
        return paketleri_oku(veri)
    except (OSError, EOFError):
        return {}


def bagimlilik_gruplari(alan):
    """[[(ad, işleç|None, sürüm|None), ...], ...]  (grup içi seçenekler "|")"""
    gruplar = []
    for grup in (alan.get("Pre-Depends", "") + "," + alan.get("Depends", "")).split(","):
        grup = re.sub(r"\[[^]]*\]", "", grup).strip()
        if not grup:
            continue
        secenekler = []
        for s in grup.split("|"):
            m = re.match(r"\s*([^\s(]+)\s*(?:\(\s*(<<|<=|=|>=|>>|<|>)\s*([^)\s]+)\s*\))?", s)
            if m:
                secenekler.append((m.group(1).split(":")[0], m.group(2), m.group(3)))
        if secenekler:
            gruplar.append(secenekler)
    return gruplar


# --- kapanış --------------------------------------------------------------------
def kapanis(baslangic, pardus, droid, zorunlu=()):
    # Zorunlu paketler Pardus dizininden çıkarılır: hep Droidian sürümü seçilir
    pardus = {k: v for k, v in pardus.items() if k not in zorunlu}
    yasak = collections.defaultdict(set)      # ad -> elenen sürümler

    def droid_adaylari(ad):
        return [k for k in droid.get(ad, []) if k["Version"] not in yasak[ad]]

    def secilen(ad):
        adaylar = droid_adaylari(ad)
        return adaylar[0] if adaylar else None

    def pardus_karsilar(ad, islec, surum):
        kayitlar = pardus.get(ad, []) + pardus.get("@" + ad, [])
        if not kayitlar:
            return None
        if islec is None:
            return True
        return any(karsilar(k["Version"], islec, surum) for k in pardus.get(ad, []))

    for _ in range(200):
        kuyruk = collections.deque(baslangic)
        gorulen, gerekli, eksik = set(), {}, set()
        degisti = False
        while kuyruk:
            ad = kuyruk.popleft()
            if ad in gorulen:
                continue
            gorulen.add(ad)
            if ad in pardus and ad not in droid:
                continue
            if ad not in droid and "@" + ad in pardus:
                continue
            alan = secilen(ad)
            if alan is None:
                saglayan = droid.get("@" + ad, [])
                if saglayan:
                    kuyruk.append(saglayan[0]["Package"])
                elif ad in pardus or "@" + ad in pardus:
                    continue
                else:
                    eksik.add(ad)
                continue
            if ad in pardus and not droid_adaylari(ad):
                continue
            gerekli[ad] = alan["Version"]
            for grup in bagimlilik_gruplari(alan):
                tamam = None
                for (hedef, islec, surum) in grup:
                    if hedef in droid and hedef not in pardus:
                        h = secilen(hedef)
                        if h is not None and (islec is None or karsilar(h["Version"], islec, surum)):
                            tamam = hedef
                            break
                    elif pardus_karsilar(hedef, islec, surum):
                        tamam = "__pardus__"   # Pardus'tan gelir; ağaçta ilerlenmez
                        break
                    elif hedef in droid:
                        h = secilen(hedef)
                        if h is not None and (islec is None or karsilar(h["Version"], islec, surum)):
                            tamam = hedef
                            break
                    elif islec is None and "@" + hedef in droid:
                        # Sanal paket (Provides): elenmemiş bir sağlayıcı yeterli
                        saglayici = next((k["Package"] for k in droid["@" + hedef]
                                          if secilen(k["Package"]) is not None), None)
                        if saglayici:
                            tamam = saglayici
                            break
                if tamam is None:
                    # Bu sürümün bir bağımlılığı karşılanamıyor: sürümü ele, baştan
                    yasak[ad].add(alan["Version"])
                    if os.environ.get("KAPANIS_TANI"):
                        print(f"ELENDİ {ad} {alan['Version']}: {grup}", file=sys.stderr)
                    degisti = True
                    break
                if tamam != "__pardus__":
                    kuyruk.append(tamam)
            if degisti:
                break
        if not degisti:
            return gerekli, eksik
    raise RuntimeError("sürüm seçimi sabitlenmedi")


def main(argumanlar):
    conf = "--conf" in argumanlar
    baslangic = [a for a in argumanlar if not a.startswith("--")]
    if not baslangic:
        print(__doc__, file=sys.stderr)
        return 2
    pardus = pardus_indeksi()
    url = f"{DROIDIAN}/dists/{DAL}/main/binary-arm64/Packages.gz"
    with urllib.request.urlopen(url, timeout=120) as yanit:
        droid = paketleri_oku(yanit.read())
    zorunlu = {z for a in argumanlar if a.startswith("--zorunlu=") for z in a.split("=", 1)[1].split(",") if z}
    gerekli, eksik = kapanis(baslangic, pardus, droid, zorunlu)
    if conf:
        print("# Droidian Halium yığını (scripts/halium-kapanis.py ile üretildi; 7. sütun: seçilen sürüm)")
        print(f"# Başlangıç: {' '.join(baslangic)}")
        print("# Droidian imza anahtarı 2026-12-15 doğrulandı; 2027-01-06'da sona eriyor (docs/KADEME4-HALIUM.md).")
        for paket in sorted(gerekli):
            print(f"droidian {DROIDIAN} {DAL} main {DROIDIAN_PARMAK} {paket} {gerekli[paket]}")
    else:
        print(f"Droidian'dan alınması gereken {len(gerekli)} paket:")
        for paket in sorted(gerekli):
            print(f"  {paket} {gerekli[paket]}")
    if eksik:
        print(f"Hiçbir depoda bulunamayan: {' '.join(sorted(eksik))}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
