#!/bin/bash
# Pardus Mobil sdm845 imajını fastboot ile telefona yazar.
# UYARI: Telefondaki Android'i ve BÜTÜN verileri siler.
#
# Kullanım: ./scripts/telefona-yaz.sh [--model MODEL] [--cikti DİZİN] [--deneme]
#   --model   enchilada | fajita | beryllium-tianma | beryllium-ebbg
#             (verilmezse fastboot'un bildirdiği üründen bulunur; Poco F1'de
#             varsayılan beryllium-tianma; dokunmatik çalışmazsa ebbg)
#   --cikti   imaj dizini (varsayılan /srv/pardusm/cikti/sdm845)
#   --deneme  hiçbir şey yazmaz, çalıştırılacak komutları gösterir
#
# Güvenlik denetimleri: tek cihaz bağlı olmalı, önyükleyici kilidi açık olmalı,
# model cihazın bildirdiği ürünle uyuşmalı, imajların SHA256 değerleri
# SHA256SUMS ile tutmalı, kullanıcı model adını yazarak onaylamalı.
set -euo pipefail
CIKTI="${PARDUSM_CIKTI:-/srv/pardusm/cikti}/sdm845"
MODEL=""
DENEME=0
while [ $# -gt 0 ]; do
    case "$1" in
        --model) MODEL="${2:?--model MODEL}"; shift 2 ;;
        --cikti) CIKTI="${2:?--cikti DİZİN}"; shift 2 ;;
        --deneme) DENEME=1; shift ;;
        -h|--yardim) sed -n '2,15s/^# \{0,1\}//p' "$0"; exit 0 ;;
        *) echo "Bilinmeyen seçenek: $1" >&2; exit 2 ;;
    esac
done

dur() { echo "DURDU: $*" >&2; exit 1; }
command -v fastboot >/dev/null || dur "fastboot yok (sudo ./scripts/hazirla.sh ya da Android Platform-Tools)"

# fastboot getvar çıktısı stderr'e "anahtar: değer" olarak yazılır
getvar() { fastboot getvar "$1" 2>&1 | sed -n "s/^$1: *//p" | head -n1 | tr -d '\r'; }

# --- 1. Tek cihaz
SAYI=$(fastboot devices | grep -c 'fastboot' || true)
[ "$SAYI" -eq 1 ] || dur "fastboot kipinde tam olarak 1 telefon bağlı olmalı (bulunan: $SAYI)"

# --- 2. Ürün ve model
URUN=$(getvar product)
case "$URUN" in
    enchilada) BEKLENEN="enchilada" ;;
    fajita) BEKLENEN="fajita" ;;
    beryllium) BEKLENEN="beryllium-tianma beryllium-ebbg" ;;
    *) dur "Bu telefon ($URUN) desteklenmiyor. Desteklenenler: OnePlus 6 (enchilada), 6T (fajita), Poco F1 (beryllium)" ;;
esac
if [ -z "$MODEL" ]; then
    MODEL=${BEKLENEN%% *}
    [ "$URUN" = beryllium ] && echo "Not: Poco F1 için beryllium-tianma seçildi; dokunmatik çalışmazsa --model beryllium-ebbg ile yeniden yazın."
fi
case " $BEKLENEN " in
    *" $MODEL "*) ;;
    *) dur "--model $MODEL bu telefonla ($URUN) uyuşmuyor. Uygun: $BEKLENEN" ;;
esac

# --- 3. Önyükleyici kilidi
KILIT=$(getvar unlocked)
[ "$KILIT" = "yes" ] || dur "Önyükleyici kilitli (unlocked: ${KILIT:-?}). cihazlar/sdm845/KURULUM.md, Hazırlık 2. adım."

# --- 4. İmajlar ve SHA256
BOOT="pardusm-sdm845-boot-$MODEL.img"
KOK="pardusm-sdm845-rootfs.simg"
for f in "$BOOT" "$KOK" SHA256SUMS; do
    [ -f "$CIKTI/$f" ] || dur "$CIKTI/$f yok (önce: sudo ./build.sh sdm845)"
done
( cd "$CIKTI" && grep -E " ($BOOT|$KOK)\$" SHA256SUMS | sha256sum -c --quiet - ) \
    || dur "SHA256 tutmadı: imaj bozuk ya da değiştirilmiş"
[ "$(cd "$CIKTI" && grep -cE " ($BOOT|$KOK)\$" SHA256SUMS)" -eq 2 ] \
    || dur "SHA256SUMS içinde $BOOT ve $KOK kayıtları yok"

# --- 5. A/B yuvası
YUVA=$(getvar slot-count)
KOMUTLAR=()
if [ -n "$YUVA" ] && [ "$YUVA" -ge 2 ] 2>/dev/null; then
    KOMUTLAR+=("--set-active=a")
fi
KOMUTLAR+=("flash boot $CIKTI/$BOOT" "erase userdata" "-S 100M flash userdata $CIKTI/$KOK" "erase dtbo" "reboot")

echo
echo "Telefon: $URUN   Model: $MODEL   A/B yuva sayısı: ${YUVA:-yok}"
echo "Çalıştırılacak komutlar:"
for k in "${KOMUTLAR[@]}"; do echo "  fastboot $k"; done
if [ $DENEME -eq 1 ]; then
    echo "(--deneme: hiçbir şey yazılmadı)"
    exit 0
fi

echo
echo "!!! Bu işlem telefondaki Android'i ve BÜTÜN verileri SİLER. Geri dönüş için"
echo "!!! üreticinin kurtarma paketi gerekir (KURULUM.md, 'Android'e geri dönüş')."
printf 'Onaylamak için model adını yazın (%s): ' "$MODEL"
read -r ONAY
[ "$ONAY" = "$MODEL" ] || dur "Onay verilmedi, hiçbir şey yazılmadı."

for k in "${KOMUTLAR[@]}"; do
    echo ">> fastboot $k"
    # shellcheck disable=SC2086  # komut sözcüklerine bölünmeli
    fastboot $k
done
echo "Bitti. İlk açılış uzun sürebilir. Kullanıcı: pardus, PIN: 147147 (hemen değiştirin)."
