#!/bin/bash
# Pardus Mobil Merkezi yardımcısının (pardusm-merkez-yardimci) doğrulama
# işlevlerini sınar: PIN ve disk parolası kuralları. Sistem değiştirilmez:
# yalnızca işlev tanımları ayıklanıp çalıştırılır.
set -uo pipefail
KOK="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
Y="$KOK/uygulamalar/pardusm-merkez/veri/pardusm-merkez-yardimci"
GECTI=0; KALDI=0
IS=$(mktemp -d); trap 'rm -rf "$IS"' EXIT
# Yalnızca işlevler (case bloğundan önceki kısım; "set -eu" kalır)
sed -n '1,/^case "\${1:-}" in$/p' "$Y" | sed '$d' > "$IS/islevler.sh"

dene() { # beklenen(0|1) işlev değer açıklama
    local beklenen="$1" islev="$2" deger="$3" aciklama="$4" sonuc
    sh -c ". '$IS/islevler.sh'; $islev \"\$1\"" _ "$deger"; sonuc=$?
    [ "$sonuc" -ne 0 ] && sonuc=1
    if [ "$sonuc" = "$beklenen" ]; then echo "  [GEÇTİ] $aciklama"; GECTI=$((GECTI+1))
    else echo "  [KALDI] $aciklama (çıkış $sonuc, beklenen $beklenen)"; KALDI=$((KALDI+1)); fi
}

echo "== pin_gecerli"
dene 0 pin_gecerli 482913 "6 rakamlı PIN"
dene 0 pin_gecerli 120982041 "9 rakamlı PIN"
dene 1 pin_gecerli 48291 "5 rakam reddedilir"
dene 1 pin_gecerli 1234567890123 "13 rakam reddedilir"
dene 1 pin_gecerli 147147 "varsayılan PIN reddedilir"
dene 1 pin_gecerli 123456 "basit dizi reddedilir"
dene 1 pin_gecerli 000000 "tek rakam tekrarı reddedilir"
dene 1 pin_gecerli 12a456 "harf reddedilir"
dene 1 pin_gecerli "" "boş reddedilir"
echo "== disk_parolasi_gecerli"
dene 0 disk_parolasi_gecerli 482913 "rakamlı disk parolası"
dene 0 disk_parolasi_gecerli 'Kale-2026!' "harf, rakam, noktalama"
dene 1 disk_parolasi_gecerli 12345 "5 karakter reddedilir"
dene 1 disk_parolasi_gecerli 147147 "varsayılan reddedilir"
dene 1 disk_parolasi_gecerli 'şifre123' "Türkçe harf reddedilir (unl0kr us klavyesi)"
dene 1 disk_parolasi_gecerli 'iki kelime' "boşluk reddedilir"

echo "SONUÇ: $GECTI geçti, $KALDI kaldı"
[ "$KALDI" -eq 0 ]
