#!/bin/bash
# Derlenmiş bir imajın Türkçe yerelleştirmesini denetler: sistem dili, klavye,
# ekran klavyesi (squeekboard) Türkçe düzeni, Phosh ve temel uygulamaların
# Türkçe çevirileri, yazım denetimi sözlüğü.
# Kullanım: sudo ./scripts/turkce-denetle.sh <kök-dizin | kök-imaj.img>
set -uo pipefail
HEDEF="${1:?kök dizin ya da .img dosyası}"
BAGLANDI=""
GECICI_K=""
ESLEME=""
LOOP=""
temizle() {
    [ -z "$BAGLANDI" ] || umount "$BAGLANDI" 2>/dev/null || true
    [ -z "$GECICI_K" ] || rmdir "$GECICI_K" 2>/dev/null || true
    [ -z "$ESLEME" ] || cryptsetup close "$ESLEME" 2>/dev/null || true
    [ -z "$LOOP" ] || losetup -d "$LOOP" 2>/dev/null || true
}
if [ -f "$HEDEF" ]; then
    trap temizle EXIT
    K=$(mktemp -d)
    GECICI_K="$K"
    AYGIT="$HEDEF"; SECENEK=loop,ro
    if [ "$(blkid -o value -s PTTYPE "$HEDEF" 2>/dev/null || true)" = "gpt" ]; then
        # GPT disk imajı (ör. amd64-uefi): 2. bölüm kök dosya sistemidir
        LOOP=$(losetup -fP --show --read-only "$HEDEF") || { echo "HATA: GPT imaj loop'a bağlanamadı"; exit 1; }
        udevadm settle 2>/dev/null || sleep 1
        [ -b "${LOOP}p2" ] || { echo "HATA: GPT imajda 2. bölüm (${LOOP}p2) yok"; exit 1; }
        AYGIT="${LOOP}p2"; SECENEK=ro
    fi
    if [ "$(head -c 4 "$AYGIT" | tr -d '\0')" = "LUKS" ]; then
        # Şifreli imaj (PARDUSM_SIFRELI=1): varsayılan parolayla salt okunur aç
        KOK="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
        PAROLA="$(sed -n 's/^PAROLA=//p' "$KOK/config/pardusm.conf" | tr -d '"')"
        ESLEME="pardusm_denetim_$$"
        printf '%s' "$PAROLA" | cryptsetup open --readonly --key-file=- "$AYGIT" "$ESLEME" \
            || { echo "HATA: şifreli imaj açılamadı"; exit 1; }
        AYGIT="/dev/mapper/$ESLEME"; SECENEK=ro
    fi
    mount -o "$SECENEK" "$AYGIT" "$K" || { echo "HATA: $HEDEF bağlanamadı"; exit 1; }
    BAGLANDI="$K"
else
    K="$HEDEF"
fi
[ -d "$K/usr" ] || { echo "HATA: $K bir kök dosya sistemi değil"; exit 1; }

GECTI=0; KALDI=0; UYARI=0
gec()   { echo "  [GEÇTİ] $1"; GECTI=$((GECTI+1)); }
kal()   { echo "  [KALDI] $1"; KALDI=$((KALDI+1)); }
uyar()  { echo "  [UYARI] $1"; UYARI=$((UYARI+1)); }
denetle() { local ad="$1"; shift; if "$@" >/dev/null 2>&1; then gec "$ad"; else kal "$ad"; fi; }

echo "== Sistem dili ve klavye"
denetle "LANG=tr_TR.UTF-8 (/etc/default/locale)" grep -q '^LANG="\?tr_TR.UTF-8' "$K/etc/default/locale"
denetle "tr_TR.UTF-8 yerel ayarı üretilmiş" grep -q '^tr_TR.UTF-8' "$K/etc/locale.gen"
denetle "konsol klavyesi tr (/etc/default/keyboard)" grep -q '^XKBLAYOUT="\?tr' "$K/etc/default/keyboard"
denetle "saat dilimi Europe/Istanbul" bash -c '[ "$(readlink "$1/etc/localtime")" = /usr/share/zoneinfo/Europe/Istanbul ]' _ "$K"
denetle "GNOME giriş kaynağı xkb tr" grep -rqs "sources=\\[('xkb', 'tr')\\]" "$K/usr/share/glib-2.0/schemas/"

echo "== Ekran klavyesi (squeekboard)"
SQ=$(ls "$K"/usr/bin/squeekboard 2>/dev/null)
if [ -z "$SQ" ]; then
    kal "squeekboard kurulu"
elif ls "$K"/usr/share/squeekboard/keyboards/*/tr.yaml >/dev/null 2>&1 \
     || ls "$K"/usr/share/squeekboard/keyboards/tr.yaml >/dev/null 2>&1; then
    gec "squeekboard Türkçe düzeni (dosya)"
elif [ "$(grep -a -o 'ğ' "$SQ" | wc -l)" -gt 0 ] && [ "$(grep -a -o 'ı' "$SQ" | wc -l)" -gt 0 ]; then
    # Düzenler (YAML) ikiliye gömülüdür; dosya adı kalmaz. Türkçeye özgü
    # harflerin bulunması düzenin varlığına işarettir; kesin doğrulama
    # QEMU'da klavyenin ekran görüntüsüyle yapılır.
    gec "squeekboard Türkçe harfleri içeren düzen (ikiliye gömülü)"
else
    kal "squeekboard Türkçe düzeni bulunamadı (xkb 'tr' için yedek düzen kullanılır)"
fi

echo "== Çeviriler (tr .mo dosyaları)"
for alan in phosh gnome-control-center-2.0 calls purism-chatty gnome-contacts epiphany \
            gnome-software gnome-clocks gnome-weather gnome-calculator gnome-text-editor \
            gnome-maps gnome-calendar loupe papers \
            geary portfolio clapper amberol SoundRecorder kgx snapshot; do
    if ls "$K/usr/share/locale/tr/LC_MESSAGES/$alan.mo" >/dev/null 2>&1; then
        gec "çeviri: $alan"
    # Bazı uygulamaların çeviri alanı uygulama kimliğidir (ör. org.gnome.Weather)
    # (önce adı ".<alan>.mo" ile bitene bakılır: "*weather*" libgweather'ı da tutar)
    elif benzer=$( { find "$K/usr/share/locale/tr/LC_MESSAGES/" -iname "*.${alan#gnome-}.mo"
                     find "$K/usr/share/locale/tr/LC_MESSAGES/" -iname "*${alan#gnome-}*.mo"; } 2>/dev/null | head -n1) \
            && [ -n "$benzer" ]; then
        gec "çeviri: $alan (benzer adla: ${benzer##*/})"
    else
        uyar "çeviri yok: $alan (uygulama kurulu değil ya da Türkçe çevirisi yok)"
    fi
done
denetle "phosh Türkçe çevirisi (zorunlu)" test -f "$K/usr/share/locale/tr/LC_MESSAGES/phosh.mo"

echo "== Yazım denetimi"
denetle "hunspell tr_TR sözlüğü" bash -c 'ls "$1"/usr/share/hunspell/tr_TR.dic "$1"/usr/share/hunspell/tr-TR.dic 2>/dev/null | grep -q .' _ "$K"

echo "SONUÇ: $GECTI geçti, $KALDI kaldı, $UYARI uyarı"
[ "$KALDI" -eq 0 ]
