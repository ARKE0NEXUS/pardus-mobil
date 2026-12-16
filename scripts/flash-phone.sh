#!/bin/bash
# Flashes a built sdm845 Pardus Mobil image to a phone over fastboot.
# WARNING: Erases Android and ALL user data on the target device.
#
# Usage: ./scripts/flash-phone.sh [--model MODEL] [--out DIR] [--dry-run]
#   --model    enchilada | fajita | beryllium-tianma | beryllium-ebbg
#   --out      artifact directory (default: /srv/pardusm/cikti/sdm845)
#   --dry-run  verify device + checksums and print fastboot commands only
set -euo pipefail
OUT_DIR="${PARDUSM_OUT:-${PARDUSM_CIKTI:-/srv/pardusm/cikti}}/sdm845"
MODEL=""
DRY_RUN=0
while [ $# -gt 0 ]; do
    case "$1" in
        --model)          MODEL="${2:?--model MODEL is required}"; shift 2 ;;
        --out|--cikti)    OUT_DIR="${2:?--out DIR is required}"; shift 2 ;;
        --dry-run|--deneme) DRY_RUN=1; shift ;;
        -h|--help|--yardim) sed -n '2,10s/^# \{0,1\}//p' "$0"; exit 0 ;;
        *) echo "Unknown option: $1" >&2; exit 2 ;;
    esac
done

abort() { echo "ABORTED: $*" >&2; exit 1; }
command -v fastboot >/dev/null || abort "fastboot not found (run sudo ./scripts/setup-host.sh)"

getvar() { fastboot -s "$SERIAL" getvar "$1" 2>&1 | sed -n "s/^$1: *//p" | head -n1 | tr -d '\r'; }

mapfile -t DEVICES < <(fastboot devices | awk '$2=="fastboot"{print $1}')
[ "${#DEVICES[@]}" -eq 1 ] || abort "exactly 1 fastboot device must be connected (found: ${#DEVICES[@]})"
SERIAL="${DEVICES[0]}"

PRODUCT=$(getvar product)
case "$PRODUCT" in
    enchilada) ALLOWED="enchilada" ;;
    fajita)    ALLOWED="fajita" ;;
    beryllium) ALLOWED="beryllium-tianma beryllium-ebbg" ;;
    *) abort "unsupported device product: '$PRODUCT' (supported: enchilada, fajita, beryllium)" ;;
esac
if [ -z "$MODEL" ]; then
    MODEL=${ALLOWED%% *}
    [ "$PRODUCT" = beryllium ] && echo "Note: Poco F1 defaulted to beryllium-tianma; pass --model beryllium-ebbg if touch does not respond."
fi
case " $ALLOWED " in
    *" $MODEL "*) ;;
    *) abort "--model $MODEL does not match device product ($PRODUCT). Allowed: $ALLOWED" ;;
esac

UNLOCKED=$(getvar unlocked)
[ "$UNLOCKED" = "yes" ] || abort "bootloader is locked (unlocked: ${UNLOCKED:-?}); see cihazlar/sdm845/KURULUM.md"

BOOT="pardusm-sdm845-boot-$MODEL.img"
ROOT_SIMG="pardusm-sdm845-rootfs.simg"
for f in "$BOOT" "$ROOT_SIMG" SHA256SUMS; do
    [ -f "$OUT_DIR/$f" ] || abort "$OUT_DIR/$f not found (run: sudo ./build.sh sdm845)"
done
for f in "$BOOT" "$ROOT_SIMG"; do
    sum_line=$(awk -v f="$f" 'NF==2 && $2==f {print; c++} END{if(c!=1) exit 1}' "$OUT_DIR/SHA256SUMS") \
        || abort "unique entry for $f not found in SHA256SUMS"
    ( cd "$OUT_DIR" && printf '%s\n' "$sum_line" | sha256sum -c --quiet - ) \
        || abort "SHA256 checksum mismatch for $f (image corrupt or tampered)"
done

SLOTS=$(getvar slot-count)
STEPS=()
if [ -n "$SLOTS" ] && [ "$SLOTS" -ge 2 ] 2>/dev/null; then
    STEPS+=("--set-active=a")
fi
STEPS+=(
    "flash|boot|$OUT_DIR/$BOOT"
    "erase|userdata"
    "-S|100M|flash|userdata|$OUT_DIR/$ROOT_SIMG"
    "erase|dtbo"
    "reboot"
)

echo
echo "Device: $PRODUCT ($SERIAL)   Model: $MODEL   A/B slots: ${SLOTS:-none}"
echo "Planned commands:"
for step in "${STEPS[@]}"; do
    IFS='|' read -r -a args <<< "$step"
    printf '  fastboot'
    printf ' %q' "${args[@]}"
    echo
done
if [ $DRY_RUN -eq 1 ]; then
    echo "(--dry-run: nothing flashed)"
    exit 0
fi

echo
echo "!!! WARNING: This will ERASE Android and ALL data on the phone."
printf 'Type the model name to confirm (%s): ' "$MODEL"
read -r CONFIRM
[ "$CONFIRM" = "$MODEL" ] || abort "confirmation mismatch; aborted."

for step in "${STEPS[@]}"; do
    IFS='|' read -r -a args <<< "$step"
    echo ">> fastboot -s $SERIAL ${args[*]}"
    fastboot -s "$SERIAL" "${args[@]}"
done
echo "Done. First boot may take a couple of minutes. Default user: pardus, PIN: 147147 (change immediately)."
