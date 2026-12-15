#!/bin/bash
# Pardus Mobil QEMU imajını ekransız açar ve açılışı otomatik sınar.
# İmaj değişmez (QEMU snapshot kipi). pardusm-cihaz-qemu paketindeki
# pardusm-durum servisinin seri konsola yazdığı satırı okur.
#
# Kullanım: ./scripts/qemu-test.sh            Çıkış kodu 0 = geçti
#           ./scripts/qemu-test.sh --degerlendir <seri-günlük>   açmadan değerlendir
# Ortam:    PARDUSM_TEST_SURE (sn, varsayılan 1200), PARDUSM_RAM (MB, varsayılan 1536)
set -euo pipefail
CIHAZ="${PARDUSM_CIHAZ:-qemu}"
CIKTI="${PARDUSM_CIKTI:-/srv/pardusm/cikti}/$CIHAZ"
IMAJ="$CIKTI/pardusm-$CIHAZ-rootfs.img"
SURE="${PARDUSM_TEST_SURE:-1200}"
GUNLUK="$CIKTI/test-seri.log"
DEGERLENDIR=""
if [ "${1:-}" = "--degerlendir" ]; then
    # Açılış yapmadan, qemu-ekran.sh'in kaydettiği seri günlüğü değerlendir
    DEGERLENDIR="${2:?--degerlendir SERİ-GÜNLÜK}"
    SATIR=$(grep -a -m1 'PARDUSM-DURUM .*basarisiz=' "$DEGERLENDIR" || grep -a -m1 'PARDUSM-DURUM' "$DEGERLENDIR" || true)
    [ -n "$SATIR" ] || { echo "HATA: $DEGERLENDIR içinde durum satırı yok"; tail -n 40 "$DEGERLENDIR"; exit 1; }
    BASLA=$(date +%s)
else
    [ -f "$IMAJ" ] || { echo "İmaj yok: $IMAJ  (önce: sudo ./build.sh $CIHAZ)"; exit 1; }
    if [ "$(head -c 4 "$IMAJ" | tr -d '\0')" = "LUKS" ]; then
        echo "Şifreli imaj: disk parolası ekranda (unl0kr) girilir; ekransız test yapılamaz."
        echo "Bunun yerine: ./scripts/qemu-ekran.sh  (ya da sudo ./scripts/derleme-sonrasi.sh)"
        exit 1
    fi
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
    command -v "$QEMU_BIN" >/dev/null || { echo "$QEMU_BIN yok: sudo ./scripts/hazirla.sh"; exit 1; }

    # İlk açılış genişletmesinin denenebilmesi için imaj kopyasını büyüt (asıl imaj değişmez)
    IS=$(mktemp -d)
    TEST_IMAJ="$IS/disk.img"
    cp --sparse=always "$IMAJ" "$TEST_IMAJ"
    [ "$(stat -c %s "$TEST_IMAJ")" -ge $((8*1024*1024*1024)) ] || truncate -s 8G "$TEST_IMAJ"

    : > "$GUNLUK"
    "$QEMU_BIN" \
        "${MAKINE[@]}" "${HIZLANDIRMA[@]}" -smp 4 -m "${PARDUSM_RAM:-1536}" \
        -kernel "$CIKTI/vmlinuz" -initrd "$CIKTI/initrd.img" \
        -append "$(cat "$CIKTI/cmdline.txt")" \
        -drive if=virtio,format=raw,file="$TEST_IMAJ",snapshot=on \
        -netdev user,id=ag0 -device virtio-net-pci,netdev=ag0 \
        -device virtio-gpu-pci,xres=720,yres=1440 -display none \
        -serial file:"$GUNLUK" -monitor none -nodefaults &
    QEMU_PID=$!
    trap 'kill "$QEMU_PID" 2>/dev/null || true; sleep 1; kill -9 "$QEMU_PID" 2>/dev/null || true; rm -rf "$IS"' EXIT

    echo "QEMU başladı (pid $QEMU_PID), en fazla ${SURE} sn beklenecek. Seri günlük: $GUNLUK"
    BASLA=$(date +%s)
    SATIR=""
    while :; do
        if ! kill -0 "$QEMU_PID" 2>/dev/null; then
            echo "HATA: QEMU beklenmedik şekilde kapandı."; tail -n 30 "$GUNLUK"; exit 1
        fi
        if grep -aq 'PARDUSM-DURUM-SON' "$GUNLUK"; then
            SATIR=$(grep -a -m1 'PARDUSM-DURUM .*basarisiz=' "$GUNLUK" || true)
            [ -n "$SATIR" ] && break
        fi
        if [ $(( $(date +%s) - BASLA )) -ge "$SURE" ]; then
            echo "HATA: ${SURE} sn içinde durum satırı gelmedi. Son konsol satırları:"
            tail -n 40 "$GUNLUK"; exit 1
        fi
        sleep 5
    done
fi
[ -n "$DEGERLENDIR" ] || echo "Açılış süresi: $(( $(date +%s) - BASLA )) sn"
SATIR=${SATIR#*PARDUSM-DURUM }
SATIR=$(printf '%s' "$SATIR" | sed -E 's/\x1b\[[0-9;?!]*[a-zA-Z]//g; s/\x1b\][^\x07\x1b]*(\x07|\x1b\\)//g' | tr -d '\r')
echo "Durum: $SATIR"

deger() { printf '%s\n' "$SATIR" | tr ' ' '\n' | sed -n "s/^$1=//p"; }
SONUC=0
kontrol() { # ad beklenen
    local v; v=$(deger "$1")
    if [ "$v" = "$2" ]; then printf '  [GEÇTİ] %-12s %s\n' "$1" "$v"
    else printf '  [KALDI] %-12s %s (beklenen: %s)\n' "$1" "$v" "$2"; SONUC=1; fi
}
if [ -n "$(deger kabuk)" ]; then
    case "$(deger kabuk)" in
        phosh.service|pardusm-kabuk.service) printf '  [GEÇTİ] %-12s %s\n' "kabuk" "$(deger kabuk)" ;;
        *) printf '  [KALDI] %-12s %s (beklenen: phosh.service | pardusm-kabuk.service)\n' "kabuk" "$(deger kabuk)"; SONUC=1 ;;
    esac
fi
kontrol phosh active
kontrol kullanici pardus
kontrol dil tr_TR.UTF-8
kontrol phosh_dil tr_TR.UTF-8
kontrol genislet evet
kontrol basarisiz yok
# Uygulama paketleri kurulu imajlarda Hoş Geldin ilk girişte açılmalı
if [ "$(deger hosgeldin)" != "yok" ]; then kontrol hosgeldin calisiyor; fi
# pardusm-guvenlik kurulu imajlarda (durum-raporu 0.1.1+ bu alanları yazar)
if [ -n "$(deger duvar)" ] && [ "$(deger duvar)" != "yok" ]; then
    kontrol duvar active
    kontrol duvar_tablo var
fi
# Yeni imajda parola henüz değiştirilmedi: Hoş Geldin parola sayfasıyla açılmalı
if [ -n "$(deger parola)" ]; then kontrol parola varsayilan; fi

if [ $SONUC -eq 0 ]; then echo "SONUÇ: GEÇTİ"; else echo "SONUÇ: KALDI"; fi
exit $SONUC
