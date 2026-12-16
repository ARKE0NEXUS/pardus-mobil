#!/bin/bash
# End-to-end verification of the x86_64 UEFI GPT disk image (pardusm-amd64-uefi-disk.img):
#   1. Static verification of GPT layout and FAT32 ESP contents (systemd-boot, kernel, entry)
#   2. Turkish localization check (GPT partition 2 via check-locale.sh when root)
#   3. Live OVMF UEFI boot -> systemd-boot -> Linux amd64 kernel -> growpart/resize2fs -> services
#   4. Backup-kernel creation test via pardusm-uefi-guncelle
# Usage: sudo ./scripts/qemu-uefi-test.sh
set -euo pipefail
ROOT_DIR="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
DEVICE="${PARDUSM_DEVICE:-${PARDUSM_CIHAZ:-amd64-uefi}}"
OUT_DIR="${PARDUSM_OUT:-${PARDUSM_CIKTI:-/srv/pardusm/cikti}}/$DEVICE"
DISK="$OUT_DIR/pardusm-$DEVICE-disk.img"
LOG_FILE="$OUT_DIR/uefi-serial.log"
TIMEOUT_SEC="${PARDUSM_TEST_TIMEOUT:-${PARDUSM_TEST_SURE:-600}}"
PM_USER="$(sed -n 's/^KULLANICI=//p' "$ROOT_DIR/config/pardusm.conf" | tr -d '"' || true)"
PM_USER="${PM_USER:-pardus}"
PIN="$(sed -n 's/^PAROLA=//p' "$ROOT_DIR/config/pardusm.conf" | tr -d '"' || true)"
PIN="${PIN:-147147}"

[ -f "$DISK" ] || { echo "ERROR: UEFI disk image not found: $DISK (run: sudo ./build.sh $DEVICE)" >&2; exit 1; }
for tool in qemu-system-x86_64 sfdisk mdir mtype python3; do
    command -v "$tool" >/dev/null || { echo "ERROR: '$tool' not found. Run: sudo ./scripts/setup-host.sh" >&2; exit 1; }
done

echo "== 1/4 Static GPT and FAT32 EFI System Partition verification"
sfdisk -l "$DISK" | grep -q 'Disklabel type: gpt' || { echo "ERROR: missing GPT partition table" >&2; exit 1; }
sfdisk -l "$DISK" | grep -q 'EFI System' || { echo "ERROR: missing EFI System partition" >&2; exit 1; }
ESP_OFFSET=$((1024 * 1024))
ESP_SRC="${DISK}@@${ESP_OFFSET}"
for path in ::/EFI/BOOT/BOOTX64.EFI ::/EFI/systemd/systemd-bootx64.efi \
            ::/loader/loader.conf ::/loader/entries/pardusm.conf \
            ::/pardusm/vmlinuz ::/pardusm/initrd.img; do
    MTOOLS_SKIP_CHECK=1 mdir -i "$ESP_SRC" "$path" >/dev/null \
        || { echo "ERROR: missing from ESP: $path" >&2; exit 1; }
done
ENTRY_CFG=$(MTOOLS_SKIP_CHECK=1 mtype -i "$ESP_SRC" ::/loader/entries/pardusm.conf)
grep -q '^linux   /pardusm/vmlinuz$' <<<"$ENTRY_CFG" || { echo "ERROR: missing linux line in pardusm.conf" >&2; exit 1; }
grep -q '^initrd  /pardusm/initrd.img$' <<<"$ENTRY_CFG" || { echo "ERROR: missing initrd line in pardusm.conf" >&2; exit 1; }
grep -q 'root=LABEL=pardusm-root' <<<"$ENTRY_CFG" || { echo "ERROR: missing root=LABEL=pardusm-root in pardusm.conf" >&2; exit 1; }
echo "  [PASS] GPT + FAT32 ESP + systemd-boot entries verified"

if [ "$(id -u)" -eq 0 ]; then
    echo "== 2/4 Turkish localization verification (GPT partition 2)"
    bash "$ROOT_DIR/scripts/check-locale.sh" "$DISK" | tee "$OUT_DIR/check-locale.log"
else
    echo "== 2/4 Turkish localization check skipped (requires root)"
fi

if [ "${PARDUSM_ENCRYPTED:-${PARDUSM_SIFRELI:-0}}" = 1 ]; then
    echo "Encrypted UEFI image: interactive unl0kr passphrase prompt skipped in serial test (static + locale passed)."
    exit 0
fi

echo "== 3/4 Live OVMF UEFI + systemd-boot + GPT root expansion test"
OVMF_CODE=""
OVMF_VARS=""
for candidate in /usr/share/OVMF/OVMF_CODE_4M.fd /usr/share/OVMF/OVMF_CODE.fd /usr/share/ovmf/OVMF.fd; do
    if [ -f "$candidate" ]; then
        OVMF_CODE="$candidate"
        vars_candidate="${candidate/CODE/VARS}"
        [ "$vars_candidate" != "$candidate" ] && [ -f "$vars_candidate" ] && OVMF_VARS="$vars_candidate"
        break
    fi
done
[ -n "$OVMF_CODE" ] || { echo "ERROR: OVMF firmware not found (install package: ovmf)" >&2; exit 1; }

WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
cp --sparse=always "$DISK" "$WORK/disk.img"
truncate -s 8G "$WORK/disk.img"

OVMF_ARGS=(-drive "if=pflash,format=raw,readonly=on,file=$OVMF_CODE")
if [ -n "$OVMF_VARS" ]; then
    cp "$OVMF_VARS" "$WORK/OVMF_VARS.fd"
    OVMF_ARGS+=(-drive "if=pflash,format=raw,file=$WORK/OVMF_VARS.fd")
fi

ACCEL=(-cpu max)
[ "$(uname -m)" = "x86_64" ] && [ -w /dev/kvm ] && ACCEL=(-enable-kvm -cpu host)

: > "$LOG_FILE"
python3 - "$WORK/disk.img" "$LOG_FILE" "$TIMEOUT_SEC" "$PM_USER" "$PIN" "${PARDUSM_RAM:-2048}" \
    "${OVMF_ARGS[*]}" "${ACCEL[*]}" <<'PY'
import os
import pty
import re
import select
import shlex
import subprocess
import sys
import time

disk, log_path, timeout_s, user, pin, ram, ovmf_s, accel_s = sys.argv[1:9]
timeout = int(timeout_s)

cmd = [
    "qemu-system-x86_64", "-M", "q35", *shlex.split(accel_s), "-smp", "4", "-m", ram,
    *shlex.split(ovmf_s),
    "-drive", f"if=virtio,format=raw,file={disk}",
    "-netdev", "user,id=net0", "-device", "virtio-net-pci,netdev=net0",
    "-device", "virtio-gpu-pci,xres=1280,yres=800", "-display", "none",
    "-device", "qemu-xhci", "-device", "usb-kbd",
    "-serial", "stdio", "-monitor", "none", "-nodefaults",
]
print("  QEMU:", " ".join(cmd), flush=True)

master_fd, slave_fd = pty.openpty()
proc = subprocess.Popen(cmd, stdin=slave_fd, stdout=slave_fd, stderr=subprocess.DEVNULL)
os.close(slave_fd)

log_fh = open(log_path, "wb")
buf = ""


def wait_for(pattern, limit):
    global buf
    deadline = time.time() + limit
    rx = re.compile(pattern)
    while time.time() < deadline:
        if proc.poll() is not None:
            raise RuntimeError(f"QEMU exited prematurely (code={proc.returncode})")
        ready, _, _ = select.select([master_fd], [], [], 0.5)
        if master_fd in ready:
            try:
                chunk = os.read(master_fd, 4096)
            except OSError:
                chunk = b""
            if chunk:
                log_fh.write(chunk)
                log_fh.flush()
                buf += chunk.decode("utf-8", "replace")
                if len(buf) > 65536:
                    buf = buf[-32768:]
                if rx.search(buf):
                    return True
    return False


def send_text(text):
    # Throttle writes so the 16-byte 16550A UART FIFO does not overflow
    raw = text.encode("utf-8")
    for idx in range(0, len(raw), 16):
        os.write(master_fd, raw[idx:idx + 16])
        time.sleep(0.03)


try:
    t0 = time.time()
    if not wait_for(r"pardusm login:", timeout):
        raise RuntimeError(f"Did not reach 'pardusm login:' within {timeout} s")
    print(f"  UEFI + systemd-boot + Linux boot: {time.time() - t0:.1f} s", flush=True)

    buf = ""
    send_text(user + "\n")
    if not wait_for(r"(Password|Parola):", 30):
        raise RuntimeError("Password prompt did not appear")
    buf = ""
    send_text(pin + "\n")
    if not wait_for(r"[$#] ", 45):
        raise RuntimeError("Shell prompt did not appear after login")

    buf = ""
    probe = "\n".join([
        "cat <<'T' > /tmp/uefi-check.sh",
        "#!/bin/sh",
        "for i in $(seq 1 30); do [ -f /var/lib/pardusm/genisletildi ] && break; sleep 2; done",
        "for i in $(seq 1 20); do systemctl is-active -q phosh.service || systemctl is-active -q pardusm-kabuk.service && break; sleep 2; done",
        f"echo '{pin}' | sudo -S /usr/sbin/pardusm-uefi-guncelle >/tmp/uefi-upd.log 2>&1; UPD_RC=$?",
        "printf '%s-%s ' UEFI REPORT",
        "printf 'arch=%s ' \"$(uname -m)\"",
        "printf 'efi=%s ' \"$(test -d /sys/firmware/efi && echo yes || echo no)\"",
        "printf 'esp=%s ' \"$(findmnt -no FSTYPE /boot/efi 2>/dev/null || echo none)\"",
        "printf 'expanded=%s ' \"$(test -f /var/lib/pardusm/genisletildi && echo yes || echo no)\"",
        "printf 'root_gb=%s ' \"$(df -BG --output=size / | tail -n1 | tr -dc 0-9)\"",
        "printf 'device=%s ' \"$(sed -n 's/^PARDUSM_DEVICE=//p; s/^PARDUSM_CIHAZ=//p' /etc/pardusm-release 2>/dev/null | head -n1 || echo none)\"",
        "printf 'firewall=%s ' \"$(systemctl is-active pardusm-guvenlik-duvari.service 2>/dev/null || echo none)\"",
        "printf 'firewall_table=%s ' \"$(echo '" + pin + "' | sudo -S nft list table inet pardusm >/dev/null 2>&1 && echo present || echo missing)\"",
        "printf 'network=%s ' \"$(systemctl is-active NetworkManager.service 2>/dev/null || echo none)\"",
        "printf 'session=%s ' \"$(systemctl is-active phosh.service pardusm-kabuk.service 2>/dev/null | grep -m1 '^active$' || echo none)\"",
        "printf 'update_rc=%s ' \"$UPD_RC\"",
        "printf 'previous=%s ' \"$(echo '" + pin + "' | sudo -S sh -c 'test -f /boot/efi/loader/entries/pardusm-onceki.conf && test -f /boot/efi/pardusm/vmlinuz.onceki' 2>/dev/null && echo yes || echo no)\"",
        "printf '%s-%s\\n' UEFI REPORT-END",
        "test -f /var/lib/pardusm/genisletildi || journalctl -u pardusm-genislet.service --no-pager -n 20",
        "T",
        "sh /tmp/uefi-check.sh",
        "",
    ])
    send_text(probe)
    if not wait_for(r"UEFI-REPORT .*? UEFI-REPORT-END", 150):
        tail = "\n".join(buf.splitlines()[-30:])
        raise RuntimeError(f"UEFI-REPORT line not received. Tail:\n{tail}")

    match = re.search(r"UEFI-REPORT (.*?) UEFI-REPORT-END", buf, re.S)
    clean = re.sub(r"\x1b\[[0-9;?]*[a-zA-Z]", "", match.group(1)).replace("\r", " ")
    line = " ".join(clean.split())
    print("  Telemetry:", line, flush=True)
    fields = dict(part.split("=", 1) for part in line.split() if "=" in part)

    send_text(f"echo '{pin}' | sudo -S poweroff\n")
    try:
        proc.wait(timeout=30)
    except subprocess.TimeoutExpired:
        proc.terminate()

    expected = {
        "arch": "x86_64",
        "efi": "yes",
        "esp": "vfat",
        "expanded": "yes",
        "device": "amd64-uefi",
        "firewall": "active",
        "firewall_table": "present",
        "network": "active",
        "session": "active",
        "update_rc": "0",
        "previous": "yes",
    }
    failures = []
    for key, exp in expected.items():
        got = fields.get(key)
        if got == exp:
            print(f"  [PASS] {key:<15} {got}", flush=True)
        else:
            print(f"  [FAIL] {key:<15} {got} (expected: {exp})", flush=True)
            failures.append(key)
    root_gb = int(fields.get("root_gb") or "0")
    if root_gb >= 6:
        print(f"  [PASS] {'root_gb':<15} {root_gb}G (>= 6G; GPT + ext4 expanded)", flush=True)
    else:
        print(f"  [FAIL] {'root_gb':<15} {root_gb}G (expected >= 6G)", flush=True)
        failures.append("root_gb")
    if failures:
        sys.exit(1)
finally:
    if proc.poll() is None:
        proc.terminate()
        try:
            proc.wait(timeout=10)
        except subprocess.TimeoutExpired:
            proc.kill()
    os.close(master_fd)
    log_fh.close()
PY

echo "== 4/4 RESULT: PASS (x86_64 UEFI disk image verified under OVMF + systemd-boot)"
