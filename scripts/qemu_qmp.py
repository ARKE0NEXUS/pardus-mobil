"""QEMU automation helpers for screenshot capture, QMP input injection, and QGA."""
import base64
import json
import os
import random
import socket
import tempfile
import time

from PIL import Image, ImageChops, ImageStat


class Qga:
    """qemu-guest-agent client (guest-exec over UNIX domain socket)."""

    def __init__(self, sock_path):
        self.sock_path = sock_path
        self.sock = None
        self.buf = b""

    def close(self):
        if self.sock is not None:
            try:
                self.sock.close()
            except OSError:
                pass
        self.sock = None
        self.buf = b""

    def _send(self, msg):
        self.sock.sendall((json.dumps(msg) + "\n").encode("utf-8"))

    def _recv_json(self, deadline):
        while True:
            while b"\n" not in self.buf:
                rem = deadline - time.time()
                if rem <= 0:
                    raise TimeoutError("QGA response timeout")
                self.sock.settimeout(rem)
                chunk = self.sock.recv(65536)
                if not chunk:
                    raise ConnectionError("QGA connection closed")
                self.buf += chunk
            line, self.buf = self.buf.split(b"\n", 1)
            line = line.strip(b"\xff \r\t")
            if not line:
                continue
            try:
                return json.loads(line.decode("utf-8"))
            except ValueError:
                continue

    def sync(self, timeout=5):
        if self.sock is None:
            self.sock = socket.socket(socket.AF_UNIX)
            self.sock.settimeout(timeout)
            self.sock.connect(self.sock_path)
        token = random.randint(1, 2**31 - 1)
        self._send({"execute": "guest-sync", "arguments": {"id": token}})
        deadline = time.time() + timeout
        while self._recv_json(deadline).get("return") != token:
            pass

    def ready(self):
        try:
            self.sync()
            return True
        except (OSError, TimeoutError, ConnectionError):
            self.close()
            return False

    def call(self, command, args=None, timeout=10):
        msg = {"execute": command}
        if args is not None:
            msg["arguments"] = args
        self._send(msg)
        deadline = time.time() + timeout
        while True:
            resp = self._recv_json(deadline)
            if "error" in resp:
                raise RuntimeError(f"QGA {command}: {resp['error']}")
            if "return" in resp:
                return resp["return"]

    def run(self, shell_cmd, timeout=30):
        """Runs shell_cmd as root inside guest; returns (exit_code, stdout) or None."""
        try:
            if self.sock is None:
                self.sync()
            pid = self.call("guest-exec", {
                "path": "/bin/sh",
                "arg": ["-c", shell_cmd],
                "capture-output": True,
            })["pid"]
            deadline = time.time() + timeout
            delay = 0.05
            while time.time() < deadline:
                st = self.call("guest-exec-status", {"pid": pid})
                if st.get("exited"):
                    out = base64.b64decode(st.get("out-data", "")).decode("utf-8", "replace")
                    if st.get("exitcode", 0) != 0 and st.get("err-data"):
                        err = base64.b64decode(st.get("err-data", "")).decode("utf-8", "replace").strip()
                        if err:
                            print(f"  QGA stderr ({st.get('exitcode')}): {err[:200]}", flush=True)
                    return st.get("exitcode", -1), out
                time.sleep(delay)
                delay = min(0.5, delay * 1.5)
            print(f"  QGA timeout ({timeout} s): {shell_cmd[:80]}", flush=True)
        except (OSError, TimeoutError, ConnectionError, RuntimeError, KeyError) as exc:
            print(f"  QGA warning: {exc}", flush=True)
            self.close()
        return None


def user_command(user, command):
    """Wraps a command to execute inside the target user's Wayland + D-Bus session."""
    return (
        f"u=$(id -u {user}) && p=$(pgrep -n -x phoc 2>/dev/null || true) && "
        "gsk=$([ -n \"$p\" ] && tr '\\0' '\\n' < /proc/$p/environ 2>/dev/null | grep '^GSK_RENDERER=' || true) && "
        "wl=$(ls -1t /run/user/$u/wayland-[0-9] 2>/dev/null | head -n1 | xargs -r basename || true) && "
        "runuser -u " + user + " -- env "
        "XDG_RUNTIME_DIR=/run/user/$u DBUS_SESSION_BUS_ADDRESS=unix:path=/run/user/$u/bus "
        "${gsk:+$gsk} WAYLAND_DISPLAY=${wl:-wayland-0} " + command
    )


def _lock_probe_command(user):
    screensaver = user_command(
        user,
        "busctl --user call org.gnome.ScreenSaver /org/gnome/ScreenSaver "
        "org.gnome.ScreenSaver GetActive",
    )
    return (
        f"r=$({screensaver} 2>/dev/null); "
        "case \"$r\" in \"b true\") echo 'yes source=ScreenSaver'; exit 0;; "
        "\"b false\") echo 'no source=ScreenSaver'; exit 0;; esac; "
        f"s=$(loginctl show-user {user} -p Display --value 2>/dev/null); "
        "[ -n \"$s\" ] && echo \"$(loginctl show-session \"$s\" -p LockedHint --value) source=LockedHint\""
    )


def lock_status_with_source(qga, user):
    """Returns ('yes' | 'no' | None, source)."""
    res = qga.run(_lock_probe_command(user))
    if not res or res[0] != 0:
        return None, "-"
    parts = res[1].split()
    val = parts[0] if parts else ""
    src = parts[1].split("=", 1)[-1] if len(parts) > 1 else "-"
    return (val if val in ("yes", "no") else None), src


def lock_status(qga, user):
    """Returns 'yes', 'no', or None if unknown."""
    return lock_status_with_source(qga, user)[0]


def lock_screen(qga, user):
    """Locks the active Phosh session."""
    cmd = user_command(
        user,
        "busctl --user call org.gnome.ScreenSaver /org/gnome/ScreenSaver "
        "org.gnome.ScreenSaver Lock",
    )
    return qga.run(f"{cmd} || loginctl lock-session \"$(loginctl show-user {user} -p Display --value)\"")


def process_running(qga, name):
    """Returns True/False if process matches name, or None on QGA failure."""
    res = qga.run(f"pgrep -f '(^|/){name}( |$)' >/dev/null")
    return None if res is None else res[0] == 0


class Qmp:
    """QEMU Machine Protocol (QMP) client for screen dumps and synthetic HID input."""

    def __init__(self, sock_path, work_dir=None):
        self._own_dir = work_dir is None
        self.work_dir = work_dir or tempfile.mkdtemp(prefix="pardusm-qmp-")
        self.sock = socket.socket(socket.AF_UNIX)
        self.sock.settimeout(60)
        deadline = time.time() + 60
        while True:
            try:
                self.sock.connect(sock_path)
                break
            except (FileNotFoundError, ConnectionRefusedError):
                if time.time() > deadline:
                    raise
                time.sleep(1)
        self.fh = self.sock.makefile("rwb", buffering=0)
        self._read_msg()
        self.cmd("qmp_capabilities")

    def _read_msg(self):
        line = self.fh.readline()
        if not line:
            raise RuntimeError("QMP connection closed")
        return json.loads(line.decode("utf-8"))

    def cmd(self, name, args=None):
        msg = {"execute": name}
        if args is not None:
            msg["arguments"] = args
        self.fh.write((json.dumps(msg) + "\n").encode("utf-8"))
        while True:
            resp = self._read_msg()
            if "return" in resp:
                return resp["return"]
            if "error" in resp:
                print(f"  QMP warning ({name}): {resp['error']}", flush=True)
                return None

    def key(self, qcode, hold_ms=100):
        self.cmd("send-key", {
            "keys": [{"type": "qcode", "data": qcode}],
            "hold-time": hold_ms,
        })

    def move(self, x, y):
        self.cmd("input-send-event", {"events": [
            {"type": "abs", "data": {"axis": "x", "value": int(x)}},
            {"type": "abs", "data": {"axis": "y", "value": int(y)}},
        ]})

    def button(self, pressed):
        self.cmd("input-send-event", {"events": [
            {"type": "btn", "data": {"button": "left", "down": bool(pressed)}},
        ]})

    def click(self, x, y):
        self.move(x, y)
        time.sleep(0.15)
        self.button(True)
        time.sleep(0.18)
        self.button(False)

    def screenshot(self, save_path=None):
        ppm = os.path.join(self.work_dir, "screen.ppm")
        if os.path.exists(ppm):
            os.remove(ppm)
        self.cmd("screendump", {"filename": ppm})
        for _ in range(20):
            if os.path.exists(ppm) and os.path.getsize(ppm) > 0:
                break
            time.sleep(0.5)
        if not os.path.exists(ppm) or os.path.getsize(ppm) == 0:
            raise RuntimeError("screendump produced empty output")
        for _ in range(3):
            try:
                with Image.open(ppm) as raw:
                    img = raw.convert("RGB")
                    img.load()
                break
            except (OSError, ValueError):
                time.sleep(0.2)
        else:
            img = Image.open(ppm).convert("RGB")
            img.load()
        if save_path:
            img.save(save_path)
            print(f"  {save_path}  (brightness={brightness(img):.1f})", flush=True)
        return img

    def close(self):
        try:
            self.fh.close()
            self.sock.close()
        except OSError:
            pass
        if self._own_dir and os.path.isdir(self.work_dir):
            for entry in os.listdir(self.work_dir):
                try:
                    os.remove(os.path.join(self.work_dir, entry))
                except OSError:
                    pass
            try:
                os.rmdir(self.work_dir)
            except OSError:
                pass


def brightness(img):
    return sum(ImageStat.Stat(img).mean) / 3.0


def diff(img_a, img_b):
    return sum(ImageStat.Stat(ImageChops.difference(img_a, img_b)).mean) / 3.0


def unlock_disk(qmp, qga, passphrase, intermediate_dir=None, timeout=900):
    """Unlocks a LUKS2 encrypted image at the initramfs unl0kr prompt."""
    deadline = time.time() + timeout
    sample = None
    attempts = 0
    while time.time() < deadline:
        time.sleep(8)
        if qga.ready():
            print(f"  disk unlocked ({attempts} attempts); qemu-guest-agent responding", flush=True)
            return True
        try:
            img = qmp.screenshot()
        except RuntimeError:
            continue
        lum = brightness(img)
        if sample is None:
            if lum < 3.0:
                continue
            time.sleep(3)
            sample = qmp.screenshot()
            if intermediate_dir:
                sample.save(os.path.join(intermediate_dir, "d0_disk-passphrase.png"))
        elif diff(img, sample) >= 4.0:
            continue
        if attempts >= 3:
            print("  ERROR: disk passphrase rejected 3 times", flush=True)
            return False
        attempts += 1
        print(f"  typing unl0kr passphrase (attempt {attempts}, brightness={lum:.1f})", flush=True)
        for ch in passphrase:
            qmp.key(ch, hold_ms=90)
            time.sleep(0.3)
        qmp.key("ret")
        time.sleep(20)
    print("  ERROR: timeout waiting to unlock encrypted disk", flush=True)
    return False


if __name__ == "__main__":
    if len(sys.argv) == 6 and sys.argv[1] in ("unlock-disk", "disk-ac"):
        _qmp = Qmp(sys.argv[2])
        _qga = Qga(sys.argv[3])
        try:
            sys.exit(0 if unlock_disk(_qmp, _qga, sys.argv[4], sys.argv[5]) else 1)
        finally:
            _qmp.close()
            _qga.close()
    print("Usage: qemu_qmp.py unlock-disk <qmp-sock> <qga-sock> <passphrase> <out-dir>", file=sys.stderr)
    sys.exit(2)
