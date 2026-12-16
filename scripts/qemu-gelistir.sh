#!/bin/bash
# Pardus Mobil KVM hızlandırmalı geliştirici VM başlatıcı (A4.01, E11.02).
# Tek komutla telefon (720×1440), tablet (1280×800) veya akıllı tahta (1920×1080)
# profilinde QEMU açar; ağ (127.0.0.1 SSH yönlendirmesi), ses, dokunmatik tablet ve
# isteğe bağlı 9p ana bilgisayar paylaşım klasörü sağlar.
#
# Kullanım:
#   ./scripts/qemu-gelistir.sh [seçenekler]
# Örnekler:
#   ./scripts/qemu-gelistir.sh                                 # qemu-amd64, telefon, snapshot
#   ./scripts/qemu-gelistir.sh --cihaz amd64-uefi --ekran tahta --ram 4096
#   ./scripts/qemu-gelistir.sh --paylas "$PWD" --ssh-port 2222
set -euo pipefail

KOK="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
# shellcheck source=../config/pardusm.conf
source "$KOK/config/pardusm.conf"

CIHAZ="${PARDUSM_CIHAZ:-qemu-amd64}"
EKRAN="telefon"
RAM="${PARDUSM_RAM:-2048}"
CEKIRDEK="${PARDUSM_SMP:-4}"
SSH_PORT="2222"
PAYLAS=""
KALICI=0
EKRANSIZ=0
DENEME=0

yardim() {
    cat <<'EOF'
Kullanım: ./scripts/qemu-gelistir.sh [seçenekler]

Seçenekler:
  --cihaz <ad>       qemu-amd64 (varsayılan), amd64-uefi veya qemu (arm64)
  --ekran <profil>   telefon (720x1440), tablet (1280x800), tahta (1920x1080)
  --ram <MB>         Bellek miktarı (varsayılan: 2048)
  --cekirdek <N>     Sanal CPU çekirdeği (varsayılan: 4)
  --ssh-port <port>  127.0.0.1:<port> -> misafir 22 yönlendirmesi (0 = kapalı, varsayılan: 2222)
  --paylas <dizin>   virtio-9p ile misafire bağlanacak yerel dizin (etiket: pardusm)
  --kalici           Değişiklikleri imaja kalıcı yaz (varsayılan: snapshot, imaj bozulmaz)
  --ekransiz         Pencere açma, yalnızca seri konsol (-nographic)
  --deneme           QEMU'yu başlatma, üretilen komutu yazdır ve çık
  -h, --yardim       Bu yardımı göster

Misafir içinde paylaşılan dizini bağlamak için:
  sudo mkdir -p /mnt/pardusm && sudo mount -t 9p -o trans=virtio,version=9p2000.L pardusm /mnt/pardusm
EOF
}

while [ $# -gt 0 ]; do
    case "$1" in
        --cihaz)    [ $# -ge 2 ] || { echo "HATA: --cihaz değer ister" >&2; exit 2; }; CIHAZ="$2"; shift 2 ;;
        --ekran)    [ $# -ge 2 ] || { echo "HATA: --ekran değer ister" >&2; exit 2; }; EKRAN="$2"; shift 2 ;;
        --ram)      [ $# -ge 2 ] || { echo "HATA: --ram değer ister" >&2; exit 2; }; RAM="$2"; shift 2 ;;
        --cekirdek) [ $# -ge 2 ] || { echo "HATA: --cekirdek değer ister" >&2; exit 2; }; CEKIRDEK="$2"; shift 2 ;;
        --ssh-port) [ $# -ge 2 ] || { echo "HATA: --ssh-port değer ister" >&2; exit 2; }; SSH_PORT="$2"; shift 2 ;;
        --paylas)   [ $# -ge 2 ] || { echo "HATA: --paylas değer ister" >&2; exit 2; }; PAYLAS="$2"; shift 2 ;;
        --kalici)   KALICI=1; shift ;;
        --ekransiz) EKRANSIZ=1; shift ;;
        --deneme)   DENEME=1; shift ;;
        -h|--yardim|--help) yardim; exit 0 ;;
        *) echo "HATA: bilinmeyen seçenek: $1" >&2; exit 2 ;;
    esac
done

case "$EKRAN" in
    telefon) XRES=720;  YRES=1440 ;;
    tablet)  XRES=1280; YRES=800  ;;
    tahta)   XRES=1920; YRES=1080 ;;
    *) echo "HATA: geçersiz ekran profili: $EKRAN (telefon | tablet | tahta)" >&2; exit 2 ;;
esac

[[ "$RAM" =~ ^[0-9]+$ ]]      || { echo "HATA: geçersiz --ram: $RAM" >&2; exit 2; }
[[ "$CEKIRDEK" =~ ^[0-9]+$ ]] || { echo "HATA: geçersiz --cekirdek: $CEKIRDEK" >&2; exit 2; }
[[ "$SSH_PORT" =~ ^[0-9]+$ ]] || { echo "HATA: geçersiz --ssh-port: $SSH_PORT" >&2; exit 2; }

CIKTI="${PARDUSM_CIKTI:-$PARDUSM_VERI/cikti}/$CIHAZ"
MAKINE=()
HIZLANDIRMA=(-cpu max)
ACILIS=()
IMAJ=""

case "$CIHAZ" in
    qemu-amd64)
        QEMU_BIN="qemu-system-x86_64"
        MAKINE=(-M q35)
        [ "$(uname -m)" = x86_64 ] && [ -r /dev/kvm ] && [ -w /dev/kvm ] && HIZLANDIRMA=(-enable-kvm -cpu host)
        IMAJ="$CIKTI/pardusm-$CIHAZ-rootfs.img"
        CMDLINE="root=/dev/vda rw"
        [ -f "$CIKTI/cmdline.txt" ] && CMDLINE="$(cat "$CIKTI/cmdline.txt")"
        ACILIS=(-kernel "$CIKTI/vmlinuz" -initrd "$CIKTI/initrd.img" -append "$CMDLINE")
        ;;
    amd64-uefi)
        QEMU_BIN="qemu-system-x86_64"
        MAKINE=(-M q35)
        [ "$(uname -m)" = x86_64 ] && [ -r /dev/kvm ] && [ -w /dev/kvm ] && HIZLANDIRMA=(-enable-kvm -cpu host)
        IMAJ="$CIKTI/pardusm-$CIHAZ-disk.img"
        OVMF=""
        for f in /usr/share/OVMF/OVMF_CODE_4M.fd /usr/share/OVMF/OVMF_CODE.fd /usr/share/ovmf/OVMF.fd; do
            if [ -f "$f" ]; then OVMF="$f"; break; fi
        done
        if [ -z "$OVMF" ] && [ "$DENEME" -eq 0 ]; then
            echo "HATA: OVMF UEFI bellenimi bulunamadı (paket: ovmf)" >&2; exit 1
        fi
        ACILIS=(-drive "if=pflash,format=raw,readonly=on,file=${OVMF:-/usr/share/OVMF/OVMF_CODE_4M.fd}")
        ;;
    qemu)
        QEMU_BIN="qemu-system-aarch64"
        MAKINE=(-M virt)
        [ "$(uname -m)" = aarch64 ] && [ -r /dev/kvm ] && [ -w /dev/kvm ] && HIZLANDIRMA=(-enable-kvm -cpu host)
        IMAJ="$CIKTI/pardusm-$CIHAZ-rootfs.img"
        CMDLINE="root=/dev/vda rw"
        [ -f "$CIKTI/cmdline.txt" ] && CMDLINE="$(cat "$CIKTI/cmdline.txt")"
        ACILIS=(-kernel "$CIKTI/vmlinuz" -initrd "$CIKTI/initrd.img" -append "$CMDLINE")
        ;;
    *)
        echo "HATA: geliştirici VM için desteklenmeyen cihaz: $CIHAZ (qemu-amd64 | amd64-uefi | qemu)" >&2
        exit 2
        ;;
esac

if [ "$DENEME" -eq 0 ]; then
    command -v "$QEMU_BIN" >/dev/null || { echo "HATA: $QEMU_BIN yok (paket: qemu-system-x86 / qemu-system-arm)" >&2; exit 1; }
    [ -f "$IMAJ" ] || { echo "HATA: imaj yok: $IMAJ (önce: sudo ./build.sh $CIHAZ)" >&2; exit 1; }
    if [ "$CIHAZ" != amd64-uefi ]; then
        [ -f "$CIKTI/vmlinuz" ] && [ -f "$CIKTI/initrd.img" ] || { echo "HATA: vmlinuz/initrd.img eksik: $CIKTI" >&2; exit 1; }
    fi
fi

DISK_SEC="if=virtio,format=raw,file=$IMAJ"
[ "$KALICI" -eq 0 ] && DISK_SEC="$DISK_SEC,snapshot=on"

AG_SEC="user,id=ag0"
[ "$SSH_PORT" -gt 0 ] && AG_SEC="$AG_SEC,hostfwd=tcp:127.0.0.1:${SSH_PORT}-:22"

KOMUT=(
    "$QEMU_BIN"
    "${MAKINE[@]}" "${HIZLANDIRMA[@]}"
    -smp "$CEKIRDEK" -m "$RAM"
    "${ACILIS[@]}"
    -drive "$DISK_SEC"
    -netdev "$AG_SEC" -device "virtio-net-pci,netdev=ag0"
    -device "virtio-gpu-pci,xres=$XRES,yres=$YRES"
    -device virtio-keyboard-pci -device virtio-tablet-pci
    -device intel-hda -device hda-duplex
)

if [ -n "$PAYLAS" ]; then
    if [ "$DENEME" -eq 0 ] && [ ! -d "$PAYLAS" ]; then
        echo "HATA: paylaşım dizini yok: $PAYLAS" >&2; exit 1
    fi
    KOMUT+=(-virtfs "local,path=$PAYLAS,mount_tag=pardusm,security_model=mapped-xattr")
fi

if [ "$EKRANSIZ" -eq 1 ]; then
    KOMUT+=(-display none -serial mon:stdio)
else
    KOMUT+=(-display "gtk,gl=off" -serial mon:stdio)
fi

if [ "$DENEME" -eq 1 ]; then
    printf 'KOMUT:'
    for a in "${KOMUT[@]}"; do
        case "$a" in
            *[[:space:]\"\'\$\\\`]*) printf ' %q' "$a" ;;
            *) printf ' %s' "$a" ;;
        esac
    done
    printf '\n'
    exit 0
fi

echo "==> Pardus Mobil geliştirici VM ($CIHAZ, ${XRES}x${YRES}, ${RAM} MB RAM, ${CEKIRDEK} CPU)"
[ "$KALICI" -eq 0 ] && echo "    Kip: snapshot (imaj dosyası değiştirilmez)"
[ "$SSH_PORT" -gt 0 ] && echo "    SSH: ssh -p $SSH_PORT $KULLANICI@127.0.0.1 (misafirde ssh etkinse)"
[ -n "$PAYLAS" ] && echo "    9p paylaşım: $PAYLAS -> mount -t 9p -o trans=virtio,version=9p2000.L pardusm /mnt/pardusm"
exec "${KOMUT[@]}"
