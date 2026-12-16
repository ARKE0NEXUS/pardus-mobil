#!/bin/bash
# QEMU sanal telefonu açıp Phosh'tan gerçek ekran görüntüleri alır
# (tanıtım videosu için: tanitim/ekranlar/NN_Altyazı.png, 720x1440).
# İmaj değişmez (snapshot kipi). Önce: sudo ./build.sh qemu && ./scripts/qemu-test.sh
#
# Kullanım: ./scripts/qemu-ekran.sh [hedef-klasör]
set -euo pipefail
KOK="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
CIHAZ="${PARDUSM_CIHAZ:-qemu}"
CIKTI="${PARDUSM_CIKTI:-/srv/pardusm/cikti}/$CIHAZ"
IMAJ="$CIKTI/pardusm-$CIHAZ-rootfs.img"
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
# İlk açılış genişletmesi denenebilsin (asıl imaja dokunma; seyrek geçici kopya)
TEST_IMAJ="$IS/disk.img"
cp --sparse=always "$IMAJ" "$TEST_IMAJ"
[ "$(stat -c %s "$TEST_IMAJ")" -ge $((8*1024*1024*1024)) ] || truncate -s 8G "$TEST_IMAJ"

HIZLANDIRMA=(-cpu max)
if [ "$CIHAZ" = qemu-amd64 ]; then
    QEMU_BIN=qemu-system-x86_64
    MAKINE=(-M q35)
    [ "$(uname -m)" = "x86_64" ] && [ -w /dev/kvm ] && HIZLANDIRMA=(-enable-kvm -cpu host)
else
    QEMU_BIN=qemu-system-aarch64
    MAKINE=(-M virt)
    [ "$(uname -m)" = "aarch64" ] && [ -w /dev/kvm ] && HIZLANDIRMA=(-enable-kvm -cpu host)
fi

"$QEMU_BIN" \
    "${MAKINE[@]}" "${HIZLANDIRMA[@]}" -smp 4 -m "${PARDUSM_RAM:-1536}" \
    -kernel "$CIKTI/vmlinuz" -initrd "$CIKTI/initrd.img" \
    -append "$(cat "$CIKTI/cmdline.txt")" \
    -drive if=virtio,format=raw,file="$TEST_IMAJ",snapshot=on \
    -netdev user,id=ag0 -device virtio-net-pci,netdev=ag0 \
    -device virtio-gpu-pci,xres=720,yres=1440 -display none \
    -device virtio-keyboard-pci -device virtio-tablet-pci \
    -device virtio-serial-pci \
    -chardev socket,path="$QGA",server=on,wait=off,id=qga0 \
    -device virtserialport,chardev=qga0,name=org.qemu.guest_agent.0 \
    -serial file:"$GUNLUK" -qmp unix:"$SOKET",server,nowait -nodefaults &
QEMU_PID=$!
trap 'kill "$QEMU_PID" 2>/dev/null || true; sleep 1; kill -9 "$QEMU_PID" 2>/dev/null || true; rm -rf "$IS"' EXIT

echo "QEMU başladı (pid $QEMU_PID); Phosh'un açılması bekleniyor…"
BASLA=$(date +%s)
# LUKS şifreli imaj (PARDUSM_SIFRELI=1): önce unl0kr ekranında disk kilidini aç
if [ "$(head -c 4 "$IMAJ" | tr -d '\0')" = "LUKS" ]; then
    echo "Şifreli imaj: unl0kr disk kilidi açılıyor…"
    python3 "$KOK/scripts/qemu_qmp.py" disk-ac "$SOKET" "$QGA" "$PIN" "$ARA" \
        || { echo "HATA: disk kilidi açılamadı (ara ekranlar: $ARA)"; exit 4; }
fi
until grep -aq 'PARDUSM-DURUM-SON' "$GUNLUK"; do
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
    Qga, Qmp, ekrani_kilitle, fark, kilit_durumu, kullanici_komutu, parlaklik,
)

HOSGELDIN = "tr.org.pardus.mobil.Hosgeldin"
MERKEZ = "tr.org.pardus.mobil.Merkez"

# Kilit ölçütü: kilit ekranı katmanı bütün pencereleri örter. Bir pencere wlrctl
# (wlr-foreign-toplevel) ile öne alındığında hem etkin görünüyor hem de ekranda
# kilit/PIN ekranlarından belirgin farklı, aydınlık ve sabit bir görüntü varsa kilit
# açıktır. org.gnome.ScreenSaver.GetActive bunun ölçüsü DEĞİL: Phosh açılış kilidinde
# 'false' döndürür ve CI 49521579190'da ekranda hâlâ "Denetleniyor…" varken 'false'
# oldu (ekranın uyanıklığını izliyor). Yalnızca tanı için yazılır.

q = Qmp(soket_yolu, is_dizini)
qga = Qga(qga_yolu)
ajan = False
for _ in range(12):
    if qga.hazir():
        ajan = True
        break
    time.sleep(5)
print("  qemu-guest-agent: " + ("hazır" if ajan else "yanıt yok"), flush=True)
wl = ajan and (qga.calistir("test -x /usr/bin/wlrctl") or (1, ""))[0] == 0
print("  wlrctl: " + ("var" if wl else "YOK (pardusm-cihaz-qemu >= 0.1.4 gerekir); pencereler doğrulanamaz"),
      flush=True)
hatalar = []
# Kullanıcının o anki parolası: parola sınaması değiştirirse güncellenir (kabuk kilit ekranı için)
gecerli_pin = pin


def oturumda(komut, zaman=30):
    """Komutu kullanıcının Wayland/D-Bus oturumunda çalıştırır: (çıkış kodu, çıktı)."""
    r = qga.calistir(kullanici_komutu(kullanici, komut), zaman)
    return (r[0], r[1].strip()) if r else (-1, "")


def onde_mi(app_id):
    if not wl:
        return None
    kod, _ = oturumda(f"wlrctl toplevel find app_id:{app_id} state:active")
    return None if kod < 0 else kod == 0


def pencere_bekle(app_id, onceki, sure, ad):
    """app_id'yi öne alır; wlrctl etkin diyor VE ekran 'onceki'lerin hepsinden belirgin
    farklı, aydınlık ve iki çekimde sabitse görüntüyü döndürür; yoksa None."""
    bas = time.time()
    son = None
    tur = 0
    while time.time() - bas < sure:
        time.sleep(3)
        tur += 1
        if wl:
            oturumda(f"wlrctl toplevel focus app_id:{app_id}")
        etkin = onde_mi(app_id)
        im = q.cek()
        if parlaklik(im) < 1.0:    # ekran karardıysa uyandır
            q.tus("shift")
            time.sleep(2)
            im = q.cek()
        d = min(fark(im, o) for o in onceki)
        s = fark(im, son) if son is not None else 99.0
        p = parlaklik(im)
        print(f"  {ad} #{tur}: wlrctl={etkin}, fark={d:.2f}, kararlılık={s:.2f}, parlaklık={p:.1f}",
              flush=True)
        son = im
        if etkin and d >= 12.0 and s < 1.0 and p >= 14.0:
            return im
    return None


def hosgeldin_calissin():
    r = qga.calistir("pgrep -f /usr/bin/pardusm-hosgeldin >/dev/null")
    if r is not None and r[0] != 0:
        oturumda("setsid -f pardusm-hosgeldin >/dev/null 2>&1")


def uyanik_tut():
    """Test oturumunda ekran boşta kararmasın/kilitlenmesin (imaj anlık görüntü
    kipinde; kalıcı değil). CI 49528942529: Hoş Geldin'den sonra ekran karardı,
    Phosh kilitlendi, Merkez kilidin arkasında kaldı."""
    if ajan:
        kod, _ = oturumda("gsettings set org.gnome.desktop.session idle-delay 0")
        print(f"  idle-delay=0: {'tamam' if kod == 0 else f'hata({kod})'}", flush=True)
        # Öykünmede tuş bırakma geç işlenince otomatik tekrar fazladan rakam yazıyor
        # (CI 49532952439: 6 haneli PIN alanında 7 nokta)
        kod, _ = oturumda("gsettings set org.gnome.desktop.peripherals.keyboard repeat false")
        print(f"  tuş tekrarı kapalı: {'tamam' if kod == 0 else f'hata({kod})'}", flush=True)


def kaydet(im, ad):
    y = os.path.join(hedef, ad + ".png")
    im.save(y)
    print(f"  {y}  (parlaklık={parlaklik(im):.1f})", flush=True)


try:
    uyanik_tut()
    # 1. Phosh kilit saat ekranının tamamen çizilmesini bekle: aydınlık VE iki ardışık
    #    çekimde sabit (CI 49525826757'de ilk aydınlık kare yarım çizilmişti: üst panel
    #    açık, saat yok; sonraki tuşlar o panele gitti).
    im1 = None
    onceki = None
    for tur in range(30):
        if tur % 3 == 0:
            q.tus("shift")
        time.sleep(4)
        im1 = q.cek()
        p = parlaklik(im1)
        s = fark(im1, onceki) if onceki is not None else 99.0
        print(f"  kilit ekranı bekleme #{tur + 1}: parlaklık={p:.1f}, kararlılık={s:.2f}", flush=True)
        if 1.8 <= p < 6.0 and s < 0.3:
            break
        onceki = im1
    kaydet(im1, "01_Kilit ekranı")
    if ajan:
        print(f"  (tanı) ScreenSaver.GetActive kilit ekranında: {kilit_durumu(qga, kullanici)}", flush=True)

    # 2. Return ile PIN tuş takımını aç, PIN gir. Tuş takımı saat ekranından belirgin
    #    parlaktır (≈4.0-4.4'e karşı ≈2.3); fark tek başına güvenilmez (CI 49517833867).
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
                return q.cek()
            if tur % 4 == 3:
                q.tus("ret")   # tuş takımı açılmadı ya da saat ekranına döndü
        return son

    def pin_gir_ve_onayla(taban_im, girilecek, ad):
        for _ in range(12):     # alanda kalan her şeyi sil
            q.tus("backspace", tut=50)
            time.sleep(0.15)
        for ch in girilecek:
            q.tus(ch, tut=50)
            time.sleep(0.5)
        time.sleep(2.0)
        im_pin = q.cek(os.path.join(ara, f"{ad}.png"))
        print(f"  PIN girişi ({ad}) fark={fark(im_pin, taban_im):.2f}", flush=True)
        q.tus("ret")
        return im_pin

    # 3. Kilit açılışı: ilk aydınlık, kilit ekranlarından farklı ve sabit ekran
    #    (Phosh açılıştan sonra uygulama ızgarasını gösterir). Açılmazsa (tuş takımı
    #    açılmadı, PIN saat ekranına yazıldı, Phosh saat ekranına döndü) Esc ile açık
    #    paneller kapatılır ve baştan denenir.
    kilit_ekranlari = [im1]

    def acik_ekran_bekle(sure):
        son = None
        bas = time.time()
        tur = 0
        while time.time() - bas < sure:
            time.sleep(4)
            tur += 1
            im = q.cek()
            d = min(fark(im, o) for o in kilit_ekranlari)
            s = fark(im, son) if son is not None else 99.0
            p = parlaklik(im)
            print(f"    açılış #{tur}: fark={d:.2f}, kararlılık={s:.2f}, parlaklık={p:.1f}", flush=True)
            if d >= 12.0 and s < 1.0 and p >= 14.0:
                return im, im
            son = im
        return None, son

    im_acik = son = None
    for deneme in range(4):
        print(f"  kilit açma denemesi {deneme + 1}", flush=True)
        im_t = tus_takimi_ac()
        im_t.save(os.path.join(ara, f"a1_tus-takimi-{deneme + 1}.png"))
        im_p = pin_gir_ve_onayla(im_t, pin, f"a2_pin-yazildi-{deneme + 1}")
        kilit_ekranlari += [im_t, im_p]
        im_acik, son = acik_ekran_bekle(45 if deneme < 3 else 90)
        if im_acik is not None:
            break
        q.tus("esc")
        time.sleep(1)
        q.tus("shift")
        time.sleep(2)
    (im_acik if im_acik is not None else son).save(os.path.join(ara, "a3_kilit-acildi.png"))
    if im_acik is None:
        print("HATA: Phosh kilidi açılamadı (aydınlık, sabit ve kilit ekranından farklı bir ekran "
              f"gelmedi); son ekran: {os.path.join(ara, 'a3_kilit-acildi.png')}", flush=True)
        sys.exit(2)

    # 4. Pencereler: Hoş Geldin (ilk girişte kendiliğinden açılır) ve Merkez, wlrctl ile
    #    öne alınıp doğrulanır. Koordinatla dokunulmaz: yeni uygulamalar ızgarayı kaydırınca
    #    dokunma başka simgeye gelir (CI 49521579190'da Hesap Makinesi açıldı).
    im_hg = im_merkez = None
    if wl:
        print("  (tanı) toplevel: " + oturumda("wlrctl toplevel list")[1].replace("\n", " | "), flush=True)
        hosgeldin_calissin()
        im_hg = pencere_bekle(HOSGELDIN, kilit_ekranlari + [im_acik], 90, "Hoş Geldin penceresi")
        if im_hg is None:
            # Kilit açılınca öne gelen zaten Hoş Geldin olabilir
            aday = pencere_bekle(HOSGELDIN, kilit_ekranlari, 30, "Hoş Geldin (öndeki)")
            if aday is not None and fark(aday, im_acik) < 2.0:
                im_hg, im_acik = aday, None
        if im_hg is None:
            hatalar.append("hosgeldin_penceresi")
        oturumda("setsid -f sh -c 'pardusm-merkez >/tmp/pardusm-merkez.log 2>&1'")
        im_merkez = pencere_bekle(MERKEZ, kilit_ekranlari + [x for x in (im_hg, im_acik) if x is not None],
                                  120, "Merkez penceresi")
        if im_merkez is None:
            hatalar.append("merkez_penceresi")
            r = qga.calistir("pgrep -a pardusm-merkez; for p in $(pgrep pardusm-merkez); do "
                             "echo wchan=$(cat /proc/$p/wchan); head -n 8 /proc/$p/stack; "
                             "ls /proc/$p/task | wc -l; done; tail -n 20 /tmp/pardusm-merkez.log")
            print("  (tanı) toplevel: " + oturumda("wlrctl toplevel list")[1].replace("\n", " | "), flush=True)
            print("  (tanı) Merkez: " + (r[1].strip().replace("\n", " | ") if r else "-"), flush=True)
            # İş parçacığı başına ad ve CPU (utime+stime, tık): çizim mi, ana döngü mü?
            r = qga.calistir("for p in $(pgrep pardusm-merkez); do for t in /proc/$p/task/*; do "
                             "echo \"$(cat $t/comm) $(awk '{print $14+$15}' $t/stat)\"; done; done")
            print("  (tanı) iş parçacıkları: " + (r[1].strip().replace("\n", ", ") if r else "-"), flush=True)
            # GL çizimi suçlu mu? Cairo çiziciyle yeniden dene (yalnızca tanı)
            qga.calistir("pkill -f /usr/bin/pardusm-merkez; sleep 2")
            oturumda("setsid -f sh -c 'GSK_RENDERER=cairo pardusm-merkez >/tmp/pardusm-merkez-cairo.log 2>&1'")
            im_cairo = pencere_bekle(MERKEZ, kilit_ekranlari + [x for x in (im_hg, im_acik) if x is not None],
                                     90, "Merkez (GSK_RENDERER=cairo)")
            print("  (tanı) cairo çiziciyle Merkez penceresi: " + ("GÖRÜNDÜ" if im_cairo is not None else "yok"),
                  flush=True)
            if im_cairo is not None:
                im_cairo.save(os.path.join(ara, "m1_merkez-cairo.png"))
    else:
        hatalar.append("wlrctl")

    # Kayıt: yalnızca doğrulanmış ekranlar, doğru adla
    print("  kilit açıldı (aydınlık, sabit, kilit ekranlarından farklı ekran)", flush=True)
    if im_acik is not None and all(fark(im_acik, x) >= 12.0 for x in (im_hg, im_merkez) if x is not None):
        kaydet(im_acik, "02_Uygulamalar")
    if im_hg is not None:
        kaydet(im_hg, "03_Hoş Geldin uygulaması")
    if im_merkez is not None:
        kaydet(im_merkez, "04_Pardus Mobil Merkezi")

    # 5. Zorunlu parola akışı (qemu-guest-agent ile; imaj snapshot'ta, değişmez):
    #    varsayılan parola işareti -> Merkez yardımcısıyla rakamlı PIN -> işaret kalkar ->
    #    ekran kilitlenir -> YANLIŞ PIN açmaz -> yeni PIN açar (pencere ölçütüyle)
    if ajan:
        print("Parola akışı sınaması:", flush=True)
        sonuc = {"olcut": "wlrctl+ekran" if wl else "yok"}

        def kabuk(komut, zaman=30):
            r = qga.calistir(komut, zaman)
            return (r[0], r[1].strip()) if r else (-1, "")

        yardimci = "/usr/libexec/pardusm-merkez-yardimci"
        on = f"U=$(id -u {kullanici}) && printf '%s\\n' "
        sonuc["isaret_once"] = "var" if kabuk(
            "test -e /run/pardusm/varsayilan-parola")[0] == 0 else "yok"
        yeni_pin = "258369"
        if kabuk(f"test -x {yardimci}")[0] == 0:
            kod, _ = kabuk(on + f"147147 | PKEXEC_UID=$U {yardimci} pin-ayarla")
            sonuc["basit_pin_reddi"] = "evet" if kod == 3 else f"hayir({kod})"
            kod, _ = kabuk(on + f"{yeni_pin} | PKEXEC_UID=$U {yardimci} pin-ayarla")
            sonuc["yardimci"] = "tamam" if kod == 0 else f"hata({kod})"
            if kod == 0:
                gecerli_pin = yeni_pin
        else:
            # Merkez yoksa aynı işi chpasswd ile yap (Ayarlar'ın yaptığı da budur)
            kod, _ = kabuk(f"printf '%s:%s\\n' {kullanici} {yeni_pin} | chpasswd")
            sonuc["yardimci"] = "chpasswd" if kod == 0 else f"hata({kod})"
            if kod == 0:
                gecerli_pin = yeni_pin
        isaret = "var"
        for _ in range(15):   # pardusm-parola-denetle.path /etc/shadow'u izler
            time.sleep(2)
            if kabuk("test -e /run/pardusm/varsayilan-parola")[0] != 0:
                isaret = "yok"
                break
        sonuc["isaret_sonra"] = isaret
        sonuc["hosgeldin"] = "calisiyor" if kabuk(
            "pgrep -f /usr/bin/pardusm-hosgeldin")[0] == 0 else "yok"
        hosgeldin_calissin()
        im_once = pencere_bekle(HOSGELDIN, kilit_ekranlari, 60, "kilit öncesi Hoş Geldin")

        ekrani_kilitle(qga, kullanici)
        time.sleep(5)
        q.tus("shift")
        time.sleep(4)
        im_k = q.cek(os.path.join(ara, "p0_kilitli.png"))
        if wl:
            oturumda(f"wlrctl toplevel focus app_id:{HOSGELDIN}")
            time.sleep(3)
            im_k = q.cek()
        kilitlendi = im_once is not None and parlaklik(im_k) < 8.0 and fark(im_k, im_once) >= 12.0
        sonuc["kilitlendi"] = "evet" if kilitlendi else "hayir"
        sonuc["yanlis_pin_acmadi"] = "-"
        sonuc["yeni_pin_acti"] = "hayir"
        if kilitlendi and wl:
            kilitli = kilit_ekranlari + [im_k]
            # Yanlış PIN: 30 sn içinde pencere görünmemeli
            im_t = tus_takimi_ac()
            kilitli.append(im_t)
            im_y = pin_gir_ve_onayla(im_t, "369258", "p1_yanlis-pin")
            kilitli.append(im_y)
            # PIN gerçekten tuş takımına yazılmış olmalı (yoksa sınama boşuna geçer)
            yazildi = parlaklik(im_y) >= 3.3
            acti = pencere_bekle(HOSGELDIN, kilitli, 30, "yanlış PIN sonrası")
            sonuc["yanlis_pin_acmadi"] = ("hayir" if acti is not None
                                          else "evet" if yazildi else "tus-takimi-yok")
            time.sleep(6)   # Phosh yanlış denemeden sonra kısa süre bekletir
            for deneme in range(2):
                im_t = tus_takimi_ac()
                kilitli.append(im_t)
                kilitli.append(pin_gir_ve_onayla(im_t, yeni_pin, f"p{deneme + 2}_yeni-pin"))
                if pencere_bekle(HOSGELDIN, kilitli, 120, "yeni PIN sonrası") is not None:
                    sonuc["yeni_pin_acti"] = "evet"
                    break
                print("  yeni PIN ile açılmadı; yeniden deneniyor…", flush=True)
                q.tus("esc")
                time.sleep(1)
                q.tus("shift")
                time.sleep(2)
        sonuc["ekran_koruyucu"] = kilit_durumu(qga, kullanici) or "-"   # yalnızca tanı

        # 6. Şifreli imaj: Merkez yardımcısıyla birim anahtarını yenile (sistem açıkken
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
                    "yanlis_pin_acmadi": "evet", "yeni_pin_acti": "evet"}
        if sonuc.get("sifreli_kok") == "evet":
            beklenen.update({"disk_anahtari": "yenilendi", "disk_parolasi": "degisti",
                             "yeni_disk_parolasi": "acar", "eski_disk_parolasi": "acmaz"})
        kalan = [k for k, v in beklenen.items() if sonuc.get(k) != v]
        if sonuc.get("yardimci", "").startswith("hata") or \
                sonuc.get("basit_pin_reddi", "evet") != "evet":
            kalan.append("yardimci")
        if kalan:
            # Kabuk adımı yine de çalışsın; çıkış kodu sonda verilir
            print("HATA: parola akışı sınaması kaldı: " + ", ".join(kalan), flush=True)
            hatalar.append("parola_akisi")
        else:
            print("  parola akışı sınaması GEÇTİ", flush=True)

    # 7. Deneysel Pardus Mobil kabuğu (pardusm-kabuk.service: phoc + ana ekran; Phosh'u
    #    durdurur, bu yüzden en sonda). Ölçüt: kabuğun günlükteki "hazır" satırı
    #    layer-shell=evet diyor VE ekran aydınlık, sabit, Phosh ekranlarından farklı.
    #    Sonra o satırdaki ilk simgeye dokunulur: wlrctl yeni bir pencere görmeli ve
    #    ekran ana ekrandan farklı olmalı (uygulama dokunuşla açıldı).
    if ajan:
        print("Pardus Mobil kabuğu (deneysel):", flush=True)
        if (qga.calistir("test -f /usr/lib/systemd/system/pardusm-kabuk.service") or (1, ""))[0] != 0:
            hatalar.append("kabuk_kurulu_degil")
        else:
            phosh_ekranlari = [x for x in (im1, im_acik, im_hg, im_merkez) if x is not None]
            bas = (qga.calistir("date +%s") or (1, "0"))[1].strip()
            r = qga.calistir("systemctl start pardusm-kabuk.service; systemctl is-active phosh.service", 120)
            print(f"  kabuk başlatıldı; phosh.service: {r[1].strip() if r else '-'}", flush=True)

            def gunluk(desen):
                # Kabuk süreçleri syslog'a "pardusm-kabuk" kimliğiyle yazar (oturum kendi
                # kapsamına taşındığından birim adıyla süzülemez)
                r = qga.calistir(f"journalctl -b --since @{bas} -o cat -t pardusm-kabuk "
                                 f"| grep -a '{desen}' | tail -n 1")
                return r[1].strip() if r else ""

            def bekle(desen, sure):
                bitis = time.time() + sure
                while time.time() < bitis:
                    satir = gunluk(desen)
                    if satir:
                        return satir
                    time.sleep(3)
                return ""

            def pin_yaz(deger):
                for ch in deger:
                    q.tus(ch, tut=50)
                    time.sleep(0.4)
                q.tus("ret")

            def sayi(desen):
                r = qga.calistir(f"journalctl -b --since @{bas} -o cat -t pardusm-kabuk | grep -ac '{desen}'")
                return int(r[1].strip() or 0) if r else 0

            # 7a. Kilit ekranı (ayrı süreç) açılışta KİLİTLİ gelir. Ölçüt: yanlış PIN açmaz
            #     (günlükte "yanlış", "açıldı" yok), doğru PIN açar (PAM ile).
            kilit = bekle("PARDUSM-KILIT hazır", 300)
            print("  " + (kilit or "HATA: kilit ekranının 'hazır' satırı gelmedi"), flush=True)
            im_kilit = None
            if "kilitli=evet" in kilit and "layer-shell=evet" in kilit:
                time.sleep(4)
                im_kilit = q.cek()
                kaydet(im_kilit, "05_Kabuk kilit ekranı")
                pin_yaz("000000")
                yanlis = bekle("PARDUSM-KILIT yanlış", 30)
                acildi_mi = bool(gunluk("PARDUSM-KILIT açıldı"))
                print(f"  yanlış PIN: {yanlis or 'satır yok'}; açıldı={acildi_mi}", flush=True)
                time.sleep(2)
                pin_yaz(gecerli_pin)
                acildi = bekle("PARDUSM-KILIT açıldı", 60)
                print("  doğru PIN: " + (acildi or "açılmadı"), flush=True)
                if not yanlis or acildi_mi or not acildi:
                    hatalar.append("kabuk_kilidi")
                else:
                    print("  kabuk kilit sınaması GEÇTİ (yanlış PIN açmadı, doğru PIN açtı)", flush=True)
            else:
                hatalar.append("kabuk_kilit_ekrani")

            hazir = bekle("PARDUSM-KABUK hazır", 300)
            print("  " + (hazir or "HATA: kabuğun 'hazır' satırı gelmedi"), flush=True)
            panel = bekle("PARDUSM-PANEL hazır", 30)
            print("  " + (panel or "HATA: durum çubuğunun 'hazır' satırı gelmedi"), flush=True)
            if "layer-shell=evet" not in panel:
                hatalar.append("durum_cubugu")
            if im_kilit is not None:
                phosh_ekranlari.append(im_kilit)
            alanlar = dict(p.split("=", 1) for p in hazir.split() if "=" in p)
            im_ana = son = None
            if alanlar.get("layer-shell") == "evet":
                for tur in range(30):
                    time.sleep(3)
                    im = q.cek()
                    d = min(fark(im, o) for o in phosh_ekranlari)
                    s = fark(im, son) if son is not None else 99.0
                    p = parlaklik(im)
                    print(f"  ana ekran #{tur + 1}: fark={d:.2f}, kararlılık={s:.2f}, parlaklık={p:.1f}",
                          flush=True)
                    son = im
                    if d >= 12.0 and s < 1.0 and p >= 6.0:
                        im_ana = im
                        break
            if im_ana is None:
                hatalar.append("kabuk_ana_ekrani")
                r = qga.calistir("journalctl -b -o cat -n 30 --no-pager -u pardusm-kabuk.service; "
                                 "journalctl -b -o cat -n 60 --no-pager -t pardusm-kabuk")
                print("  (tanı) günlük: " + (r[1].strip().replace("\n", " | ") if r else "-"), flush=True)
                # Kabuğun başlatılmasından sonraki bütün sistem günlüğü (phoc, logind, çökme)
                r = qga.calistir(f"journalctl -b --since @{bas} -o short-monotonic -n 120 --no-pager "
                                 "| grep -v -E 'qemu-ga|guest-exec'")
                print("  (tanı) sistem günlüğü:\n    " + (r[1].strip().replace("\n", "\n    ") if r else "-"), flush=True)
                r = qga.calistir("systemctl status pardusm-kabuk.service --no-pager -n 0; loginctl list-sessions --no-pager; "
                                 "ls -l /dev/dri /run/user/*/wayland-* 2>&1; ps -eo pid,ppid,stat,etime,cmd | "
                                 "grep -E 'phoc|pardusm|squeek' | grep -v grep; "
                                 "tail -n 60 /run/user/*/pardusm-kabuk.log 2>&1")
                print("  (tanı) durum:\n    " + (r[1].strip().replace("\n", "\n    ") if r else "-"), flush=True)
                # O anki ekran her durumda kaydedilir (hazır satırı gelmese de)
                (son if son is not None else q.cek()).save(os.path.join(ara, "k0_kabuk-son-ekran.png"))
            else:
                kaydet(im_ana, "06_Kabuk ana ekranı")
                # 7b. Bildirim sunucusu (org.freedesktop.Notifications) ve çekmece (K2.01-K2.03)
                bildirim_hazir = bekle("PARDUSM-BILDIRIM hazır", 30)
                print("  " + (bildirim_hazir or "HATA: bildirim sunucusunun 'hazır' satırı gelmedi"), flush=True)
                if "layer-shell=evet" in bildirim_hazir and "dbus=evet" in bildirim_hazir:
                    kod_n, cikti_n = oturumda(
                        "busctl --user call org.freedesktop.Notifications /org/freedesktop/Notifications "
                        "org.freedesktop.Notifications Notify 'susssasa{sv}i' "
                        "'Pardus Mobil' 0 '' 'Pardus Mobil' 'Canlı bildirim sınaması' 0 0 2500"
                    )
                    alindi = bekle("PARDUSM-BILDIRIM alındı", 15)
                    kod_ac, _ = oturumda(
                        "busctl --user call tr.org.pardus.mobil.Bildirim /tr/org/pardus/mobil/Bildirim "
                        "tr.org.pardus.mobil.Bildirim CekmeceAc"
                    )
                    acik_satir = bekle("PARDUSM-BILDIRIM çekmece: açık", 15)
                    kod_kap, _ = oturumda(
                        "busctl --user call tr.org.pardus.mobil.Bildirim /tr/org/pardus/mobil/Bildirim "
                        "tr.org.pardus.mobil.Bildirim CekmeceKapat"
                    )
                    kapali_satir = bekle("PARDUSM-BILDIRIM çekmece: kapalı", 15)
                    print(
                        f"  bildirim sınaması: notify={kod_n} ({cikti_n}), "
                        f"alındı={bool(alindi)}, çekmece_aç={kod_ac}/{bool(acik_satir)}, "
                        f"çekmece_kapat={kod_kap}/{bool(kapali_satir)}",
                        flush=True,
                    )
                    if kod_n != 0 or not alindi or not acik_satir or not kapali_satir:
                        hatalar.append("bildirim_sunucusu")
                    else:
                        print("  bildirim sunucusu ve çekmece sınaması GEÇTİ", flush=True)
                    time.sleep(1.5)
                else:
                    hatalar.append("bildirim_sunucusu")

                # İlk simgenin ortası: mantıksal px × ölçek = ekran pikseli; virtio-tablet
                # mutlak eksenleri 0..32767
                x, y, w, h = (float(v) for v in alanlar["ilk-simge"].split(","))
                olcek = float(alanlar.get("ölçek", "1"))
                gen, yuk = im_ana.size
                ex, ey = (x + w / 2) * olcek, (y + h / 3) * olcek
                print(f"  ilk simgeye dokunuluyor: {alanlar.get('ilk')} ({ex:.0f},{ey:.0f})", flush=True)
                q.tikla(ex * 32767 / gen, ey * 32767 / yuk)
                im_uyg = None
                for tur in range(40):
                    time.sleep(3)
                    liste = oturumda("wlrctl toplevel list")[1] if wl else ""
                    im = q.cek()
                    d = fark(im, im_ana)
                    p = parlaklik(im)
                    print(f"  uygulama #{tur + 1}: pencereler=[{liste.replace(chr(10), ' | ')}], "
                          f"fark={d:.2f}, parlaklık={p:.1f}", flush=True)
                    if liste and d >= 12.0 and p >= 6.0:
                        time.sleep(3)
                        im_uyg = q.cek()
                        break
                print("  " + (gunluk("PARDUSM-KABUK açılıyor") or "açılış satırı yok"), flush=True)
                if im_uyg is None:
                    hatalar.append("kabuktan_uygulama")
                else:
                    kaydet(im_uyg, "07_Kabuktan açılan uygulama")
                    print("  kabuk sınaması GEÇTİ (ana ekran + dokunarak uygulama açma)", flush=True)

                    # 7c. Son uygulamalar ekranı (--son, K3.01): açık uygulama kartı görünür ve kapanır
                    son_hazir = bekle("PARDUSM-SON hazır", 20)
                    print("  " + (son_hazir or "HATA: son uygulamaların 'hazır' satırı gelmedi"), flush=True)
                    if "layer-shell=evet" in son_hazir and "dbus=evet" in son_hazir:
                        kod_sa, _ = oturumda(
                            "busctl --user call tr.org.pardus.mobil.Son /tr/org/pardus/mobil/Son "
                            "tr.org.pardus.mobil.Son Ac"
                        )
                        son_acik = bekle("PARDUSM-SON ekran: açık", 15)
                        kod_sk, _ = oturumda(
                            "busctl --user call tr.org.pardus.mobil.Son /tr/org/pardus/mobil/Son "
                            "tr.org.pardus.mobil.Son Kapat"
                        )
                        son_kapali = bekle("PARDUSM-SON ekran: kapalı", 15)
                        print(
                            f"  son uygulamalar sınaması: aç={kod_sa}/{bool(son_acik)}, "
                            f"kapat={kod_sk}/{bool(son_kapali)} ({son_acik})",
                            flush=True,
                        )
                        if kod_sa != 0 or not son_acik or kod_sk != 0 or not son_kapali:
                            hatalar.append("son_uygulamalar")
                        else:
                            print("  son uygulamalar sınaması GEÇTİ", flush=True)
                        time.sleep(1.0)
                    else:
                        hatalar.append("son_uygulamalar")

                    # 8. Gezinme çubuğu (ayrı süreç): alt kenardan hızlı yukarı fırlatma ana
                    #    ekrana döndürür. Ölçüt: pencere küçültüldü (wlrctl ya da çubuğun
                    #    günlüğü) VE ekran yeniden ana ekran.
                    gez = bekle("PARDUSM-GEZINME hazır", 30)
                    print("  " + (gez or "HATA: gezinme çubuğunun 'hazır' satırı gelmedi"), flush=True)
                    if "pencere-yönetimi=evet" not in gez:
                        hatalar.append("gezinme_cubugu")
                    else:
                        cx = gen / 2
                        y0 = yuk - 11 * olcek  # çubuk 22 mantıksal px

                        def firlat():
                            q.tasi(cx * 32767 / gen, y0 * 32767 / yuk)
                            time.sleep(0.3)
                            q.dugme(True)
                            time.sleep(0.05)
                            for adim in range(1, 9):
                                q.tasi(cx * 32767 / gen, max(0.0, y0 - adim * 40 * olcek) * 32767 / yuk)
                                time.sleep(0.015)
                            q.dugme(False)

                        im_don = None
                        for deneme in range(2):
                            firlat()
                            for tur in range(12):
                                time.sleep(2.5)
                                im = q.cek()
                                d = fark(im, im_ana)
                                kucuk = oturumda("wlrctl toplevel find state:minimized")[0] == 0 if wl else False
                                eylem = gunluk("PARDUSM-GEZINME ana ekran")
                                kucultuldu = kucuk or ("pencere küçültüldü" in eylem and " 0 pencere" not in eylem)
                                print(f"  ana ekrana dönüş #{deneme + 1}.{tur + 1}: küçültüldü={kucultuldu}, ana ekrandan fark={d:.2f}",
                                      flush=True)
                                if kucultuldu and d < 6.0:
                                    im_don = im
                                    break
                            if im_don is not None:
                                break
                            print("  fırlatma tekrar deneniyor...", flush=True)
                        print("  " + (gunluk("PARDUSM-GEZINME") or "gezinme günlüğü yok"), flush=True)
                        if im_don is None:
                            r = qga.calistir(
                                f"journalctl -b --since @{bas} -o cat -t pardusm-kabuk "
                                "| grep -a -E 'PARDUSM-GEZINME|PARDUSM-KABUK katman' | tail -n 12"
                            )
                            if r and r[1].strip():
                                print("  (tanı) gezinme günlükleri:\n    "
                                      + r[1].strip().replace("\n", "\n    "), flush=True)
                            hatalar.append("gezinme_ana_ekran")
                        else:
                            kaydet(im_don, "08_Hareketle ana ekrana dönüş")
                            print("  gezinme sınaması GEÇTİ (fırlatma hareketiyle ana ekran)", flush=True)

            # 9. Yeniden kilitleme: logind "Lock" sinyali (loginctl lock-sessions) kilit
            #    ekranını getirmeli; doğru PIN yine açmalı.
            if im_kilit is not None and "oturum=/" in kilit:
                once_k, once_a = sayi("PARDUSM-KILIT kilitlendi"), sayi("PARDUSM-KILIT açıldı")
                qga.calistir("loginctl lock-sessions")
                kilitlendi = False
                for _ in range(10):
                    time.sleep(3)
                    if sayi("PARDUSM-KILIT kilitlendi") > once_k:
                        kilitlendi = True
                        break
                acildi = False
                if kilitlendi:
                    time.sleep(3)
                    q.cek(os.path.join(ara, "k1_yeniden-kilit.png"))
                    pin_yaz(gecerli_pin)
                    for _ in range(20):
                        time.sleep(3)
                        if sayi("PARDUSM-KILIT açıldı") > once_a:
                            acildi = True
                            break
                print(f"  yeniden kilit (loginctl): kilitlendi={kilitlendi}, açıldı={acildi}", flush=True)
                if not (kilitlendi and acildi):
                    hatalar.append("kabuk_yeniden_kilit")
    if hatalar:
        print("HATA: doğrulanamayan ekranlar: " + ", ".join(hatalar), flush=True)
        sys.exit(5)
finally:
    q.kapat()
    qga._kapat()
PY
echo "Bitti. Videoyu üretmek için: python3 tanitim/video.py"
