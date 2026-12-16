#!/usr/bin/env python3
"""Pardus Mobil cihaz tanımı (cihaz.yaml) doğrulayıcısı ve dosya üreticisi (CK1.03/CK1.04).

Dış Python bağımlılığı (PyYAML/jsonschema) gerektirmez; yalnızca standart kütüphane
kullanır. Böylece Pardus 25 chroot'unda, CI'da ve geliştirici ortamında internetsiz çalışır.

Kullanım:
  ./scripts/cihaz-uret.py --dogrula <cihaz.yaml ...>
  ./scripts/cihaz-uret.py --dogrula-hepsi
  ./scripts/cihaz-uret.py --uret-conf <cihaz.yaml>
  ./scripts/cihaz-uret.py --uret-boot-tablo <cihaz.yaml>
  ./scripts/cihaz-uret.py --uret-phoc <cihaz.yaml>
  ./scripts/cihaz-uret.py --uret-ozet <cihaz.yaml ...>
"""

import glob
import json
import os
import re
import sys

KOK = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
VARSAYILAN_SEMA = os.path.join(KOK, "docs", "sema", "cihaz.schema.json")


def _yorum_sil(satir):
    tirnak = None
    kacis = False
    for i, ch in enumerate(satir):
        if kacis:
            kacis = False
            continue
        if ch == "\\" and tirnak == '"':
            kacis = True
            continue
        if ch in ('"', "'"):
            if tirnak is None:
                tirnak = ch
            elif tirnak == ch:
                tirnak = None
        elif ch == "#" and tirnak is None:
            if i == 0 or satir[i - 1].isspace():
                return satir[:i].rstrip()
    return satir.rstrip()


def _bol_ust_duzey(metin, ayirac=","):
    parcalar = []
    bas = 0
    derinlik = 0
    tirnak = None
    kacis = False
    for i, ch in enumerate(metin):
        if kacis:
            kacis = False
            continue
        if ch == "\\" and tirnak == '"':
            kacis = True
            continue
        if ch in ('"', "'"):
            if tirnak is None:
                tirnak = ch
            elif tirnak == ch:
                tirnak = None
        elif tirnak is None:
            if ch in "[{":
                derinlik += 1
            elif ch in "]}":
                derinlik -= 1
            elif ch == ayirac and derinlik == 0:
                parcalar.append(metin[bas:i].strip())
                bas = i + 1
    kalan = metin[bas:].strip()
    if kalan:
        parcalar.append(kalan)
    return parcalar


def _anahtar_deger_ayir(metin):
    tirnak = None
    derinlik = 0
    for i, ch in enumerate(metin):
        if ch in ('"', "'"):
            if tirnak is None:
                tirnak = ch
            elif tirnak == ch:
                tirnak = None
        elif tirnak is None:
            if ch in "[{":
                derinlik += 1
            elif ch in "]}":
                derinlik -= 1
            elif ch == ":" and derinlik == 0:
                if i + 1 == len(metin) or metin[i + 1].isspace():
                    return metin[:i].strip(), metin[i + 1:].strip()
    raise ValueError(f"Beklenen 'anahtar: değer' biçimi yok: {metin!r}")


def _skaler_coz(metin):
    m = metin.strip()
    if m == "":
        return ""
    if m.startswith("[") and m.endswith("]"):
        ic = m[1:-1].strip()
        return [] if not ic else [_skaler_coz(p) for p in _bol_ust_duzey(ic)]
    if m.startswith("{") and m.endswith("}"):
        ic = m[1:-1].strip()
        sonuc = {}
        if not ic:
            return sonuc
        for p in _bol_ust_duzey(ic):
            k, v = _anahtar_deger_ayir(p)
            sonuc[_skaler_coz(k)] = _skaler_coz(v)
        return sonuc
    if (m.startswith('"') and m.endswith('"')) or (m.startswith("'") and m.endswith("'")):
        if m[0] == '"':
            return json.loads(m)
        return m[1:-1].replace("''", "'")
    if m in ("null", "Null", "NULL", "~"):
        return None
    if m in ("true", "True", "TRUE"):
        return True
    if m in ("false", "False", "FALSE"):
        return False
    if re.fullmatch(r"0x[0-9a-fA-F]+", m):
        return int(m, 16)
    if re.fullmatch(r"-?[0-9]+", m):
        return int(m)
    if re.fullmatch(r"-?[0-9]+\.[0-9]+", m):
        return float(m)
    return m


def yaml_coz(metin):
    """DR5.1 uyumlu YAML alt kümesini Python sözlük/listesine çevirir."""
    satirlar = []
    for no, ham in enumerate(metin.splitlines(), 1):
        if "\t" in ham:
            raise ValueError(f"Satır {no}: YAML girintisinde sekme (tab) kullanılamaz")
        temiz = _yorum_sil(ham)
        if not temiz.strip():
            continue
        girinti = len(temiz) - len(temiz.lstrip(" "))
        satirlar.append((no, girinti, temiz.lstrip(" ")))

    def blok_coz(idx, taban_girinti):
        if idx >= len(satirlar):
            return None, idx
        _, g0, ic0 = satirlar[idx]
        if g0 < taban_girinti:
            return None, idx
        if ic0.startswith("- ") or ic0 == "-":
            liste = []
            while idx < len(satirlar):
                no, g, ic = satirlar[idx]
                if g < g0:
                    break
                if g > g0:
                    raise ValueError(f"Satır {no}: beklenmeyen girinti")
                if not (ic.startswith("- ") or ic == "-"):
                    break
                kalan = ic[2:].strip() if ic.startswith("- ") else ""
                idx += 1
                if not kalan:
                    deger, idx = blok_coz(idx, g + 1)
                    liste.append(deger)
                elif ":" in kalan and not kalan.startswith(("{", "[", '"', "'")):
                    k, v = _anahtar_deger_ayir(kalan)
                    oge = {}
                    if v == "":
                        alt, idx = blok_coz(idx, g + 3)
                        oge[k] = alt
                    else:
                        oge[k] = _skaler_coz(v)
                    while idx < len(satirlar) and satirlar[idx][1] > g:
                        no2, g2, ic2 = satirlar[idx]
                        k2, v2 = _anahtar_deger_ayir(ic2)
                        idx += 1
                        if v2 == "":
                            alt2, idx = blok_coz(idx, g2 + 1)
                            oge[k2] = alt2
                        else:
                            oge[k2] = _skaler_coz(v2)
                    liste.append(oge)
                else:
                    liste.append(_skaler_coz(kalan))
            return liste, idx

        sozluk = {}
        while idx < len(satirlar):
            no, g, ic = satirlar[idx]
            if g < g0:
                break
            if g > g0:
                raise ValueError(f"Satır {no}: beklenmeyen girinti")
            if ic.startswith("- "):
                break
            k, v = _anahtar_deger_ayir(ic)
            idx += 1
            if v == "":
                if idx < len(satirlar) and satirlar[idx][1] > g:
                    alt, idx = blok_coz(idx, g + 1)
                    sozluk[k] = alt
                else:
                    sozluk[k] = None
            else:
                sozluk[k] = _skaler_coz(v)
        return sozluk, idx

    sonuc, son = blok_coz(0, 0)
    if son != len(satirlar):
        raise ValueError(f"Satır {satirlar[son][0]}: ayrıştırılamayan içerik")
    if not isinstance(sonuc, dict):
        raise ValueError("Kök nesne bir eşleme (object) olmalı")
    return sonuc


def _tur_uygun_mu(deger, tur):
    if isinstance(tur, list):
        return any(_tur_uygun_mu(deger, t) for t in tur)
    if tur == "null":
        return deger is None
    if tur == "boolean":
        return isinstance(deger, bool)
    if tur == "integer":
        return isinstance(deger, int) and not isinstance(deger, bool)
    if tur == "number":
        return isinstance(deger, (int, float)) and not isinstance(deger, bool)
    if tur == "string":
        return isinstance(deger, str)
    if tur == "array":
        return isinstance(deger, list)
    if tur == "object":
        return isinstance(deger, dict)
    return True


def semaya_gore_dogrula(veri, sema, yol="$"):
    hatalar = []
    if "type" in sema and not _tur_uygun_mu(veri, sema["type"]):
        hatalar.append(f"{yol}: beklenen tür {sema['type']}, bulunan {type(veri).__name__}")
        return hatalar
    if "const" in sema and veri != sema["const"]:
        hatalar.append(f"{yol}: değer {sema['const']!r} olmalı (bulunan: {veri!r})")
    if "enum" in sema and veri not in sema["enum"]:
        hatalar.append(f"{yol}: izinli değerler {sema['enum']}, bulunan {veri!r}")
    if isinstance(veri, str):
        if "minLength" in sema and len(veri) < sema["minLength"]:
            hatalar.append(f"{yol}: boş olamaz")
        if "pattern" in sema and not re.search(sema["pattern"], veri):
            hatalar.append(f"{yol}: desenle uyuşmuyor ({sema['pattern']}): {veri!r}")
    if isinstance(veri, (int, float)) and not isinstance(veri, bool):
        if "minimum" in sema and veri < sema["minimum"]:
            hatalar.append(f"{yol}: en az {sema['minimum']} olmalı (bulunan: {veri})")
        if "maximum" in sema and veri > sema["maximum"]:
            hatalar.append(f"{yol}: en çok {sema['maximum']} olmalı (bulunan: {veri})")
    if isinstance(veri, list):
        if "minItems" in sema and len(veri) < sema["minItems"]:
            hatalar.append(f"{yol}: en az {sema['minItems']} öğe içermeli")
        if "maxItems" in sema and len(veri) > sema["maxItems"]:
            hatalar.append(f"{yol}: en çok {sema['maxItems']} öğe içermeli")
        if "items" in sema:
            for i, oge in enumerate(veri):
                hatalar.extend(semaya_gore_dogrula(oge, sema["items"], f"{yol}[{i}]"))
    if isinstance(veri, dict):
        for z in sema.get("required", []):
            if z not in veri:
                hatalar.append(f"{yol}: zorunlu alan eksik: '{z}'")
        oz = sema.get("properties", {})
        for k, v in veri.items():
            if k in oz:
                hatalar.extend(semaya_gore_dogrula(v, oz[k], f"{yol}.{k}"))
    return hatalar


def oku_ve_dogrula(yol, sema):
    with open(yol, encoding="utf-8") as f:
        veri = yaml_coz(f.read())
    hatalar = semaya_gore_dogrula(veri, sema)
    # Ek iş kuralları: android-bootimg için ofsetler ve en az bir model
    if veri.get("acilis", {}).get("bicim") == "android-bootimg":
        acilis = veri["acilis"]
        for k in ("sayfa", "taban", "cekirdek_ofset", "ramdisk_ofset", "ikincil_ofset", "etiket_ofset"):
            if k not in acilis:
                hatalar.append(f"$.acilis: android-bootimg için '{k}' zorunlu")
        if not veri.get("modeller"):
            hatalar.append("$.modeller: android-bootimg için en az 1 model tanımlı olmalı")
    return veri, hatalar


def uret_conf(veri):
    satirlar = [
        f"# {veri['kimlik']}/cihaz.yaml üzerinden üretildi (CK1.04)",
        f'CIHAZ_ADI="{veri["ad"]}"',
    ]
    if veri["mimari"] != "arm64":
        satirlar.append(f'MIMARI="{veri["mimari"]}"')
    satirlar.append(f'CIKTI_TURU="{veri["cikti_turu"]}"')
    satirlar.append(f'CIHAZ_PAKETLERI="{veri["cihaz_paketi"]}"')
    if veri["cikti_turu"] == "android":
        satirlar.append('ANDROID_MODELLER=""')
    else:
        satirlar.append(f'CEKIRDEK_KOMUT="{veri["acilis"]["cmdline"]}"')
    return "\n".join(satirlar) + "\n"


def uret_boot_tablo(veri):
    acilis = veri["acilis"]
    if acilis.get("bicim") != "android-bootimg":
        raise ValueError(f"{veri['kimlik']}: android-bootimg değil ({acilis.get('bicim')})")
    satirlar = [
        f"# Pardus Mobil - {veri['ad']} model tablosu (cihaz.yaml üzerinden üretildi)",
        "# kısa-ad            device-tree uyumlu adı     DTB (linux-image-<sürüm> altında)         ek çekirdek parametresi",
    ]
    for m in veri["modeller"]:
        satirlar.append(f"{m['kisa_ad']:<20} {m['uyumlu']:<26} {m['dtb']:<41} {m['ek_cmdline']}")
    satirlar.append("")
    satirlar.append(
        f"#@ --base {hex(acilis['taban'])} --kernel_offset {hex(acilis['cekirdek_ofset'])} "
        f"--ramdisk_offset {hex(acilis['ramdisk_ofset'])} --second_offset {hex(acilis['ikincil_ofset'])} "
        f"--tags_offset {hex(acilis['etiket_ofset'])} --pagesize {acilis['sayfa']}"
    )
    return "\n".join(satirlar) + "\n"


def uret_phoc(veri):
    ekran = veri["ekran"]
    w, h = ekran["cozunurluk"]
    olcek = ekran["olcek"]
    olcek_str = str(int(olcek)) if float(olcek).is_integer() else str(olcek)
    return (
        f"# {veri['kimlik']}/cihaz.yaml üzerinden üretildi (CK1.04)\n"
        "[core]\n"
        "xwayland = false\n\n"
        "[output:*]\n"
        f"mode = {w}x{h}\n"
        f"scale = {olcek_str}\n"
    )


def uret_ozet(veriler):
    satirlar = [
        "| Kimlik | Ad | Mimari | Çıktı | Destek | Çekirdek | Bilinen sorunlar |",
        "|---|---|---|---|---|---|---|",
    ]
    for v in veriler:
        sorun = "; ".join(v.get("bilinen_sorunlar", [])) or "yok"
        satirlar.append(
            f"| `{v['kimlik']}` | {v['ad']} | `{v['mimari']}` | `{v['cikti_turu']}` | "
            f"{v['destek']} | `{v['cekirdek']['paket']}` | {sorun} |"
        )
    return "\n".join(satirlar) + "\n"


def main(argv):
    if len(argv) < 2:
        print(__doc__.strip(), file=sys.stderr)
        return 2
    with open(VARSAYILAN_SEMA, encoding="utf-8") as f:
        sema = json.load(f)

    komut = argv[1]
    if komut == "--dogrula-hepsi":
        dosyalar = sorted(glob.glob(os.path.join(KOK, "cihazlar", "*", "cihaz.yaml")))
        if not dosyalar:
            print("HATA: cihazlar/*/cihaz.yaml bulunamadı", file=sys.stderr)
            return 1
        hata_var = False
        for d in dosyalar:
            try:
                _, hatalar = oku_ve_dogrula(d, sema)
            except Exception as e:
                print(f"KALDI {d}: {e}", file=sys.stderr)
                hata_var = True
                continue
            if hatalar:
                print(f"KALDI {d}:", file=sys.stderr)
                for h in hatalar:
                    print(f"  - {h}", file=sys.stderr)
                hata_var = True
            else:
                print(f"GEÇTİ {os.path.relpath(d, KOK)}")
        return 1 if hata_var else 0

    if komut == "--dogrula":
        if len(argv) < 3:
            print("Kullanım: --dogrula <cihaz.yaml ...>", file=sys.stderr)
            return 2
        hata_var = False
        for d in argv[2:]:
            try:
                _, hatalar = oku_ve_dogrula(d, sema)
            except Exception as e:
                print(f"KALDI {d}: {e}", file=sys.stderr)
                hata_var = True
                continue
            if hatalar:
                for h in hatalar:
                    print(f"KALDI {d}: {h}", file=sys.stderr)
                hata_var = True
            else:
                print(f"GEÇTİ {d}")
        return 1 if hata_var else 0

    if komut in ("--uret-conf", "--uret-boot-tablo", "--uret-phoc"):
        if len(argv) != 3:
            print(f"Kullanım: {komut} <cihaz.yaml>", file=sys.stderr)
            return 2
        veri, hatalar = oku_ve_dogrula(argv[2], sema)
        if hatalar:
            for h in hatalar:
                print(f"HATA: {h}", file=sys.stderr)
            return 1
        if komut == "--uret-conf":
            sys.stdout.write(uret_conf(veri))
        elif komut == "--uret-boot-tablo":
            sys.stdout.write(uret_boot_tablo(veri))
        else:
            sys.stdout.write(uret_phoc(veri))
        return 0

    if komut == "--uret-ozet":
        dosyalar = argv[2:] or sorted(glob.glob(os.path.join(KOK, "cihazlar", "*", "cihaz.yaml")))
        veriler = []
        for d in dosyalar:
            veri, hatalar = oku_ve_dogrula(d, sema)
            if hatalar:
                for h in hatalar:
                    print(f"HATA {d}: {h}", file=sys.stderr)
                return 1
            veriler.append(veri)
        sys.stdout.write(uret_ozet(veriler))
        return 0

    print(f"Bilinmeyen komut: {komut}", file=sys.stderr)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv))
