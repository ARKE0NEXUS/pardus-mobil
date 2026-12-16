#!/bin/bash
# Verifies Turkish system localization, console/OSK keymaps, desktop app .mo
# catalogs, and hunspell dictionary inside a built rootfs or disk/ext4 image.
# Usage: sudo ./scripts/check-locale.sh <rootfs-dir | image.img>
set -uo pipefail
TARGET="${1:?rootfs directory or image file is required}"
MOUNTED=""
TMP_MNT=""
LUKS_MAP=""
LOOP_DEV=""
cleanup() {
    [ -z "$MOUNTED" ] || umount "$MOUNTED" 2>/dev/null || true
    [ -z "$TMP_MNT" ] || rmdir "$TMP_MNT" 2>/dev/null || true
    [ -z "$LUKS_MAP" ] || cryptsetup close "$LUKS_MAP" 2>/dev/null || true
    [ -z "$LOOP_DEV" ] || losetup -d "$LOOP_DEV" 2>/dev/null || true
}

if [ -f "$TARGET" ]; then
    trap cleanup EXIT
    MNT=$(mktemp -d)
    TMP_MNT="$MNT"
    DEV="$TARGET"
    OPTS="loop,ro"
    if [ "$(blkid -o value -s PTTYPE "$TARGET" 2>/dev/null || true)" = "gpt" ]; then
        LOOP_DEV=$(losetup -fP --show --read-only "$TARGET") || { echo "ERROR: failed to loop-attach GPT image" >&2; exit 1; }
        udevadm settle 2>/dev/null || sleep 1
        [ -b "${LOOP_DEV}p2" ] || { echo "ERROR: GPT partition 2 (${LOOP_DEV}p2) missing" >&2; exit 1; }
        DEV="${LOOP_DEV}p2"
        OPTS="ro"
    fi
    if [ "$(head -c 4 "$DEV" | tr -d '\0')" = "LUKS" ]; then
        ROOT_DIR="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
        PASS="$(sed -n 's/^PAROLA=//p' "$ROOT_DIR/config/pardusm.conf" | tr -d '"')"
        LUKS_MAP="pardusm_locale_check_$$"
        printf '%s' "$PASS" | cryptsetup open --readonly --key-file=- "$DEV" "$LUKS_MAP" \
            || { echo "ERROR: could not open encrypted root image" >&2; exit 1; }
        DEV="/dev/mapper/$LUKS_MAP"
        OPTS="ro"
    fi
    mount -o "$OPTS" "$DEV" "$MNT" || { echo "ERROR: failed to mount $TARGET" >&2; exit 1; }
    MOUNTED="$MNT"
else
    MNT="$TARGET"
fi
[ -d "$MNT/usr" ] || { echo "ERROR: $MNT is not a valid root filesystem" >&2; exit 1; }

PASS=0; FAIL=0; WARN=0
ok()   { echo "  [PASS] $1"; PASS=$((PASS+1)); }
fail() { echo "  [FAIL] $1"; FAIL=$((FAIL+1)); }
warn() { echo "  [WARN] $1"; WARN=$((WARN+1)); }
check() { local label="$1"; shift; if "$@" >/dev/null 2>&1; then ok "$label"; else fail "$label"; fi; }

echo "== System locale and keyboard"
check "LANG=tr_TR.UTF-8 (/etc/default/locale)" grep -q '^LANG="\?tr_TR.UTF-8' "$MNT/etc/default/locale"
check "tr_TR.UTF-8 enabled in locale.gen" grep -q '^tr_TR.UTF-8' "$MNT/etc/locale.gen"
check "console keyboard tr (/etc/default/keyboard)" grep -q '^XKBLAYOUT="\?tr' "$MNT/etc/default/keyboard"
check "timezone Europe/Istanbul" bash -c '[ "$(readlink "$1/etc/localtime")" = /usr/share/zoneinfo/Europe/Istanbul ]' _ "$MNT"
check "GNOME input source xkb tr" grep -rqs "sources=\\[('xkb', 'tr')\\]" "$MNT/usr/share/glib-2.0/schemas/"

echo "== On-screen keyboard (squeekboard)"
SQ=$(ls "$MNT"/usr/bin/squeekboard 2>/dev/null)
if [ -z "$SQ" ]; then
    fail "squeekboard installed"
elif ls "$MNT"/usr/share/squeekboard/keyboards/*/tr.yaml >/dev/null 2>&1 \
     || ls "$MNT"/usr/share/squeekboard/keyboards/tr.yaml >/dev/null 2>&1; then
    ok "squeekboard Turkish layout file"
elif [ "$(grep -a -o 'ğ' "$SQ" | wc -l)" -gt 0 ] && [ "$(grep -a -o 'ı' "$SQ" | wc -l)" -gt 0 ]; then
    ok "squeekboard embedded Turkish layout (ğ/ı glyphs present in binary)"
else
    fail "squeekboard Turkish layout missing"
fi

echo "== Translations (tr .mo catalogs)"
for domain in phosh gnome-control-center-2.0 calls purism-chatty gnome-contacts epiphany \
              gnome-software gnome-clocks gnome-weather gnome-calculator gnome-text-editor \
              gnome-maps gnome-calendar loupe papers \
              geary portfolio clapper amberol SoundRecorder kgx snapshot; do
    if ls "$MNT/usr/share/locale/tr/LC_MESSAGES/$domain.mo" >/dev/null 2>&1; then
        ok "translation: $domain"
    elif similar=$( { find "$MNT/usr/share/locale/tr/LC_MESSAGES/" -iname "*.${domain#gnome-}.mo"
                      find "$MNT/usr/share/locale/tr/LC_MESSAGES/" -iname "*${domain#gnome-}*.mo"; } 2>/dev/null | head -n1) \
            && [ -n "$similar" ]; then
        ok "translation: $domain (${similar##*/})"
    else
        warn "missing translation: $domain (not installed or untranslated upstream)"
    fi
done
check "phosh Turkish translation (required)" test -f "$MNT/usr/share/locale/tr/LC_MESSAGES/phosh.mo"

echo "== Spellcheck"
check "hunspell tr_TR dictionary" bash -c 'ls "$1"/usr/share/hunspell/tr_TR.dic "$1"/usr/share/hunspell/tr-TR.dic 2>/dev/null | grep -q .' _ "$MNT"

echo "RESULT: $PASS passed, $FAIL failed, $WARN warnings"
[ "$FAIL" -eq 0 ]
