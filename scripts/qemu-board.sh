#!/bin/bash
# Verifies adaptive large-screen landscape layout (1920x1080 smart board / tablet)
# of pardusm-kabuk in QEMU snapshot mode.
# Usage: ./scripts/qemu-board.sh [output-dir]
set -euo pipefail
ROOT_DIR="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
DEVICE="${PARDUSM_DEVICE:-${PARDUSM_CIHAZ:-qemu}}"
OUT_DIR="${PARDUSM_OUT:-${PARDUSM_CIKTI:-/srv/pardusm/cikti}}/$DEVICE"
IMG="$OUT_DIR/pardusm-$DEVICE-rootfs.img"
TARGET_DIR="${1:-$ROOT_DIR/tanitim/ekranlar}"
TIMEOUT_SEC="${PARDUSM_TEST_TIMEOUT:-${PARDUSM_TEST_SURE:-1200}}"
WIDTH="${PARDUSM_BOARD_WIDTH:-${PARDUSM_TAHTA_GEN:-1920}}"
HEIGHT="${PARDUSM_BOARD_HEIGHT:-${PARDUSM_TAHTA_YUK:-1080}}"
PM_USER="$(sed -n 's/^KULLANICI=//p' "$ROOT_DIR/config/pardusm.conf" | tr -d '"' || true)"
PM_USER="${PM_USER:-pardus}"

[ -f "$IMG" ] || { echo "Image not found: $IMG (run: sudo ./build.sh $DEVICE)" >&2; exit 1; }
if [ "$(head -c 4 "$IMG" | tr -d '\0')" = "LUKS" ]; then
    echo "Encrypted image: smart-board test runs on unencrypted images only (skipped)"
    exit 0
fi

WORK=$(mktemp -d)
QMP_SOCK="$WORK/qmp.sock"
QGA_SOCK="$WORK/qga.sock"
SERIAL_LOG="$OUT_DIR/board-serial.log"
mkdir -p "$TARGET_DIR"
: > "$SERIAL_LOG"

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

"$QEMU_BIN" \
    "${MACHINE[@]}" "${ACCEL[@]}" -smp 4 -m "${PARDUSM_RAM:-1536}" \
    -kernel "$OUT_DIR/vmlinuz" -initrd "$OUT_DIR/initrd.img" \
    -append "$(cat "$OUT_DIR/cmdline.txt")" \
    -drive "if=virtio,format=raw,file=$IMG,snapshot=on" \
    -netdev user,id=net0 -device virtio-net-pci,netdev=net0 \
    -device "virtio-gpu-pci,xres=$WIDTH,yres=$HEIGHT" -display none \
    -device virtio-keyboard-pci -device virtio-tablet-pci \
    -device virtio-serial-pci \
    -chardev "socket,path=$QGA_SOCK,server=on,wait=off,id=qga0" \
    -device virtserialport,chardev=qga0,name=org.qemu.guest_agent.0 \
    -serial "file:$SERIAL_LOG" -qmp "unix:$QMP_SOCK,server,nowait" -nodefaults &
QEMU_PID=$!
trap 'kill $QEMU_PID 2>/dev/null || true; sleep 1; kill -9 $QEMU_PID 2>/dev/null || true; rm -rf "$WORK"' EXIT

echo "QEMU (${WIDTH}x${HEIGHT}) started (pid $QEMU_PID); waiting for system boot..."
START_TS=$(date +%s)
until grep -aq 'PARDUSM-STATUS .*PARDUSM-STATUS-END' "$SERIAL_LOG" || grep -aq 'PARDUSM-STATUS .*failed=' "$SERIAL_LOG"; do
    kill -0 "$QEMU_PID" 2>/dev/null || { echo "ERROR: QEMU exited"; tail -n 30 "$SERIAL_LOG"; exit 1; }
    [ $(( $(date +%s) - START_TS )) -lt "$TIMEOUT_SEC" ] || { echo "ERROR: boot timeout"; exit 1; }
    sleep 5
done

python3 - "$QMP_SOCK" "$WORK" "$TARGET_DIR" "$QGA_SOCK" "$PM_USER" "$ROOT_DIR/scripts" "$WIDTH" "$HEIGHT" <<'PY'
import os
import sys
import time

qmp_path, work_dir, target_dir, qga_path, user, scripts_dir, width, height = sys.argv[1:9]
sys.path.insert(0, scripts_dir)
from qemu_qmp import Qga, Qmp, brightness, diff  # noqa: E402

qmp = Qmp(qmp_path, work_dir)
qga = Qga(qga_path)
PIN = "258369"


def guest_sh(cmd, timeout=60):
    res = qga.run(cmd, timeout)
    return (res[0], res[1].strip()) if res else (-1, "")


def query_log(pattern, since_ts):
    return guest_sh(f"journalctl -b --since @{since_ts} -o cat -t pardusm-kabuk | grep -a '{pattern}' | tail -n 1")[1]


def wait_log(pattern, since_ts, limit):
    deadline = time.time() + limit
    while time.time() < deadline:
        line = query_log(pattern, since_ts)
        if line:
            return line
        time.sleep(3)
    return ""


try:
    for _ in range(24):
        if qga.ready():
            break
        time.sleep(5)
    else:
        print("ERROR: qemu-guest-agent unresponsive", flush=True)
        sys.exit(2)

    pw_rc, _ = guest_sh(f"printf '%s:%s\\n' {user} {PIN} | chpasswd")
    print(f"  chpasswd rc={pw_rc}", flush=True)
    guest_sh(
        f"su - {user} -c '"
        "export XDG_RUNTIME_DIR=/run/user/$(id -u) DBUS_SESSION_BUS_ADDRESS=unix:path=/run/user/$(id -u)/bus; "
        "gsettings set org.gnome.desktop.peripherals.keyboard repeat false; "
        "gsettings set org.gnome.desktop.session idle-delay 0'"
    )
    for _ in range(15):
        if guest_sh("test -e /run/pardusm/varsayilan-parola")[0] != 0:
            break
        time.sleep(2)

    out_rc, out_name = guest_sh(
        "out=$(ls -1 /sys/class/drm 2>/dev/null | grep -E '^card[0-9]+-' | head -n1 | sed 's/^card[0-9]*-//'); "
        "out=${out:-Virtual-1}; mkdir -p /etc/phosh; "
        f"printf '[core]\\nxwayland = false\\n\\n[output:%s]\\nmode = {width}x{height}\\nscale = 1\\n' \"$out\" "
        "> /etc/phosh/phoc.ini; echo \"$out\""
    )
    print(f"  phoc board config: output={out_name or '?'} mode={width}x{height} scale=1 (rc={out_rc})", flush=True)
    since_ts = guest_sh("date +%s")[1] or "0"
    # restart, not start: on shell-default images (PARDUSM_SHELL=1) the shell is already
    # running; restarting makes phoc re-read phoc.ini and logs fresh ready lines after since_ts.
    _, was_active = guest_sh("systemctl is-active pardusm-kabuk.service")
    guest_sh("systemctl restart pardusm-kabuk.service", 120)
    print(f"  (re)started pardusm-kabuk.service (was {was_active or '?'}; Phosh stopped)", flush=True)

    lock_line = wait_log("PARDUSM-LOCK ready:", since_ts, 300)
    print("  " + (lock_line or "ERROR: lock screen ready line not seen"), flush=True)
    if "locked=yes" not in lock_line:
        sys.exit(3)
    time.sleep(4)
    qmp.screenshot(os.path.join(target_dir, "10_smart_board_lock_screen.png"))
    for ch in PIN:
        qmp.key(ch, hold_ms=50)
        time.sleep(0.4)
    qmp.key("ret")
    unlocked_line = wait_log("PARDUSM-LOCK unlocked", since_ts, 60)
    print("  " + (unlocked_line or "ERROR: lock screen did not unlock"), flush=True)
    if not unlocked_line:
        diag = guest_sh(f"journalctl -b --since @{since_ts} -o cat -t pardusm-kabuk | tail -n 20")[1]
        if diag:
            print("  (diag) lock log:\n    " + diag.replace("\n", "\n    "), flush=True)
        sys.exit(4)

    layout_line = wait_log("PARDUSM-SHELL layout:", since_ts, 120)
    print("  " + (layout_line or "ERROR: home screen layout line not seen"), flush=True)
    prev = None
    board_img = None
    for idx in range(30):
        time.sleep(3)
        img = qmp.screenshot()
        stability = diff(img, prev) if prev is not None else 99.0
        lum = brightness(img)
        print(f"  home #{idx + 1}: {img.size[0]}x{img.size[1]}, stability={stability:.2f}, brightness={lum:.1f}", flush=True)
        prev = img
        if stability < 1.0 and lum >= 6.0:
            board_img = img
            break
    if board_img is None or "smart-board" not in layout_line:
        print("ERROR: smart-board layout could not be verified", flush=True)
        if prev is not None:
            prev.save(os.path.join(target_dir, "f9_board-last-frame.png"))
        sys.exit(5)
    out_png = os.path.join(target_dir, "09_smart_board_landscape.png")
    board_img.save(out_png)
    print(f"  {out_png}", flush=True)
    print("  smart-board verification PASS (adaptive 1920x1080 landscape layout)", flush=True)
finally:
    qmp.close()
    qga.close()
PY
echo "Done."
