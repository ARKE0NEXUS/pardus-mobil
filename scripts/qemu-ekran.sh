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
# LUKS şifreli imaj (PARDUSM_SIFRELI=1): önce unl0kr ekranında disk kilidini aç
if [ "$(head -c 4 "$IMAJ")" = "LUKS" ]; then
    echo "Şifreli imaj: unl0kr disk kilidi açılıyor…"
    python3 "$KOK/scripts/qemu_qmp.py" disk-ac "$SOKET" "$QGA" "$PIN" "$ARA" \
        || { echo "HATA: disk kilidi açılamadı (ara ekranlar: $ARA)"; exit 4; }
fi
until grep -aq 'PARDUSM-DURUM' "$GUNLUK"; do
    kill -0 "$QEMU_PID" 2>/dev/null || { echo "HATA: QEMU kapandı"; tail -n 30 "$GUNLUK"; exit 1; }
    [ $(( $(date +%s) - BASLA )) -lt "$SURE" ] || { echo "HATA: zaman aşımı"; exit 1; }
    sleep 5
done
sleep 10   # Phosh başlangıç arayüzünün çizilmesi için

echo "Ekran görüntüleri (QMP klavye + canlı doğrulama):"
python3 - "$SOKET" "$IS" "$HEDEF" "$ARA" "$PIN" "$QGA" "$KULLANICI" "$KOK/scripts" <<'PY'
import os
import sys
import time

soket_yolu, is_dizini, hedef, ara, pin, qga_yolu, kullanici, betikler = sys.argv[1:9]
sys.path.insert(0, betikler)
from qemu_qmp import (  # noqa: E402
    Qga, Qmp, ekrani_kilitle, fark, kilit_durumu as _kilit_durumu, kilit_kaynakli, kullanici_komutu,
    parlaklik,
    surec_var_mi,
)


def kilit_durumu(qga):
    return _kilit_durumu(qga, kullanici)


q = Qmp(soket_yolu, is_dizini)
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

    # Kilit durumu misafirden okunabiliyorsa (kilitliyken 'yes') kesin ölçüt odur
    ilk_kilit, kilit_kaynagi = kilit_kaynakli(qga, kullanici) if ajan else (None, "-")
    if ajan and ilk_kilit != "yes":
        # Tanı: oturum D-Bus'ında kilitle ilgili kim var?
        r = qga.calistir(kullanici_komutu(
            kullanici, "busctl --user list --no-pager --no-legend") + " 2>&1 | "
            "grep -iE 'screensaver|phosh|gnome.shell|sessionmanager' | awk '{print $1, $3}'")
        for satir in (r[1].strip().splitlines() if r else []):
            print(f"    dbus: {satir}", flush=True)
        # Phosh açılış kilidinde GetActive 'false' döner (CI 49517833867); ScreenSaver
        # yoluyla kilitlenince ekran koruyucu etkin sayılır ve açılınca sıfırlanır.
        ekrani_kilitle(qga, kullanici)
        time.sleep(3)
        q.tus("shift")
        time.sleep(3)
        ikinci, kaynak2 = kilit_kaynakli(qga, kullanici)
        print(f"  ScreenSaver.Lock sonrası kilit durumu: {ikinci or 'bilinmiyor'} [{kaynak2}]",
              flush=True)
        if ikinci == "yes":
            ilk_kilit, kilit_kaynagi = ikinci, kaynak2
            im1 = q.cek()
    ipucu = ilk_kilit == "yes"
    print(f"  kilit durumu (kilit ekranında): {ilk_kilit or 'bilinmiyor'} [{kilit_kaynagi}] -> "
          + (f"kilit açılışı {kilit_kaynagi} ile doğrulanacak" if ipucu else "ekran sezgisi kullanılacak"),
          flush=True)

    # 2. Return ile PIN tuş takımını aç, PIN gir ve oturumun açılmasını bekle
    # Tuş takımı saat ekranından belirgin parlaktır (≈4.0-4.4'e karşı ≈2.3). Fark tek
    # başına güvenilmez: CI 49517833867'de tuş takımı fark=1.75 ile göründü, eşik (2.0)
    # tutmadı ve Phosh birkaç saniye sonra saat ekranına döndü.
    p_saat = parlaklik(im1)

    def tus_takimi_ac():
        q.tus("ret")
        son = im1
        for tur in range(12):
            time.sleep(2.0)
            son = q.cek()
            d = fark(son, im1)
            p = parlaklik(son)
            print(f"  tuş takımı bekleme #{tur + 1}: fark={d:.2f}, parlaklık={p:.1f}", flush=True)
            if d >= 1.2 and p >= max(3.3, p_saat + 1.2):
                time.sleep(0.5)
                return q.cek(), True
            if tur % 4 == 3:
                q.tus("ret")   # tuş takımı açılmadı ya da saat ekranına döndü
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

    # 3. Hoş Geldin penceresi: ilk girişte kendiliğinden açılır ve ızgaranın arkasında
    #    bekler; simgesine dokununca ızgara kapanır ve o pencere öne gelir. (Önceki
    #    sürüm ikinci simgeye dokunup ekranı "Merkez" diye kaydediyordu; oysa öne gelen
    #    yine Hoş Geldin'di. Artık pencerenin süreci misafirde doğrulanıyor.)
    im_pencere = None
    pencere_ad = None
    im_merkez = None
    if acildi:
        q.tikla(20480, 14900)      # 720x1440 ızgarada "Hoş Geldiniz" simgesi (0..32767)
        q.tasi(32767, 32767)       # imleci köşeye gizle
        for tur in range(8):
            time.sleep(5)
            den = q.cek()
            d_u = fark(den, im_uyg)
            p_u = parlaklik(den)
            print(f"  Hoş Geldin penceresi #{tur + 1}: fark={d_u:.2f}, parlaklık={p_u:.1f}", flush=True)
            if d_u >= 12.0 and p_u >= 14.0:
                time.sleep(4)
                aday = q.cek()
                calisiyor = surec_var_mi(qga, "pardusm-hosgeldin") if ajan else None
                print(f"  pardusm-hosgeldin süreci: {calisiyor}", flush=True)
                if calisiyor is False:
                    print("  UYARI: ekran değişti ama Hoş Geldin süreci yok; adlandırılmadı", flush=True)
                else:
                    im_pencere, pencere_ad = aday, "Hoş Geldin uygulaması"
                break

        # Pardus Mobil Merkezi: oturumda başlatılır; süreç ve ekran değişimi doğrulanınca kaydedilir
        if ajan and im_pencere is not None:
            qga.calistir(kullanici_komutu(kullanici, "setsid -f pardusm-merkez >/dev/null 2>&1"))
            for tur in range(12):   # yazılım öykünmesinde GTK uygulaması geç açılır
                time.sleep(5)
                den = q.cek()
                d_m = fark(den, im_pencere)
                print(f"  Merkez penceresi #{tur + 1}: fark={d_m:.2f}", flush=True)
                if d_m >= 12.0 and surec_var_mi(qga, "pardusm-merkez"):
                    time.sleep(4)
                    im_merkez = q.cek()
                    break

    # Ekranları tutarlı sırada kaydet (asla siyah, boş ya da yanlış adlı ekran olmasın)
    if not acildi:
        # Kilit açılmadı: ekranda hâlâ kilit/PIN var; "Uygulamalar" adıyla KAYDETME
        y2 = os.path.join(hedef, "02_PIN kilit ekranı.png")
        im_a1.save(y2)
        print(f"  {y2}  (parlaklık={parlaklik(im_a1):.1f})", flush=True)
        print("HATA: Phosh kilidi açılamadı"
              + (f" ({kilit_kaynagi} hâlâ kilitli diyor)" if ipucu else " (ekran sezgisi)")
              + f"; son ekran: {os.path.join(ara, 'a3_kilit-acildi.png')}", flush=True)
        sys.exit(2)
    print("  kilit açıldı (" + (f"{kilit_kaynagi}: açık" if ipucu else "ekran sezgisi") + ")", flush=True)
    if im_pencere is not None:
        y2 = os.path.join(hedef, "02_Uygulamalar.png")
        im_uyg.save(y2)
        print(f"  {y2}  (parlaklık={parlaklik(im_uyg):.1f})", flush=True)
        y3 = os.path.join(hedef, f"03_{pencere_ad}.png")
        im_pencere.save(y3)
        print(f"  {y3}  (parlaklık={parlaklik(im_pencere):.1f})", flush=True)
        if im_merkez is not None:
            y4 = os.path.join(hedef, "04_Pardus Mobil Merkezi.png")
            im_merkez.save(y4)
            print(f"  {y4}  (parlaklık={parlaklik(im_merkez):.1f})", flush=True)
    else:
        # Kilit açıldı ama pencere açılmadı: 01 Kilit ekranı, 02 PIN giriş ekranı, 03 Uygulamalar
        y2 = os.path.join(hedef, "02_PIN kilit ekranı.png")
        im_a1.save(y2)
        print(f"  {y2}  (parlaklık={parlaklik(im_a1):.1f})", flush=True)
        y3 = os.path.join(hedef, "03_Uygulamalar.png")
        im_uyg.save(y3)
        print(f"  {y3}  (parlaklık={parlaklik(im_uyg):.1f})", flush=True)

    # 4. Zorunlu parola akışı (qemu-guest-agent ile; imaj snapshot'ta, değişmez):
    #    varsayılan parola işareti -> Merkez yardımcısıyla rakamlı PIN -> işaret kalkar ->
    #    ekran kilitlenir -> yeni PIN klavyeden girilir -> ScreenSaver/LockedHint "açık"
    if ajan:
        print("Parola akışı sınaması:", flush=True)
        sonuc = {"kilit_kaynagi": kilit_kaynagi}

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

        ekrani_kilitle(qga, kullanici)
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

        # 5. Şifreli imaj: Merkez yardımcısıyla birim anahtarını yenile (sistem açıkken
        #    cryptsetup reencrypt) ve disk parolasını değiştir; yeni parolayı doğrula.
        sifreli = kabuk("findmnt -no SOURCE / | grep -q '^/dev/mapper/'")[0] == 0
        sonuc["sifreli_kok"] = "evet" if sifreli else "hayir"
        if sifreli and kabuk(f"test -x {yardimci}")[0] == 0:
            print("  birim anahtarı yenileniyor (cryptsetup reencrypt; öykünmede uzun sürer)…", flush=True)
            bas = time.time()
            kod, _ = kabuk(f"printf '%s\\n' {pin} | {yardimci} disk-anahtari-yenile", zaman=3000)
            sonuc["disk_anahtari"] = "yenilendi" if kod == 0 else f"hata({kod})"
            sonuc["yenileme_sn"] = int(time.time() - bas)
            yeni_disk = "Kale-2026x"
            kod, _ = kabuk(f"printf '%s\\n%s\\n' {pin} {yeni_disk} | {yardimci} disk-parolasi-degistir")
            sonuc["disk_parolasi"] = "degisti" if kod == 0 else f"hata({kod})"
            aygit = "/dev/$(ls /sys/block/$(basename $(readlink -f $(findmnt -no SOURCE /)))/slaves | head -n1)"
            kod_yeni, _ = kabuk(f"printf %s {yeni_disk} | cryptsetup open --test-passphrase --key-file=- {aygit}")
            kod_eski, _ = kabuk(f"printf %s {pin} | cryptsetup open --test-passphrase --key-file=- {aygit}")
            sonuc["yeni_disk_parolasi"] = "acar" if kod_yeni == 0 else "acmaz"
            sonuc["eski_disk_parolasi"] = "acmaz" if kod_eski != 0 else "acar"

        satir = "PARDUSM-PAROLA-TEST " + " ".join(f"{k}={v}" for k, v in sonuc.items())
        print("  " + satir, flush=True)
        with open(os.path.join(ara, "..", "parola-test.txt"), "w", encoding="utf-8") as f:
            f.write(satir + "\n")
        beklenen = {"isaret_once": "var", "isaret_sonra": "yok", "kilitlendi": "evet",
                    "yeni_pin_acti": "evet"}
        if sonuc.get("sifreli_kok") == "evet":
            beklenen.update({"disk_anahtari": "yenilendi", "disk_parolasi": "degisti",
                             "yeni_disk_parolasi": "acar", "eski_disk_parolasi": "acmaz"})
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
