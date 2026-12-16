#!/bin/bash
# Boots a Pardus Mobil QEMU image headlessly (snapshot mode) and verifies the
# serial telemetry line emitted by pardusm-durum.service.
#
# Usage: ./scripts/qemu-test.sh
#        ./scripts/qemu-test.sh --evaluate <serial.log>
# Env:   PARDUSM_TEST_TIMEOUT (sec, default 1200), PARDUSM_RAM (MiB, default 1536)
set -euo pipefail
DEVICE="${PARDUSM_DEVICE:-${PARDUSM_CIHAZ:-qemu}}"
OUT_DIR="${PARDUSM_OUT:-${PARDUSM_CIKTI:-/srv/pardusm/cikti}}/$DEVICE"
IMG="$OUT_DIR/pardusm-$DEVICE-rootfs.img"
TIMEOUT_SEC="${PARDUSM_TEST_TIMEOUT:-${PARDUSM_TEST_SURE:-1200}}"
LOG_FILE="$OUT_DIR/test-seri.log"
EVAL_LOG=""

if [ "${1:-}" = "--evaluate" ] || [ "${1:-}" = "--degerlendir" ]; then
    EVAL_LOG="${2:?--evaluate SERIAL-LOG is required}"
    LINE=$(grep -a -m1 'PARDUSM-STATUS .*failed=' "$EVAL_LOG" || grep -a -m1 'PARDUSM-STATUS' "$EVAL_LOG" || true)
    [ -n "$LINE" ] || { echo "ERROR: PARDUSM-STATUS line not found in $EVAL_LOG" >&2; tail -n 40 "$EVAL_LOG"; exit 1; }
    START_TS=$(date +%s)
else
    [ -f "$IMG" ] || { echo "Image not found: $IMG (run: sudo ./build.sh $DEVICE)" >&2; exit 1; }
    if [ "$(head -c 4 "$IMG" | tr -d '\0')" = "LUKS" ]; then
        echo "Encrypted image: disk passphrase prompt runs on graphical display (unl0kr); headless test unsupported."
        echo "Run: ./scripts/qemu-screenshots.sh  (or sudo ./scripts/post-build.sh)"
        exit 1
    fi
    ACCEL=(-cpu max)
    if [ "$DEVICE" = qemu-amd64 ]; then
        QEMU_BIN=qemu-system-x86_64
        MACHINE=(-M q35)
        [ "$(uname -m)" = "x86_64" ] && [ -w /dev/kvm ] && ACCEL=(-enable-kvm -cpu host)
    else
        QEMU_BIN=qemu-system-aarch64
        MACHINE=(-M virt)
        [ "$(uname -m)" = "aarch64" ] && [ -w /dev/kvm ] && ACCEL=(-enable-kvm -cpu host)
    fi
    command -v "$QEMU_BIN" >/dev/null || { echo "$QEMU_BIN not found: sudo ./scripts/setup-host.sh" >&2; exit 1; }

    WORK=$(mktemp -d)
    TEST_IMG="$WORK/disk.img"
    cp --sparse=always "$IMG" "$TEST_IMG"
    [ "$(stat -c %s "$TEST_IMG")" -ge $((8 * 1024 * 1024 * 1024)) ] || truncate -s 8G "$TEST_IMG"

    : > "$LOG_FILE"
    "$QEMU_BIN" \
        "${MACHINE[@]}" "${ACCEL[@]}" -smp 4 -m "${PARDUSM_RAM:-1536}" \
        -kernel "$OUT_DIR/vmlinuz" -initrd "$OUT_DIR/initrd.img" \
        -append "$(cat "$OUT_DIR/cmdline.txt")" \
        -drive "if=virtio,format=raw,file=$TEST_IMG,snapshot=on" \
        -netdev user,id=net0 -device virtio-net-pci,netdev=net0 \
        -device virtio-gpu-pci,xres=720,yres=1440 -display none \
        -serial "file:$LOG_FILE" -monitor none -nodefaults &
    QEMU_PID=$!
    trap 'kill "$QEMU_PID" 2>/dev/null || true; sleep 1; kill -9 "$QEMU_PID" 2>/dev/null || true; rm -rf "$WORK"' EXIT

    echo "QEMU started (pid $QEMU_PID), waiting up to ${TIMEOUT_SEC} s. Serial log: $LOG_FILE"
    START_TS=$(date +%s)
    LINE=""
    while :; do
        if ! kill -0 "$QEMU_PID" 2>/dev/null; then
            echo "ERROR: QEMU exited unexpectedly." >&2; tail -n 30 "$LOG_FILE"; exit 1
        fi
        if grep -aq 'PARDUSM-STATUS-END' "$LOG_FILE"; then
            LINE=$(grep -a -m1 'PARDUSM-STATUS .*failed=' "$LOG_FILE" || true)
            [ -n "$LINE" ] && break
        fi
        if [ $(( $(date +%s) - START_TS )) -ge "$TIMEOUT_SEC" ]; then
            echo "ERROR: PARDUSM-STATUS not received within ${TIMEOUT_SEC} s. Tail:" >&2
            tail -n 40 "$LOG_FILE"; exit 1
        fi
        sleep 5
    done
fi

[ -n "$EVAL_LOG" ] || echo "Boot time: $(( $(date +%s) - START_TS )) s"
LINE=${LINE#*PARDUSM-STATUS }
LINE=$(printf '%s' "$LINE" | sed -E 's/\x1b\[[0-9;?!]*[a-zA-Z]//g; s/\x1b\][^\x07\x1b]*(\x07|\x1b\\)//g' | tr -d '\r')
echo "Telemetry: $LINE"

field() { printf '%s\n' "$LINE" | tr ' ' '\n' | sed -n "s/^$1=//p"; }
RESULT=0
expect_eq() {
    local val
    val=$(field "$1")
    if [ "$val" = "$2" ]; then
        printf '  [PASS] %-14s %s\n' "$1" "$val"
    else
        printf '  [FAIL] %-14s %s (expected: %s)\n' "$1" "$val" "$2"
        RESULT=1
    fi
}

if [ -n "$(field session)" ]; then
    case "$(field session)" in
        phosh.service|pardusm-kabuk.service) printf '  [PASS] %-14s %s\n' "session" "$(field session)" ;;
        *) printf '  [FAIL] %-14s %s (expected: phosh.service | pardusm-kabuk.service)\n' "session" "$(field session)"; RESULT=1 ;;
    esac
fi
expect_eq shell active
expect_eq user pardus
expect_eq locale tr_TR.UTF-8
expect_eq shell_locale tr_TR.UTF-8
expect_eq expanded yes
expect_eq failed none

if [ "$(field welcome)" != "none" ]; then
    expect_eq welcome running
fi
if [ -n "$(field firewall)" ] && [ "$(field firewall)" != "none" ]; then
    expect_eq firewall active
    expect_eq firewall_table present
fi
if [ -n "$(field password)" ]; then
    expect_eq password default
fi

if [ "$RESULT" -eq 0 ]; then echo "RESULT: PASS"; else echo "RESULT: FAIL"; fi
exit "$RESULT"
