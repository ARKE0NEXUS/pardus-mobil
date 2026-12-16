#!/bin/bash
# Unit tests for pardusm-bootimg: generates real Android boot.img files from
# synthetic kernel/initrd/DTB inputs, verifies headers with unpack_bootimg, and
# exercises safe A/B slot flashing via a mock qbootctl binary.
# Usage: ./tests/bootimg-test.sh   (requires: mkbootimg)
set -uo pipefail
ROOT_DIR="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
SCRIPT="$ROOT_DIR/paketler/pardusm-cihaz-sdm845/usr/sbin/pardusm-bootimg"
command -v mkbootimg >/dev/null && command -v unpack_bootimg >/dev/null \
    || { echo "mkbootimg/unpack_bootimg missing: sudo apt install mkbootimg" >&2; exit 1; }

TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT

# Ubuntu 24.04's mkbootimg package omits the gki module (only needed for v4 GKI certs)
if ! python3 -c 'import sys; sys.path.insert(0, "/usr/lib/python3/dist-packages"); import gki' 2>/dev/null \
   && ! mkbootimg --help >/dev/null 2>&1; then
    mkdir -p "$TMP/py/gki"
    : > "$TMP/py/gki/__init__.py"
    printf 'def generate_gki_certificate(*a, **k):\n    raise RuntimeError("GKI unsupported")\n' \
        > "$TMP/py/gki/generate_gki_certificate.py"
    export PYTHONPATH="$TMP/py${PYTHONPATH:+:$PYTHONPATH}"
fi

K=6.12-test
mkdir -p "$TMP/root/boot" "$TMP/root/usr/lib/linux-image-$K/qcom" \
         "$TMP/root/usr/share/pardusm/cihazlar" "$TMP/root/etc/default"
cp "$ROOT_DIR/paketler/pardusm-cihaz-sdm845/usr/share/pardusm/cihazlar/sdm845.conf" "$TMP/root/usr/share/pardusm/cihazlar/"
cp "$ROOT_DIR/paketler/pardusm-cihaz-sdm845/etc/default/pardusm-bootimg" "$TMP/root/etc/default/"
printf 'KERNEL' > "$TMP/root/boot/vmlinuz-$K"
printf 'INITRD' > "$TMP/root/boot/initrd.img-$K"
for dev in enchilada fajita; do printf "DTB-oneplus-$dev" > "$TMP/root/usr/lib/linux-image-$K/qcom/sdm845-oneplus-$dev.dtb"; done
for dev in tianma ebbg;     do printf "DTB-beryllium-$dev" > "$TMP/root/usr/lib/linux-image-$K/qcom/sdm845-xiaomi-beryllium-$dev.dtb"; done

PASS=0; FAIL=0
assert_ok() {
    local label="$1"; shift
    if "$@"; then
        printf '  [PASS] %s\n' "$label"; PASS=$((PASS + 1))
    else
        printf '  [FAIL] %s\n' "$label"; FAIL=$((FAIL + 1))
    fi
}
run_tool() { PARDUSM_ROOT="$TMP/root" PARDUSM_KVER="$K" sh "$SCRIPT" "$@"; }

echo "== --list"
LIST_OUT=$(run_tool --list)
assert_ok "lists 4 device models" [ "$(printf '%s\n' "$LIST_OUT" | wc -l)" -eq 4 ]
assert_ok "enchilada maps to oneplus,enchilada" grep -qx 'enchilada oneplus,enchilada' <<< "$LIST_OUT"
assert_ok "beryllium-ebbg maps to xiaomi,beryllium-ebbg" grep -qx 'beryllium-ebbg xiaomi,beryllium-ebbg' <<< "$LIST_OUT"

for model in enchilada fajita beryllium-tianma beryllium-ebbg; do
    echo "== --build $model"
    run_tool --build "$model" "$TMP/boot-$model.img" >/dev/null
    assert_ok "boot.img created" [ -s "$TMP/boot-$model.img" ]
    rm -rf "$TMP/unpacked"
    unpack_bootimg --boot_img "$TMP/boot-$model.img" --out "$TMP/unpacked" > "$TMP/info.txt"
    INFO=$(cat "$TMP/info.txt")
    assert_ok "kernel load address 0x00008000" grep -q 'kernel load address: 0x00008000' <<< "$INFO"
    assert_ok "ramdisk load address 0x01000000" grep -q 'ramdisk load address: 0x01000000' <<< "$INFO"
    assert_ok "second load address 0x00000000" grep -q 'second bootloader load address: 0x00000000' <<< "$INFO"
    assert_ok "kernel tags 0x00000100" grep -q 'kernel tags load address: 0x00000100' <<< "$INFO"
    assert_ok "page size 4096" grep -q 'page size: 4096' <<< "$INFO"
    assert_ok "header version 0" grep -q 'boot image header version: 0' <<< "$INFO"
    assert_ok "cmdline root=LABEL=pardusm-root" grep -q 'command line args: root=LABEL=pardusm-root rw quiet splash' <<< "$INFO"
    case "$model" in
        enchilada|fajita) assert_ok "serial console appended" grep -q 'console=ttyMSM0,115200' <<< "$INFO" ;;
        *)                assert_ok "no serial console" bash -c '! grep -q "console=" <<< "$1"' _ "$INFO" ;;
    esac
    EXPECTED_DTB=$(case "$model" in enchilada|fajita) echo "DTB-oneplus-$model" ;; *) echo "DTB-beryllium-${model#beryllium-}" ;; esac)
    assert_ok "kernel + appended DTB match" [ "$(cat "$TMP/unpacked/kernel")" = "KERNEL$EXPECTED_DTB" ]
    assert_ok "ramdisk matches initrd" [ "$(cat "$TMP/unpacked/ramdisk")" = "INITRD" ]
done

echo "== error cases"
assert_ok "rejects unknown model" bash -c '! PARDUSM_ROOT="$1" PARDUSM_KVER="$2" sh "$3" --build no-such-model "$4/x.img" 2>/dev/null' _ "$TMP/root" "$K" "$SCRIPT" "$TMP"
assert_ok "rejects missing kernel" bash -c '! PARDUSM_ROOT="$1" PARDUSM_KVER=9.9-missing sh "$2" --build enchilada "$3/x.img" 2>/dev/null' _ "$TMP/root" "$SCRIPT" "$TMP"
assert_ok "exits cleanly without device-tree (chroot)" bash -c 'PARDUSM_ROOT="$1" PARDUSM_KVER="$2" sh "$3" | grep -q "no device-tree"' _ "$TMP/root" "$K" "$SCRIPT"

echo "== A/B safe slot flashing (qbootctl)"
mkdir -p "$TMP/root/proc/device-tree" "$TMP/disk" "$TMP/bin" "$TMP/backup"
printf 'oneplus,enchilada\0' > "$TMP/root/proc/device-tree/compatible"
echo "root=LABEL=pardusm-root androidboot.slot_suffix=_a" > "$TMP/cmdline_a"
echo "root=LABEL=pardusm-root androidboot.slot_suffix=_b" > "$TMP/cmdline_b"
echo "root=LABEL=pardusm-root" > "$TMP/cmdline_single"
truncate -s 2097152 "$TMP/disk/boot_a" "$TMP/disk/boot_b" "$TMP/disk/boot"
printf 'old-a' | dd of="$TMP/disk/boot_a" conv=notrunc status=none
printf 'old-b' | dd of="$TMP/disk/boot_b" conv=notrunc status=none
cat > "$TMP/bin/qbootctl" <<'EOF'
#!/bin/sh
echo "$*" >> "${QBOOT_LOG:?}"
[ "${QBOOT_FAIL:-0}" = 1 ] && exit 1
exit 0
EOF
chmod +x "$TMP/bin/qbootctl"

assert_ok "writes inactive _b slot and invokes qbootctl -s b when _a active" \
    bash -c ': > "$1" && PATH="$2:$PATH" PARDUSM_ROOT="$3" PARDUSM_KVER="$4" PARDUSM_DISK_DIR="$5" PARDUSM_BACKUP_DIR="$6" PARDUSM_CMDLINE="$7" PARDUSM_TEST_FILE=1 QBOOT_LOG="$1" sh "$8" >/dev/null' \
    _ "$TMP/qb.log" "$TMP/bin" "$TMP/root" "$K" "$TMP/disk" "$TMP/backup" "$TMP/cmdline_a" "$SCRIPT"
assert_ok "qbootctl -s b logged" grep -qx -- '-s b' "$TMP/qb.log"
assert_ok "boot_a (active slot) untouched" bash -c 'cmp -s <(printf "old-a") <(head -c 5 "$1")' _ "$TMP/disk/boot_a"
assert_ok "boot_b has Android boot header" bash -c 'cmp -s <(printf "ANDROID!") <(head -c 8 "$1")' _ "$TMP/disk/boot_b"
assert_ok "backup holds prior boot_b contents" bash -c 'cmp -s <(printf "old-b") <(head -c 5 "$1")' _ "$TMP/backup/boot-backup.img"
assert_ok "second hook run skips identical image" \
    bash -c ': > "$1" && PARDUSM_CMDLINE="$2" PATH="$3:$PATH" PARDUSM_ROOT="$4" PARDUSM_KVER="$5" PARDUSM_DISK_DIR="$6" PARDUSM_BACKUP_DIR="$7" PARDUSM_TEST_FILE=1 QBOOT_LOG="$1" sh "$8" | grep -q "skipped" && [ ! -s "$1" ]' \
    _ "$TMP/qb2.log" "$TMP/cmdline_a" "$TMP/bin" "$TMP/root" "$K" "$TMP/disk" "$TMP/backup" "$SCRIPT"

assert_ok "writes _a slot when _b active" \
    bash -c ': > "$1" && PATH="$2:$PATH" PARDUSM_ROOT="$3" PARDUSM_KVER="$4" PARDUSM_DISK_DIR="$5" PARDUSM_BACKUP_DIR="$6" PARDUSM_CMDLINE="$7" PARDUSM_TEST_FILE=1 QBOOT_LOG="$1" sh "$8" >/dev/null && grep -qx -- "-s a" "$1"' \
    _ "$TMP/qb3.log" "$TMP/bin" "$TMP/root" "$K" "$TMP/disk" "$TMP/backup" "$TMP/cmdline_b" "$SCRIPT"

printf 'stale-b' > "$TMP/disk/boot_b"
truncate -s 4M "$TMP/disk/boot_b"
assert_ok "fails loudly if qbootctl -s fails" \
    bash -c ': > "$1" && ! env PATH="$2:$PATH" QBOOT_FAIL=1 PARDUSM_ROOT="$3" PARDUSM_KVER="$4" PARDUSM_DISK_DIR="$5" PARDUSM_BACKUP_DIR="$6" PARDUSM_CMDLINE="$7" PARDUSM_TEST_FILE=1 QBOOT_LOG="$1" sh "$8" 2>/dev/null' \
    _ "$TMP/qb4.log" "$TMP/bin" "$TMP/root" "$K" "$TMP/disk" "$TMP/backup" "$TMP/cmdline_a" "$SCRIPT"

truncate -s 4096 "$TMP/disk/boot"
assert_ok "rejects boot.img larger than partition" \
    bash -c '! PARDUSM_ROOT="$1" PARDUSM_KVER="$2" PARDUSM_DISK_DIR="$3" PARDUSM_BACKUP_DIR="$4" PARDUSM_CMDLINE="$5" PARDUSM_TEST_FILE=1 sh "$6" 2>/dev/null' \
    _ "$TMP/root" "$K" "$TMP/disk" "$TMP/backup" "$TMP/cmdline_single" "$SCRIPT"

echo "RESULT: $PASS passed, $FAIL failed"
[ "$FAIL" -eq 0 ]
