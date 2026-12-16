#!/bin/bash
# Boots a Pardus Mobil QEMU phone image (snapshot mode), captures verified
# screenshots of Phosh and pardusm-kabuk flows, and runs live UI/security checks.
# Usage: ./scripts/qemu-screenshots.sh [output-dir]
set -euo pipefail
ROOT_DIR="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
DEVICE="${PARDUSM_DEVICE:-${PARDUSM_CIHAZ:-qemu}}"
OUT_DIR="${PARDUSM_OUT:-${PARDUSM_CIKTI:-/srv/pardusm/cikti}}/$DEVICE"
IMG="$OUT_DIR/pardusm-$DEVICE-rootfs.img"
TARGET_DIR="${1:-$ROOT_DIR/tanitim/ekranlar}"
TIMEOUT_SEC="${PARDUSM_TEST_TIMEOUT:-${PARDUSM_TEST_SURE:-1200}}"
PIN="$(sed -n 's/^PAROLA=//p' "$ROOT_DIR/config/pardusm.conf" | tr -d '"' || true)"
PIN="${PIN:-147147}"
[ -f "$IMG" ] || { echo "Image not found: $IMG (run: sudo ./build.sh $DEVICE)" >&2; exit 1; }

WORK=$(mktemp -d)
QMP_SOCK="$WORK/qmp.sock"
QGA_SOCK="$WORK/qga.sock"
PM_USER="$(sed -n 's/^KULLANICI=//p' "$ROOT_DIR/config/pardusm.conf" | tr -d '"' || true)"
PM_USER="${PM_USER:-pardus}"
SERIAL_LOG="$OUT_DIR/test-seri.log"
STAGE_DIR="$OUT_DIR/ekran-ara"
mkdir -p "$TARGET_DIR" "$STAGE_DIR"
rm -f "$TARGET_DIR"/*.png "$STAGE_DIR"/*.png
: > "$SERIAL_LOG"

TEST_IMG="$WORK/disk.img"
cp --sparse=always "$IMG" "$TEST_IMG"
[ "$(stat -c %s "$TEST_IMG")" -ge $((8 * 1024 * 1024 * 1024)) ] || truncate -s 8G "$TEST_IMG"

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
    -drive "if=virtio,format=raw,file=$TEST_IMG,snapshot=on" \
    -netdev user,id=net0 -device virtio-net-pci,netdev=net0 \
    -device virtio-gpu-pci,xres=720,yres=1440 -display none \
    -device virtio-keyboard-pci -device virtio-tablet-pci \
    -device virtio-serial-pci \
    -chardev "socket,path=$QGA_SOCK,server=on,wait=off,id=qga0" \
    -device virtserialport,chardev=qga0,name=org.qemu.guest_agent.0 \
    -serial "file:$SERIAL_LOG" -qmp "unix:$QMP_SOCK,server,nowait" -nodefaults &
QEMU_PID=$!
trap 'kill "$QEMU_PID" 2>/dev/null || true; sleep 1; kill -9 "$QEMU_PID" 2>/dev/null || true; rm -rf "$WORK"' EXIT

echo "QEMU started (pid $QEMU_PID); waiting for Phosh boot..."
START_TS=$(date +%s)
if [ "$(head -c 4 "$IMG" | tr -d '\0')" = "LUKS" ]; then
    echo "Encrypted image detected: unlocking disk via unl0kr..."
    python3 "$ROOT_DIR/scripts/qemu_qmp.py" unlock-disk "$QMP_SOCK" "$QGA_SOCK" "$PIN" "$STAGE_DIR" \
        || { echo "ERROR: failed to unlock disk (frames: $STAGE_DIR)" >&2; exit 4; }
fi
until grep -aq 'PARDUSM-STATUS-END' "$SERIAL_LOG"; do
    kill -0 "$QEMU_PID" 2>/dev/null || { echo "ERROR: QEMU exited" >&2; tail -n 30 "$SERIAL_LOG"; exit 1; }
    [ $(( $(date +%s) - START_TS )) -lt "$TIMEOUT_SEC" ] || { echo "ERROR: boot timeout" >&2; exit 1; }
    sleep 5
done
sleep 10

echo "Capturing screenshots and verifying live subsystems:"
python3 - "$QMP_SOCK" "$WORK" "$TARGET_DIR" "$STAGE_DIR" "$PIN" "$QGA_SOCK" "$PM_USER" "$ROOT_DIR/scripts" <<'PY'
import os
import sys
import time

qmp_path, work_dir, target_dir, stage_dir, pin, qga_path, user, scripts_dir = sys.argv[1:9]
sys.path.insert(0, scripts_dir)
from qemu_qmp import (  # noqa: E402
    Qga, Qmp, brightness, diff, lock_screen, lock_status, user_command,
)

WELCOME_ID = "tr.org.pardus.mobil.Hosgeldin"
CENTER_ID = "tr.org.pardus.mobil.Merkez"

qmp = Qmp(qmp_path, work_dir)
qga = Qga(qga_path)
agent_ok = False
for _ in range(12):
    if qga.ready():
        agent_ok = True
        break
    time.sleep(5)
print("  qemu-guest-agent: " + ("ready" if agent_ok else "unresponsive"), flush=True)
has_wlrctl = agent_ok and (qga.run("test -x /usr/bin/wlrctl") or (1, ""))[0] == 0
print("  wlrctl: " + ("present" if has_wlrctl else "MISSING (pardusm-cihaz-qemu >= 0.1.4 needed)"), flush=True)
failures = []
current_pin = pin
# Shell-default images (imaj.yml kabuk=true / PARDUSM_SHELL=1) boot straight into
# pardusm-kabuk.service instead of Phosh.
shell_default = agent_ok and (qga.run("systemctl is-active -q pardusm-kabuk.service") or (1, ""))[0] == 0
print("  boot session: " + ("pardusm-kabuk.service (shell default)" if shell_default else "phosh.service"), flush=True)


def in_session(cmd, timeout=30):
    res = qga.run(user_command(user, cmd), timeout)
    return (res[0], res[1].strip()) if res else (-1, "")


def is_active_toplevel(app_id):
    if not has_wlrctl:
        return None
    rc, _ = in_session(f"wlrctl toplevel find app_id:{app_id} state:active")
    return None if rc < 0 else rc == 0


def wait_window(app_id, baselines, limit, label):
    t0 = time.time()
    prev = None
    turn = 0
    while time.time() - t0 < limit:
        time.sleep(3)
        turn += 1
        if has_wlrctl:
            in_session(f"wlrctl toplevel focus app_id:{app_id}")
        active = is_active_toplevel(app_id)
        img = qmp.screenshot()
        if brightness(img) < 1.0:
            qmp.key("shift")
            time.sleep(2)
            img = qmp.screenshot()
        delta = min(diff(img, base) for base in baselines)
        stability = diff(img, prev) if prev is not None else 99.0
        lum = brightness(img)
        print(f"  {label} #{turn}: wlrctl={active}, diff={delta:.2f}, stability={stability:.2f}, brightness={lum:.1f}",
              flush=True)
        prev = img
        if active and delta >= 12.0 and stability < 1.0 and lum >= 14.0:
            return img
    return None


def ensure_welcome():
    res = qga.run("pgrep -f /usr/bin/pardusm-hosgeldin >/dev/null")
    if res is not None and res[0] != 0:
        in_session("setsid -f pardusm-hosgeldin >/dev/null 2>&1")


def keep_awake():
    if agent_ok:
        rc, _ = in_session("gsettings set org.gnome.desktop.session idle-delay 0")
        print(f"  idle-delay=0: {'ok' if rc == 0 else f'err({rc})'}", flush=True)
        rc, _ = in_session("gsettings set org.gnome.desktop.peripherals.keyboard repeat false")
        print(f"  key-repeat=false: {'ok' if rc == 0 else f'err({rc})'}", flush=True)


def save_shot(img, stem):
    path = os.path.join(target_dir, stem + ".png")
    img.save(path)
    print(f"  {path}  (brightness={brightness(img):.1f})", flush=True)


try:
    keep_awake()
    im_lock1 = im_open = im_welcome = im_center = None
    if shell_default:
        # Shell-default image (PARDUSM_SHELL=1): no Phosh lock screen, Phosh windows or
        # Phosh-based password flow to drive; only the password helper is checked here,
        # the shell itself is covered by section 7 below.
        print("Shell-default image: skipping Phosh lock/unlock and Phosh window checks", flush=True)
        helper = "/usr/libexec/pardusm-merkez-yardimci"
        if agent_ok and (qga.run(f"test -x {helper}") or (1, ""))[0] == 0:
            prefix_u = f"U=$(id -u {user}) && printf '%s\\n' "
            r_weak = qga.run(prefix_u + f"147147 | PKEXEC_UID=$U {helper} set-pin") or (-1, "")
            r_set = qga.run(prefix_u + f"258369 | PKEXEC_UID=$U {helper} set-pin") or (-1, "")
            print(f"  password helper: weak_pin_rc={r_weak[0]} (expect 3), set_pin_rc={r_set[0]}", flush=True)
            if r_weak[0] != 3 or r_set[0] != 0:
                failures.append("password_helper")
            else:
                current_pin = "258369"
    else:
        im_lock1 = None
        prev_lock = None
        for turn in range(30):
            if turn % 3 == 0:
                qmp.key("shift")
            time.sleep(4)
            im_lock1 = qmp.screenshot()
            lum = brightness(im_lock1)
            stability = diff(im_lock1, prev_lock) if prev_lock is not None else 99.0
            print(f"  waiting Phosh lock screen #{turn + 1}: brightness={lum:.1f}, stability={stability:.2f}", flush=True)
            if 1.8 <= lum < 6.0 and stability < 0.3:
                break
            prev_lock = im_lock1
        save_shot(im_lock1, "01_lock_screen")
        if agent_ok:
            print(f"  (diag) ScreenSaver.GetActive on lock screen: {lock_status(qga, user)}", flush=True)

        p_clock = brightness(im_lock1)

        def open_keypad():
            qmp.key("ret")
            frame = im_lock1
            for turn in range(18):
                time.sleep(2.0)
                frame = qmp.screenshot()
                d = diff(frame, im_lock1)
                p = brightness(frame)
                print(f"  keypad wait #{turn + 1}: diff={d:.2f}, brightness={p:.1f}", flush=True)
                if d >= 1.2 and p >= max(3.3, p_clock + 1.2):
                    time.sleep(0.5)
                    return qmp.screenshot()
                if turn % 4 == 3:
                    qmp.key("space" if turn >= 7 else "ret")
            return frame

        def type_pin_and_submit(base_img, code, stage_stem):
            for _ in range(12):
                qmp.key("backspace", hold_ms=50)
                time.sleep(0.15)
            for ch in code:
                qmp.key(ch, hold_ms=50)
                time.sleep(0.5)
            time.sleep(2.0)
            im_pin = qmp.screenshot(os.path.join(stage_dir, f"{stage_stem}.png"))
            print(f"  PIN entered ({stage_stem}) diff={diff(im_pin, base_img):.2f}", flush=True)
            qmp.key("ret")
            return im_pin

        lock_frames = [im_lock1]

        def wait_unlocked(limit):
            prev = None
            t0 = time.time()
            turn = 0
            while time.time() - t0 < limit:
                time.sleep(4)
                turn += 1
                img = qmp.screenshot()
                d = min(diff(img, base) for base in lock_frames)
                s = diff(img, prev) if prev is not None else 99.0
                p = brightness(img)
                print(f"    unlock wait #{turn}: diff={d:.2f}, stability={s:.2f}, brightness={p:.1f}", flush=True)
                if d >= 12.0 and s < 1.0 and p >= 14.0:
                    return img, img
                prev = img
            return None, prev

        im_open = prev = None
        for attempt in range(4):
            print(f"  Phosh unlock attempt {attempt + 1}", flush=True)
            im_kp = open_keypad()
            im_kp.save(os.path.join(stage_dir, f"a1_keypad-{attempt + 1}.png"))
            im_typed = type_pin_and_submit(im_kp, pin, f"a2_pin-typed-{attempt + 1}")
            lock_frames += [im_kp, im_typed]
            im_open, prev = wait_unlocked(45 if attempt < 3 else 90)
            if im_open is not None:
                break
            qmp.key("esc")
            time.sleep(1)
            qmp.key("shift")
            time.sleep(2)
        (im_open if im_open is not None else prev).save(os.path.join(stage_dir, "a3_unlocked.png"))
        if im_open is None:
            print(f"ERROR: failed to unlock Phosh; last frame saved to {os.path.join(stage_dir, 'a3_unlocked.png')}",
                  flush=True)
            sys.exit(2)

        im_welcome = im_center = None
        if has_wlrctl:
            print("  (diag) toplevels: " + in_session("wlrctl toplevel list")[1].replace("\n", " | "), flush=True)
            ensure_welcome()
            im_welcome = wait_window(WELCOME_ID, lock_frames + [im_open], 90, "Welcome window")
            if im_welcome is None:
                candidate = wait_window(WELCOME_ID, lock_frames, 30, "Welcome (front)")
                if candidate is not None and diff(candidate, im_open) < 2.0:
                    im_welcome, im_open = candidate, None
            if im_welcome is None:
                failures.append("welcome_window")
            in_session("setsid -f sh -c 'pardusm-merkez >/tmp/pardusm-merkez.log 2>&1'")
            im_center = wait_window(CENTER_ID, lock_frames + [x for x in (im_welcome, im_open) if x is not None],
                                    120, "Center window")
            if im_center is None:
                failures.append("center_window")
                r = qga.run("pgrep -a pardusm-merkez; for p in $(pgrep pardusm-merkez); do "
                            "echo wchan=$(cat /proc/$p/wchan); head -n 8 /proc/$p/stack; "
                            "ls /proc/$p/task | wc -l; done; tail -n 20 /tmp/pardusm-merkez.log")
                print("  (diag) toplevels: " + in_session("wlrctl toplevel list")[1].replace("\n", " | "), flush=True)
                print("  (diag) Center: " + (r[1].strip().replace("\n", " | ") if r else "-"), flush=True)
                qga.run("pkill -f /usr/bin/pardusm-merkez; sleep 2")
                in_session("setsid -f sh -c 'GSK_RENDERER=cairo pardusm-merkez >/tmp/pardusm-merkez-cairo.log 2>&1'")
                im_cairo = wait_window(CENTER_ID, lock_frames + [x for x in (im_welcome, im_open) if x is not None],
                                       90, "Center (GSK_RENDERER=cairo)")
                print("  (diag) Center under cairo: " + ("VISIBLE" if im_cairo is not None else "missing"), flush=True)
                if im_cairo is not None:
                    im_cairo.save(os.path.join(stage_dir, "m1_center-cairo.png"))
        else:
            failures.append("wlrctl")

        print("  Phosh unlocked (bright, steady, distinct from lock screen)", flush=True)
        if im_open is not None and all(diff(im_open, x) >= 12.0 for x in (im_welcome, im_center) if x is not None):
            save_shot(im_open, "02_app_grid")
        if im_welcome is not None:
            save_shot(im_welcome, "03_welcome_app")
        if im_center is not None:
            save_shot(im_center, "04_mobile_center")

        # 5. Mandatory password replacement + optional LUKS reencrypt flow
        if agent_ok:
            print("Password & disk-security flow verification:", flush=True)
            pw_res = {"criterion": "wlrctl+screen" if has_wlrctl else "none"}

            def guest_sh(cmd, timeout=30):
                r = qga.run(cmd, timeout)
                return (r[0], r[1].strip()) if r else (-1, "")

            helper = "/usr/libexec/pardusm-merkez-yardimci"
            prefix_u = f"U=$(id -u {user}) && printf '%s\\n' "
            pw_res["marker_before"] = "present" if guest_sh("test -e /run/pardusm/varsayilan-parola")[0] == 0 else "absent"
            new_pin = "258369"
            if guest_sh(f"test -x {helper}")[0] == 0:
                rc, _ = guest_sh(prefix_u + f"147147 | PKEXEC_UID=$U {helper} set-pin")
                pw_res["weak_pin_rejected"] = "yes" if rc == 3 else f"no({rc})"
                rc, _ = guest_sh(prefix_u + f"{new_pin} | PKEXEC_UID=$U {helper} set-pin")
                pw_res["helper"] = "ok" if rc == 0 else f"err({rc})"
                if rc == 0:
                    current_pin = new_pin
            else:
                rc, _ = guest_sh(f"printf '%s:%s\\n' {user} {new_pin} | chpasswd")
                pw_res["helper"] = "chpasswd" if rc == 0 else f"err({rc})"
                if rc == 0:
                    current_pin = new_pin

            marker = "present"
            for _ in range(15):
                time.sleep(2)
                if guest_sh("test -e /run/pardusm/varsayilan-parola")[0] != 0:
                    marker = "absent"
                    break
            pw_res["marker_after"] = marker
            pw_res["welcome"] = "running" if guest_sh("pgrep -f /usr/bin/pardusm-hosgeldin")[0] == 0 else "absent"
            ensure_welcome()
            im_prelock = wait_window(WELCOME_ID, lock_frames, 60, "Welcome before lock")

            lock_screen(qga, user)
            time.sleep(5)
            qmp.key("shift")
            time.sleep(4)
            im_locked = qmp.screenshot(os.path.join(stage_dir, "p0_locked.png"))
            if has_wlrctl:
                in_session(f"wlrctl toplevel focus app_id:{WELCOME_ID}")
                time.sleep(3)
                im_locked = qmp.screenshot()
            did_lock = im_prelock is not None and brightness(im_locked) < 8.0 and diff(im_locked, im_prelock) >= 12.0
            pw_res["locked"] = "yes" if did_lock else "no"
            pw_res["wrong_pin_blocked"] = "-"
            pw_res["new_pin_unlocked"] = "no"
            if did_lock and has_wlrctl:
                locked_bases = lock_frames + [im_locked]
                im_kp = open_keypad()
                locked_bases.append(im_kp)
                im_bad = type_pin_and_submit(im_kp, "369258", "p1_wrong-pin")
                locked_bases.append(im_bad)
                typed_ok = brightness(im_bad) >= 3.3
                opened_bad = wait_window(WELCOME_ID, locked_bases, 30, "after wrong PIN")
                pw_res["wrong_pin_blocked"] = ("no" if opened_bad is not None
                                                else "yes" if typed_ok else "no-keypad")
                time.sleep(6)
                for idx in range(2):
                    im_kp = open_keypad()
                    locked_bases.append(im_kp)
                    locked_bases.append(type_pin_and_submit(im_kp, new_pin, f"p{idx + 2}_new-pin"))
                    if wait_window(WELCOME_ID, locked_bases, 120, "after new PIN") is not None:
                        pw_res["new_pin_unlocked"] = "yes"
                        break
                    print("  retrying new PIN unlock...", flush=True)
                    qmp.key("esc")
                    time.sleep(1)
                    qmp.key("shift")
                    time.sleep(2)
            pw_res["screensaver"] = lock_status(qga, user) or "-"

            encrypted_root = guest_sh("findmnt -no SOURCE / | grep -q '^/dev/mapper/'")[0] == 0
            pw_res["encrypted_root"] = "yes" if encrypted_root else "no"
            if encrypted_root and guest_sh(f"test -x {helper}")[0] == 0:
                print("  rotating LUKS volume key (cryptsetup reencrypt)...", flush=True)
                t_enc = time.time()
                rc, _ = guest_sh(f"printf '%s\\n' {pin} | {helper} reencrypt-disk", timeout=3000)
                pw_res["volume_key"] = "rotated" if rc == 0 else f"err({rc})"
                pw_res["reencrypt_sec"] = int(time.time() - t_enc)
                new_disk_pw = "Kale-2026x"
                rc, _ = guest_sh(f"printf '%s\\n%s\\n' {pin} {new_disk_pw} | {helper} change-disk-password")
                pw_res["disk_password"] = "changed" if rc == 0 else f"err({rc})"
                backing = "/dev/$(ls /sys/block/$(basename $(readlink -f $(findmnt -no SOURCE /)))/slaves | head -n1)"
                rc_new, _ = guest_sh(f"printf %s {new_disk_pw} | cryptsetup open --test-passphrase --key-file=- {backing}")
                rc_old, _ = guest_sh(f"printf %s {pin} | cryptsetup open --test-passphrase --key-file=- {backing}")
                pw_res["new_disk_pw_valid"] = "yes" if rc_new == 0 else "no"
                pw_res["old_disk_pw_revoked"] = "yes" if rc_old != 0 else "no"

            summary_line = "PARDUSM-PASSWORD-TEST " + " ".join(f"{k}={v}" for k, v in pw_res.items())
            print("  " + summary_line, flush=True)
            with open(os.path.join(stage_dir, "..", "parola-test.txt"), "w", encoding="utf-8") as fh:
                fh.write(summary_line + "\n")
            expected_pw = {
                "marker_before": "present",
                "marker_after": "absent",
                "locked": "yes",
                "wrong_pin_blocked": "yes",
                "new_pin_unlocked": "yes",
            }
            if pw_res.get("encrypted_root") == "yes":
                expected_pw.update({
                    "volume_key": "rotated",
                    "disk_password": "changed",
                    "new_disk_pw_valid": "yes",
                    "old_disk_pw_revoked": "yes",
                })
            failed_pw = [k for k, v in expected_pw.items() if pw_res.get(k) != v]
            if pw_res.get("helper", "").startswith("err") or pw_res.get("weak_pin_rejected", "yes") != "yes":
                failed_pw.append("helper")
            if failed_pw:
                print("ERROR: password flow test failed: " + ", ".join(failed_pw), flush=True)
                failures.append("password_flow")
            else:
                print("  password flow test PASS", flush=True)

    # 7. Experimental Pardus Mobile shell (pardusm-kabuk.service)
    if agent_ok:
        print("Pardus Mobile shell (experimental):", flush=True)
        if (qga.run("test -f /usr/lib/systemd/system/pardusm-kabuk.service") or (1, ""))[0] != 0:
            failures.append("shell_not_installed")
        else:
            phosh_frames = [x for x in (im_lock1, im_open, im_welcome, im_center) if x is not None]
            if not phosh_frames:
                # Shell default: the boot-time shell lock screen is the "not home yet" baseline.
                qmp.key("shift")
                time.sleep(2)
                phosh_frames.append(qmp.screenshot(os.path.join(stage_dir, "k_boot-shell.png")))
            since_ts = (qga.run("date +%s") or (1, "0"))[1].strip()
            # restart (== start when Phosh is the session): on shell-default images it yields
            # fresh lock/ready lines after since_ts and a locked shell to test against.
            r = qga.run("systemctl restart pardusm-kabuk.service; systemctl is-active phosh.service", 120)
            print(f"  (re)started pardusm-kabuk.service; phosh.service={r[1].strip() if r else '-'}", flush=True)

            def shell_log(pattern):
                res = qga.run(f"journalctl -b --since @{since_ts} -o cat -t pardusm-kabuk | grep -a '{pattern}' | tail -n 1")
                return res[1].strip() if res else ""

            def wait_shell_log(pattern, limit):
                deadline = time.time() + limit
                while time.time() < deadline:
                    line = shell_log(pattern)
                    if line:
                        return line
                    time.sleep(3)
                return ""

            def send_pin(code):
                for ch in code:
                    qmp.key(ch, hold_ms=50)
                    time.sleep(0.4)
                qmp.key("ret")

            def count_shell_log(pattern):
                res = qga.run(f"journalctl -b --since @{since_ts} -o cat -t pardusm-kabuk | grep -ac '{pattern}'")
                return int(res[1].strip() or 0) if res else 0

            # 7a. PAM lock screen
            lock_line = wait_shell_log("PARDUSM-LOCK ready:", 300)
            print("  " + (lock_line or "ERROR: shell lock ready line missing"), flush=True)
            im_shell_lock = None
            if "locked=yes" in lock_line and "layer-shell=yes" in lock_line:
                time.sleep(4)
                im_shell_lock = qmp.screenshot()
                save_shot(im_shell_lock, "05_shell_lock_screen")
                send_pin("000000")
                bad_line = wait_shell_log("PARDUSM-LOCK wrong password", 30)
                did_open_bad = bool(shell_log("PARDUSM-LOCK unlocked"))
                print(f"  wrong PIN log: {bad_line or 'none'}; unlocked={did_open_bad}", flush=True)
                time.sleep(2)
                send_pin(current_pin)
                ok_line = wait_shell_log("PARDUSM-LOCK unlocked", 60)
                print("  correct PIN log: " + (ok_line or "failed"), flush=True)
                if not bad_line or did_open_bad or not ok_line:
                    failures.append("shell_lock")
                else:
                    print("  shell lock test PASS (wrong PIN denied, correct PIN unlocked)", flush=True)
            else:
                failures.append("shell_lock_ready")

            ready_line = wait_shell_log("PARDUSM-SHELL ready:", 300)
            print("  " + (ready_line or "ERROR: shell ready line missing"), flush=True)
            panel_line = wait_shell_log("PARDUSM-PANEL ready:", 30)
            print("  " + (panel_line or "ERROR: status panel ready line missing"), flush=True)
            if "layer-shell=yes" not in panel_line:
                failures.append("status_panel")
            if im_shell_lock is not None:
                phosh_frames.append(im_shell_lock)
            fields = dict(part.split("=", 1) for part in ready_line.split() if "=" in part)
            im_home = prev_home = None
            if fields.get("layer-shell") == "yes":
                for turn in range(30):
                    time.sleep(3)
                    img = qmp.screenshot()
                    d = min(diff(img, base) for base in phosh_frames)
                    s = diff(img, prev_home) if prev_home is not None else 99.0
                    p = brightness(img)
                    print(f"  shell home #{turn + 1}: diff={d:.2f}, stability={s:.2f}, brightness={p:.1f}", flush=True)
                    prev_home = img
                    if d >= 12.0 and s < 1.0 and p >= 6.0:
                        im_home = img
                        break
            if im_home is None:
                failures.append("shell_home_screen")
                r = qga.run("journalctl -b -o cat -n 30 --no-pager -u pardusm-kabuk.service; "
                            "journalctl -b -o cat -n 60 --no-pager -t pardusm-kabuk")
                print("  (diag) shell logs: " + (r[1].strip().replace("\n", " | ") if r else "-"), flush=True)
                (prev_home if prev_home is not None else qmp.screenshot()).save(
                    os.path.join(stage_dir, "k0_shell-last-frame.png")
                )
            else:
                save_shot(im_home, "06_shell_home_screen")

                # 7b. Notification server and quick-settings drawer
                notify_ready = wait_shell_log("PARDUSM-NOTIFY ready:", 30)
                print("  " + (notify_ready or "ERROR: notify daemon ready line missing"), flush=True)
                if "layer-shell=yes" in notify_ready and "dbus=yes" in notify_ready:
                    rc_n, out_n = in_session(
                        "busctl --user call org.freedesktop.Notifications /org/freedesktop/Notifications "
                        "org.freedesktop.Notifications Notify 'susssasa{sv}i' "
                        "'Pardus Mobil' 0 '' 'Pardus Mobil' 'Live notification test' 0 0 2500"
                    )
                    recv_line = wait_shell_log("PARDUSM-NOTIFY received:", 15)
                    rc_o, _ = in_session(
                        "busctl --user call tr.org.pardus.mobil.Bildirim /tr/org/pardus/mobil/Bildirim "
                        "tr.org.pardus.mobil.Bildirim CekmeceAc"
                    )
                    open_line = wait_shell_log("PARDUSM-NOTIFY drawer: open", 15)
                    if open_line:
                        time.sleep(1.2)
                        save_shot(qmp.screenshot(), "10_shell_quick_settings")
                    rc_c, _ = in_session(
                        "busctl --user call tr.org.pardus.mobil.Bildirim /tr/org/pardus/mobil/Bildirim "
                        "tr.org.pardus.mobil.Bildirim CekmeceKapat"
                    )
                    closed_line = wait_shell_log("PARDUSM-NOTIFY drawer: closed", 15)
                    print(
                        f"  notify test: call={rc_n} ({out_n}), received={bool(recv_line)}, "
                        f"open={rc_o}/{bool(open_line)}, close={rc_c}/{bool(closed_line)}",
                        flush=True,
                    )
                    if rc_n != 0 or not recv_line or not open_line or not closed_line:
                        failures.append("notification_daemon")
                    else:
                        print("  notification daemon and drawer PASS", flush=True)
                    time.sleep(1.5)
                else:
                    failures.append("notification_daemon")

                # Tap first icon in home grid
                x, y, w, h = (float(v) for v in fields["first-icon"].split(","))
                scale = float(fields.get("scale", "1"))
                screen_w, screen_h = im_home.size
                tx, ty = (x + w / 2) * scale, (y + h / 3) * scale
                print(f"  tapping first icon: {fields.get('first')} ({tx:.0f},{ty:.0f})", flush=True)
                qmp.click(tx * 32767 / screen_w, ty * 32767 / screen_h)
                im_app = None
                for turn in range(40):
                    time.sleep(3)
                    windows = in_session("wlrctl toplevel list")[1] if has_wlrctl else ""
                    img = qmp.screenshot()
                    d = diff(img, im_home)
                    p = brightness(img)
                    print(f"  launched app #{turn + 1}: windows=[{windows.replace(chr(10), ' | ')}], "
                          f"diff={d:.2f}, brightness={p:.1f}", flush=True)
                    if windows and d >= 12.0 and p >= 6.0:
                        time.sleep(3)
                        im_app = qmp.screenshot()
                        break
                print("  " + (shell_log("PARDUSM-SHELL launching:") or "no launch log"), flush=True)
                if im_app is None:
                    failures.append("shell_launch_app")
                else:
                    save_shot(im_app, "07_shell_launched_app")
                    print("  shell launcher PASS (tap icon launched app)", flush=True)

                    # 7c. Recent apps switcher (--recents)
                    rec_ready = wait_shell_log("PARDUSM-RECENTS ready:", 20)
                    print("  " + (rec_ready or "ERROR: recents ready line missing"), flush=True)
                    if "layer-shell=yes" in rec_ready and "dbus=yes" in rec_ready:
                        rc_ro, _ = in_session(
                            "busctl --user call tr.org.pardus.mobil.Son /tr/org/pardus/mobil/Son "
                            "tr.org.pardus.mobil.Son Ac"
                        )
                        rec_open = wait_shell_log("PARDUSM-RECENTS screen: open", 15)
                        if rec_open:
                            time.sleep(1.2)
                            save_shot(qmp.screenshot(), "11_shell_recent_apps")
                        rc_rc, _ = in_session(
                            "busctl --user call tr.org.pardus.mobil.Son /tr/org/pardus/mobil/Son "
                            "tr.org.pardus.mobil.Son Kapat"
                        )
                        rec_closed = wait_shell_log("PARDUSM-RECENTS screen: closed", 15)
                        print(f"  recents test: open={rc_ro}/{bool(rec_open)}, close={rc_rc}/{bool(rec_closed)}",
                              flush=True)
                        if rc_ro != 0 or not rec_open or rc_rc != 0 or not rec_closed:
                            failures.append("recents_view")
                        else:
                            print("  recents switcher PASS", flush=True)
                        time.sleep(1.0)
                    else:
                        failures.append("recents_view")

                    # 8. Bottom navigation bar fling home
                    nav_line = wait_shell_log("PARDUSM-NAV ready:", 30)
                    print("  " + (nav_line or "ERROR: nav ready line missing"), flush=True)
                    if "window-mgmt=yes" not in nav_line:
                        failures.append("nav_bar")
                    else:
                        cx = screen_w / 2
                        y0 = screen_h - 11 * scale

                        def fling_up():
                            qmp.move(cx * 32767 / screen_w, y0 * 32767 / screen_h)
                            time.sleep(0.3)
                            qmp.button(True)
                            time.sleep(0.05)
                            for step in range(1, 9):
                                qmp.move(cx * 32767 / screen_w, max(0.0, y0 - step * 40 * scale) * 32767 / screen_h)
                                time.sleep(0.015)
                            qmp.button(False)

                        im_returned = None
                        for attempt in range(2):
                            fling_up()
                            for turn in range(12):
                                time.sleep(2.5)
                                img = qmp.screenshot()
                                d = diff(img, im_home)
                                min_ok = in_session("wlrctl toplevel find state:minimized")[0] == 0 if has_wlrctl else False
                                act_line = shell_log("PARDUSM-NAV home:")
                                minimized = min_ok or ("windows minimized" in act_line and "0 windows minimized" not in act_line)
                                print(f"  home return #{attempt + 1}.{turn + 1}: minimized={minimized}, diff={d:.2f}",
                                      flush=True)
                                if minimized and d < 6.0:
                                    im_returned = img
                                    break
                            if im_returned is not None:
                                break
                        print("  " + (shell_log("PARDUSM-NAV") or "no nav log"), flush=True)
                        if im_returned is None:
                            failures.append("nav_home_gesture")
                        else:
                            save_shot(im_returned, "08_gesture_home_return")
                            print("  nav gesture PASS (fling returned home)", flush=True)

            # 9. Relock via logind Lock signal
            if im_shell_lock is not None and "session=/" in lock_line:
                before_l = count_shell_log("PARDUSM-LOCK locked")
                before_u = count_shell_log("PARDUSM-LOCK unlocked")
                qga.run("loginctl lock-sessions")
                did_relock = False
                for _ in range(10):
                    time.sleep(3)
                    if count_shell_log("PARDUSM-LOCK locked") > before_l:
                        did_relock = True
                        break
                did_reunlock = False
                if did_relock:
                    time.sleep(3)
                    qmp.screenshot(os.path.join(stage_dir, "k1_relocked.png"))
                    send_pin(current_pin)
                    for _ in range(20):
                        time.sleep(3)
                        if count_shell_log("PARDUSM-LOCK unlocked") > before_u:
                            did_reunlock = True
                            break
                print(f"  loginctl relock: locked={did_relock}, unlocked={did_reunlock}", flush=True)
                if not (did_relock and did_reunlock):
                    failures.append("shell_relock")

    if failures:
        print("ERROR: failed UI checks: " + ", ".join(failures), flush=True)
        sys.exit(5)
finally:
    qmp.close()
    qga.close()
PY
echo "Done. Generate promo video with: python3 tanitim/video.py"
