#!/usr/bin/python3
"""Droidian Halium yığınının bağımlılık kapanışını hesaplar.

Verilen başlangıç paketlerinden Depends/Pre-Depends ağacını dolaşır; Pardus'ta
bulunan paketlerde durur (onlar Pardus'tan gelir), sadece Droidian'da olanları
listeler. Çıktı dis-paket-al.sh liste biçimindedir (ör. config/halium/miatoll.conf).

Kullanım:
  ./scripts/halium-kapanis.py [--conf] <paket> ...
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


def paketleri_oku(veri):
    metin = gzip.decompress(veri).decode("utf-8", "replace")
    paketler = {}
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
        paketler.setdefault(alan["Package"], alan)
        for sanal in alan.get("Provides", "").split(","):
            sanal = sanal.strip().split(" ")[0]
            if sanal:
                paketler.setdefault("@" + sanal, alan)
    return paketler


def pardus_indeksi():
    paketler = {}
    dizin = os.path.join(VERI, "indeks")
    for ad in sorted(os.listdir(dizin)):
        if ad.endswith(".gz") and not ad.startswith("pardusm"):
            with open(os.path.join(dizin, ad), "rb") as dosya:
                for k, v in paketler_oku_guvenli(dosya.read()).items():
                    paketler.setdefault(k, v)
    return paketler


def paketler_oku_guvenli(veri):
    try:
        return paketleri_oku(veri)
    except (OSError, EOFError):
        return {}


def bul(ad, pardus, droid):
    for sozluk, kaynak in ((pardus, "pardus"), (droid, "droidian")):
        if ad in sozluk:
            return kaynak, sozluk[ad]
        if "@" + ad in sozluk:
            return kaynak, sozluk["@" + ad]
    return None, None


def kapanis(baslangic, pardus, droid):
    kuyruk = collections.deque(baslangic)
    gorulen, gerekli, eksik = set(), {}, set()
    while kuyruk:
        ad = kuyruk.popleft()
        if ad in gorulen:
            continue
        gorulen.add(ad)
        if ad in droid and ad not in pardus:
            kaynak, alan = "droidian", droid[ad]
        else:
            kaynak, alan = bul(ad, pardus, droid)
        if kaynak is None:
            eksik.add(ad)
            continue
        if kaynak == "pardus":
            continue
        gerekli[alan["Package"]] = alan.get("Version", "?")
        bagimliliklar = alan.get("Depends", "").split(",") + alan.get("Pre-Depends", "").split(",")
        for grup in bagimliliklar:
            grup = re.sub(r"\([^)]*\)|\[[^]]*\]|:any", "", grup).strip()
            if not grup:
                continue
            secenekler = [s.strip() for s in grup.split("|") if s.strip()]
            secilen = (next((s for s in secenekler if bul(s, pardus, droid)[0] == "pardus"), None)
                       or next((s for s in secenekler if bul(s, pardus, droid)[0]), secenekler[0]))
            kuyruk.append(secilen)
    return gerekli, eksik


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
    gerekli, eksik = kapanis(baslangic, pardus, droid)
    if conf:
        print("# Droidian Halium yığını (scripts/halium-kapanis.py ile üretildi)")
        print(f"# Başlangıç: {' '.join(baslangic)}")
        print("# Droidian imza anahtarı 2026-12-15 doğrulandı; 2027-01-06'da sona eriyor (docs/KADEME4-HALIUM.md).")
        for paket in sorted(gerekli):
            print(f"droidian {DROIDIAN} {DAL} main {DROIDIAN_PARMAK} {paket}")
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
