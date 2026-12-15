#!/bin/bash
# scripts/telefona-yaz.sh güvenlik denetimlerinin testi. Gerçek fastboot
# ÇAĞRILMAZ: PATH'e sahte bir fastboot konur; yazma komutları yalnızca
# günlüğe kaydedilir.
set -uo pipefail
KOK="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
GECTI=0; KALDI=0
dogrula() { local ad="$1"; shift
    if "$@"; then echo "  [GEÇTİ] $ad"; GECTI=$((GECTI+1)); else echo "  [KALDI] $ad"; KALDI=$((KALDI+1)); fi; }

mkdir -p "$T/bin" "$T/cikti"
cat > "$T/bin/fastboot" <<'SAHTE'
#!/bin/bash
# Sahte fastboot: davranış ortam değişkenleriyle belirlenir
SERI_ARG=()
if [ "${1:-}" = "-s" ]; then
    SERI_ARG=(-s "${2:-}")
    shift 2
fi
case "${1:-}" in
    devices) for ((i = 0; i < ${SAHTE_CIHAZ:-1}; i++)); do printf 'SERI%s\tfastboot\n' "$i"; done ;;
    getvar)
        case "${2:-}" in
            product) echo "product: ${SAHTE_URUN:-enchilada}" >&2 ;;
            unlocked) echo "unlocked: ${SAHTE_KILIT:-yes}" >&2 ;;
            slot-count) [ -n "${SAHTE_YUVA:-}" ] && echo "slot-count: $SAHTE_YUVA" >&2 ;;
        esac
        echo "Finished. Total time: 0.001s" >&2 ;;
    flash)
        [ "$#" -eq 3 ] || { echo "ARG_BOLUNME($#): $*" >> "$SAHTE_GUNLUK"; exit 1; }
        echo "${SERI_ARG[*]} $*" >> "$SAHTE_GUNLUK" ;;
    -S)
        [ "$#" -eq 5 ] || { echo "ARG_BOLUNME($#): $*" >> "$SAHTE_GUNLUK"; exit 1; }
        echo "${SERI_ARG[*]} $*" >> "$SAHTE_GUNLUK" ;;
    *) echo "${SERI_ARG[*]} $*" >> "$SAHTE_GUNLUK" ;;
esac
SAHTE
chmod +x "$T/bin/fastboot"
for m in enchilada fajita beryllium-tianma beryllium-ebbg; do echo "boot $m" > "$T/cikti/pardusm-sdm845-boot-$m.img"; done
echo "kök" > "$T/cikti/pardusm-sdm845-rootfs.simg"
( cd "$T/cikti" && sha256sum -- *.img *.simg > SHA256SUMS )

calistir() { # ortam... -- argümanlar ; çıktı $T/cikis, kod $T/kod; stdin: $ONAY
    : > "$T/gunluk"
    env PATH="$T/bin:$PATH" SAHTE_GUNLUK="$T/gunluk" "$@" \
        bash "$KOK/scripts/telefona-yaz.sh" --cikti "$T/cikti" < <(printf '%s\n' "${ONAY:-}") > "$T/cikis" 2>&1
    echo $? > "$T/kod"
}
kod() { [ "$(cat "$T/kod")" = "$1" ]; }
yazilmadi() { [ ! -s "$T/gunluk" ]; }

echo "== telefona-yaz.sh"
ONAY="" calistir SAHTE_CIHAZ=0
dogrula "cihaz yoksa durur" kod 1
ONAY="" calistir SAHTE_CIHAZ=2
dogrula "iki cihaz bağlıysa durur" kod 1
ONAY="" calistir SAHTE_URUN=sargo
dogrula "desteklenmeyen telefonda durur" kod 1
ONAY="" calistir SAHTE_URUN=fajita
dogrula "OnePlus 6T'ye 6T imajı seçilir" grep -q "boot-fajita.img" "$T/cikis"
ONAY="" calistir SAHTE_KILIT=no
dogrula "kilitli önyükleyicide durur" kod 1
dogrula "kilitliyken hiçbir şey yazılmaz" yazilmadi

# Yanlış model: OnePlus 6'ya Poco F1 imajı
: > "$T/gunluk"
env PATH="$T/bin:$PATH" SAHTE_GUNLUK="$T/gunluk" SAHTE_URUN=enchilada \
    bash "$KOK/scripts/telefona-yaz.sh" --cikti "$T/cikti" --model beryllium-ebbg < /dev/null > "$T/cikis" 2>&1
dogrula "yanlış model reddedilir" grep -q "uyuşmuyor" "$T/cikis"
dogrula "yanlış modelde hiçbir şey yazılmaz" yazilmadi

# Deneme kipi
: > "$T/gunluk"
env PATH="$T/bin:$PATH" SAHTE_GUNLUK="$T/gunluk" SAHTE_URUN=enchilada SAHTE_YUVA=2 \
    bash "$KOK/scripts/telefona-yaz.sh" --cikti "$T/cikti" --deneme < /dev/null > "$T/cikis" 2>&1
dogrula "--deneme hiçbir şey yazmaz" yazilmadi
dogrula "--deneme A/B yuvasını gösterir" grep -q "set-active=a" "$T/cikis"

# Yanlış onay
ONAY="evet" calistir SAHTE_URUN=enchilada
dogrula "model adı yazılmazsa durur" kod 1
dogrula "onaysız hiçbir şey yazılmaz" yazilmadi

# Doğru onay, A/B'li OnePlus 6
ONAY="enchilada" calistir SAHTE_URUN=enchilada SAHTE_YUVA=2
dogrula "doğru onayla başarılı" kod 0
dogrula "komut sırası ve seri kilidi doğru" diff <(printf '%s\n' \
    "-s SERI0 --set-active=a" \
    "-s SERI0 flash boot $T/cikti/pardusm-sdm845-boot-enchilada.img" \
    "-s SERI0 erase userdata" \
    "-s SERI0 -S 100M flash userdata $T/cikti/pardusm-sdm845-rootfs.simg" \
    "-s SERI0 erase dtbo" \
    "-s SERI0 reboot") "$T/gunluk"

# Poco F1: A/B yok, varsayılan tianma
ONAY="beryllium-tianma" calistir SAHTE_URUN=beryllium
dogrula "Poco F1'de tianma imajı yazılır" grep -q "boot-beryllium-tianma.img" "$T/gunluk"
dogrula "A/B'siz cihazda set-active yok" bash -c '! grep -q set-active "$1"' _ "$T/gunluk"

# Boşluklu yol: tırnaklama bozulursa fastboot argümanı bölünür (imaj bozulmadan önce kopyalanır)
mkdir -p "$T/bosluklu yol"
cp "$T/cikti"/* "$T/bosluklu yol/"
: > "$T/gunluk"
env PATH="$T/bin:$PATH" SAHTE_GUNLUK="$T/gunluk" SAHTE_URUN=enchilada \
    bash "$KOK/scripts/telefona-yaz.sh" --cikti "$T/bosluklu yol" < <(printf 'enchilada\n') > "$T/cikis" 2>&1
echo $? > "$T/kod"
dogrula "boşluklu yolda başarılı" kod 0
dogrula "boşluklu yolda argüman bölünmedi" grep -qF -- "-s SERI0 flash boot $T/bosluklu yol/pardusm-sdm845-boot-enchilada.img" "$T/gunluk"

# Eksik SHA256SUMS
rm -f "$T/bosluklu yol/SHA256SUMS"
: > "$T/gunluk"
env PATH="$T/bin:$PATH" SAHTE_GUNLUK="$T/gunluk" SAHTE_URUN=enchilada \
    bash "$KOK/scripts/telefona-yaz.sh" --cikti "$T/bosluklu yol" < <(printf 'enchilada\n') > "$T/cikis" 2>&1
echo $? > "$T/kod"
dogrula "eksik SHA256SUMS reddedilir" kod 1
dogrula "eksik SHA256SUMS'ta yazılmaz" yazilmadi

# Bozuk imaj
echo "bozuk" >> "$T/cikti/pardusm-sdm845-rootfs.simg"
ONAY="enchilada" calistir SAHTE_URUN=enchilada
dogrula "SHA256 tutmazsa durur" kod 1
dogrula "bozuk imaj yazılmaz" yazilmadi

echo "SONUÇ: $GECTI geçti, $KALDI kaldı"
[ "$KALDI" -eq 0 ]
