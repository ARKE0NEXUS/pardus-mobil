#!/bin/bash
# cihaz.yaml şema doğrulama ve altın dosya üretimi testleri (CK1.03, CK1.04, CK1.13).
# Kullanım: ./tests/cihaz-test.sh
set -uo pipefail
KOK="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
URET="$KOK/scripts/cihaz-uret.py"
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT

GECTI=0; KALDI=0
dogrula() { local ad="$1"; shift
    if "$@"; then echo "  [GEÇTİ] $ad"; GECTI=$((GECTI+1)); else echo "  [KALDI] $ad"; KALDI=$((KALDI+1)); fi; }

echo "== cihaz.yaml şema ve altın dosya testleri"
dogrula "JSON şema geçerli JSON" python3 -c 'import json,sys; json.load(open(sys.argv[1], encoding="utf-8"))' "$KOK/docs/sema/cihaz.schema.json"
dogrula "bütün cihazlar/*/cihaz.yaml geçerli" python3 "$URET" --dogrula-hepsi >/dev/null

# Her cihaz.yaml'dan üretilen cihaz.conf, mevcut cihaz.conf değişkenleriyle birebir uyuşmalı
for y in "$KOK"/cihazlar/*/cihaz.yaml; do
    d="$(dirname "$y")"
    kod="$(basename "$d")"
    python3 "$URET" --uret-conf "$y" > "$T/$kod.conf"
    dogrula "$kod: üretilen cihaz.conf mevcut cihaz.conf ile eşleşiyor" bash -c '
        # shellcheck disable=SC1090
        mevcut=$(bash -c "source \"\$1\"; printf \"%s|%s|%s|%s|%s\" \"\$CIHAZ_ADI\" \"\${MIMARI:-arm64}\" \"\$CIKTI_TURU\" \"\$CIHAZ_PAKETLERI\" \"\${CEKIRDEK_KOMUT:-}\"" _ "$1")
        uretilen=$(bash -c "source \"\$1\"; printf \"%s|%s|%s|%s|%s\" \"\$CIHAZ_ADI\" \"\${MIMARI:-arm64}\" \"\$CIKTI_TURU\" \"\$CIHAZ_PAKETLERI\" \"\${CEKIRDEK_KOMUT:-}\"" _ "$2")
        [ "$mevcut" = "$uretilen" ]
    ' _ "$d/cihaz.conf" "$T/$kod.conf"
done

# Altın dosya: sdm845.yaml -> sdm845.conf model tablosu ve mkbootimg parametreleri birebir aynı
python3 "$URET" --uret-boot-tablo "$KOK/cihazlar/sdm845/cihaz.yaml" > "$T/sdm845.conf"
norm() { awk '!/^\s*($|#([^@]|$))/{$1=$1; print}' "$1"; }
dogrula "sdm845: üretilen boot tablosu mevcut sdm845.conf ile birebir aynı" \
    diff -u <(norm "$KOK/paketler/pardusm-cihaz-sdm845/usr/share/pardusm/cihazlar/sdm845.conf") <(norm "$T/sdm845.conf")

# phoc ve özet üretimi
dogrula "qemu: phoc ayarı üretildi (720x1440 scale=2)" bash -c 'python3 "$1" --uret-phoc "$2" | grep -q "mode = 720x1440"' _ "$URET" "$KOK/cihazlar/qemu/cihaz.yaml"
dogrula "özet tablosu tüm cihazları içerir" bash -c 'o=$(python3 "$1" --uret-ozet); grep -q "sdm845" <<< "$o" && grep -q "amd64-uefi" <<< "$o"' _ "$URET"

# Olumsuz testler: bozuk/eksik YAML reddedilmeli
cat > "$T/eksik.yaml" <<'EOF'
sema_surumu: 1
ad: "Eksik"
EOF
dogrula "zorunlu alan eksikse reddedilir" bash -c '! python3 "$1" --dogrula "$2" >/dev/null 2>&1' _ "$URET" "$T/eksik.yaml"

sed 's/^mimari: arm64$/mimari: mips/' "$KOK/cihazlar/qemu/cihaz.yaml" > "$T/yanlis-mimari.yaml"
dogrula "geçersiz mimari reddedilir" bash -c '! python3 "$1" --dogrula "$2" >/dev/null 2>&1' _ "$URET" "$T/yanlis-mimari.yaml"

sed 's/^sema_surumu: 1$/sema_surumu: 2/' "$KOK/cihazlar/qemu/cihaz.yaml" > "$T/yanlis-sema.yaml"
dogrula "desteklenmeyen şema sürümü reddedilir" bash -c '! python3 "$1" --dogrula "$2" >/dev/null 2>&1' _ "$URET" "$T/yanlis-sema.yaml"

echo "SONUÇ: $GECTI geçti, $KALDI kaldı"
[ "$KALDI" -eq 0 ]
