#!/bin/bash
# x86_64 UEFI GPT disk imajını (pardusm-amd64-uefi-disk.img) uçtan uca doğrular:
#   1. GPT bölüm tablosu ve FAT32 EFI Sistem Bölümü (systemd-boot, çekirdek, girdi)
#   2. Gerçek OVMF (UEFI) önyüklemesi -> systemd-boot -> Linux amd64 çekirdeği
#   3. İlk açılışta GPT bölüm + ext4 büyümesi (growpart + resize2fs), /boot/efi
#      bağlanması, servislerin (phosh/kabuk, nftables, NetworkManager) açılması,
#      pardusm-uefi-guncelle ile geri dönüş çekirdeği girdisi üretilmesi
#   4. Türkçe yerelleştirme denetimi (turkce-denetle.sh, root iken)
# İmajın aslı değişmez (geçici kopya 8 GB seyrek disk olarak denenir).
# Kullanım: sudo ./scripts/qemu-uefi-test.sh
set -euo pipefail
KOK="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
CIHAZ="${PARDUSM_CIHAZ:-amd64-uefi}"
CIKTI="${PARDUSM_CIKTI:-/srv/pardusm/cikti}/$CIHAZ"
DISK="$CIKTI/pardusm-$CIHAZ-disk.img"
GUNLUK="$CIKTI/uefi-seri.log"
SURE="${PARDUSM_TEST_SURE:-600}"
KULLANICI="$(sed -n 's/^KULLANICI=//p' "$KOK/config/pardusm.conf" | tr -d '"' || true)"
KULLANICI="${KULLANICI:-pardus}"
PIN="$(sed -n 's/^PAROLA=//p' "$KOK/config/pardusm.conf" | tr -d '"' || true)"
PIN="${PIN:-147147}"

[ -f "$DISK" ] || { echo "HATA: UEFI disk imajı yok: $DISK (önce: sudo ./build.sh $CIHAZ)" >&2; exit 1; }
for arac in qemu-system-x86_64 sfdisk mdir mtype python3; do
    command -v "$arac" >/dev/null || { echo "HATA: '$arac' yok. sudo ./scripts/hazirla.sh" >&2; exit 1; }
done

echo "== 1/4 GPT ve FAT32 EFI Sistem Bölümü durağan denetimi"
sfdisk -l "$DISK" | grep -q 'Disklabel type: gpt' || { echo "HATA: GPT etiketi yok" >&2; exit 1; }
sfdisk -l "$DISK" | grep -q 'EFI System' || { echo "HATA: EFI System bölümü yok" >&2; exit 1; }
ESP_OFSET=$((1024 * 1024))
ESP_KAYNAK="${DISK}@@${ESP_OFSET}"
for yol in ::/EFI/BOOT/BOOTX64.EFI ::/EFI/systemd/systemd-bootx64.efi \
           ::/loader/loader.conf ::/loader/entries/pardusm.conf \
           ::/pardusm/vmlinuz ::/pardusm/initrd.img; do
    MTOOLS_SKIP_CHECK=1 mdir -i "$ESP_KAYNAK" "$yol" >/dev/null \
        || { echo "HATA: ESP içinde eksik: $yol" >&2; exit 1; }
done
GIRD_ICERIK=$(MTOOLS_SKIP_CHECK=1 mtype -i "$ESP_KAYNAK" ::/loader/entries/pardusm.conf)
grep -q '^linux   /pardusm/vmlinuz$' <<<"$GIRD_ICERIK" || { echo "HATA: pardusm.conf linux satırı eksik" >&2; exit 1; }
grep -q '^initrd  /pardusm/initrd.img$' <<<"$GIRD_ICERIK" || { echo "HATA: pardusm.conf initrd satırı eksik" >&2; exit 1; }
grep -q 'root=LABEL=pardusm-root' <<<"$GIRD_ICERIK" || { echo "HATA: pardusm.conf root=LABEL=pardusm-root eksik" >&2; exit 1; }
echo "  [GEÇTİ] GPT + FAT32 ESP + systemd-boot girdileri tamam"

# Şifreli UEFI imajında unl0kr parolası ekranda girilir; seri konsoldan otomatik açılamaz
if [ "$(id -u)" -eq 0 ]; then
    echo "== 2/4 Türkçe yerelleştirme denetimi (GPT 2. bölüm)"
    bash "$KOK/scripts/turkce-denetle.sh" "$DISK" | tee "$CIKTI/denetim-turkce.log"
else
    echo "== 2/4 Türkçe yerelleştirme denetimi atlandı (root değil)"
fi

if [ "${PARDUSM_SIFRELI:-0}" = 1 ]; then
    echo "Şifreli UEFI imajı: etkileşimsiz OVMF oturum açma atlandı (durağan + Türkçe denetim geçti)."
    exit 0
fi

echo "== 3/4 OVMF UEFI + systemd-boot canlı açılış ve GPT genişletme testi"
OVMF_KOD=""
OVMF_DEG=""
for c in /usr/share/OVMF/OVMF_CODE_4M.fd /usr/share/OVMF/OVMF_CODE.fd /usr/share/ovmf/OVMF.fd; do
    if [ -f "$c" ]; then
        OVMF_KOD="$c"
        v="${c/CODE/VARS}"
        [ "$v" != "$c" ] && [ -f "$v" ] && OVMF_DEG="$v"
        break
    fi
done
[ -n "$OVMF_KOD" ] || { echo "HATA: OVMF UEFI yazılımı yok (ovmf paketini kurun)" >&2; exit 1; }

IS=$(mktemp -d)
trap 'rm -rf "$IS"' EXIT
cp --sparse=always "$DISK" "$IS/disk.img"
# Gerçek USB/SSD'ye yazım benzetimi: diski 8 GB yap (growpart + resize2fs sınanır)
truncate -s 8G "$IS/disk.img"

OVMF_SEC=(-drive "if=pflash,format=raw,readonly=on,file=$OVMF_KOD")
if [ -n "$OVMF_DEG" ]; then
    cp "$OVMF_DEG" "$IS/OVMF_VARS.fd"
    OVMF_SEC+=(-drive "if=pflash,format=raw,file=$IS/OVMF_VARS.fd")
fi

HIZ=(-cpu max)
[ "$(uname -m)" = "x86_64" ] && [ -w /dev/kvm ] && HIZ=(-enable-kvm -cpu host)

: > "$GUNLUK"
python3 - "$IS/disk.img" "$GUNLUK" "$SURE" "$KULLANICI" "$PIN" "${PARDUSM_RAM:-2048}" \
    "${OVMF_SEC[*]}" "${HIZ[*]}" <<'PY'
import os
import pty
import re
import select
import shlex
import subprocess
import sys
import time

disk, gunluk_yolu, sure_s, kullanici, pin, ram, ovmf_s, hiz_s = sys.argv[1:9]
sure = int(sure_s)

komut = [
    "qemu-system-x86_64", "-M", "q35", *shlex.split(hiz_s), "-smp", "4", "-m", ram,
    *shlex.split(ovmf_s),
    "-drive", f"if=virtio,format=raw,file={disk}",
    "-netdev", "user,id=ag0", "-device", "virtio-net-pci,netdev=ag0",
    "-device", "virtio-gpu-pci,xres=1280,yres=800", "-display", "none",
    "-device", "qemu-xhci", "-device", "usb-kbd",
    "-serial", "stdio", "-monitor", "none", "-nodefaults",
]
print("  QEMU:", " ".join(komut), flush=True)

ana_fd, alt_fd = pty.openpty()
proc = subprocess.Popen(komut, stdin=alt_fd, stdout=alt_fd, stderr=subprocess.DEVNULL)
os.close(alt_fd)

gunluk = open(gunluk_yolu, "wb")
tampon = ""


def bekle(desen, zaman_asimi):
    global tampon
    bitis = time.time() + zaman_asimi
    rx = re.compile(desen)
    while time.time() < bitis:
        if proc.poll() is not None:
            raise RuntimeError(f"QEMU erken kapandı (kod={proc.returncode})")
        r, _, _ = select.select([ana_fd], [], [], 0.5)
        if ana_fd in r:
            try:
                veri = os.read(ana_fd, 4096)
            except OSError:
                veri = b""
            if veri:
                gunluk.write(veri)
                gunluk.flush()
                tampon += veri.decode("utf-8", "replace")
                if len(tampon) > 65536:
                    tampon = tampon[-32768:]
                if rx.search(tampon):
                    return True
    return False


def gonder(metin):
    # 16550A seri UART 16 baytlık FIFO taşmasın diye küçük parçalarla gönder
    veri = metin.encode("utf-8")
    for i in range(0, len(veri), 16):
        os.write(ana_fd, veri[i:i + 16])
        time.sleep(0.03)


try:
    t0 = time.time()
    if not bekle(r"pardusm login:", sure):
        raise RuntimeError(f"{sure} sn içinde 'pardusm login:' gelmedi")
    print(f"  UEFI + systemd-boot + Linux açılışı: {time.time() - t0:.1f} sn", flush=True)

    tampon = ""
    gonder(kullanici + "\n")
    if not bekle(r"(Password|Parola):", 30):
        raise RuntimeError("Parola istemi gelmedi")
    tampon = ""
    gonder(pin + "\n")
    if not bekle(r"[$#] ", 45):
        raise RuntimeError("Oturum kabuk istemi gelmedi")

    # İlk açılış genişletmesi ve grafik oturumun yerleşmesi için bekle, sonra denetle
    tampon = ""
    betik = "\n".join([
        "cat <<'T' > /tmp/uefi-t.sh",
        "#!/bin/sh",
        "for i in $(seq 1 30); do [ -f /var/lib/pardusm/genisletildi ] && break; sleep 2; done",
        "for i in $(seq 1 20); do systemctl is-active -q phosh.service || systemctl is-active -q pardusm-kabuk.service && break; sleep 2; done",
        f"echo '{pin}' | sudo -S /usr/sbin/pardusm-uefi-guncelle >/tmp/uefi-gunc.log 2>&1; GUNC_KOD=$?",
        "printf '%s-%s ' UEFI RAPOR",
        "printf 'mimari=%s ' \"$(uname -m)\"",
        "printf 'efi=%s ' \"$(test -d /sys/firmware/efi && echo evet || echo hayir)\"",
        "printf 'esp=%s ' \"$(findmnt -no FSTYPE /boot/efi 2>/dev/null || echo yok)\"",
        "printf 'genislet=%s ' \"$(test -f /var/lib/pardusm/genisletildi && echo evet || echo hayir)\"",
        "printf 'kok_gb=%s ' \"$(df -BG --output=size / | tail -n1 | tr -dc 0-9)\"",
        "printf 'cihaz=%s ' \"$(sed -n 's/^PARDUSM_CIHAZ=//p' /etc/pardusm-release 2>/dev/null || echo yok)\"",
        "printf 'duvar=%s ' \"$(systemctl is-active pardusm-guvenlik-duvari.service 2>/dev/null || echo yok)\"",
        "printf 'duvar_tablo=%s ' \"$(echo '" + pin + "' | sudo -S nft list table inet pardusm >/dev/null 2>&1 && echo var || echo yok)\"",
        "printf 'ag=%s ' \"$(systemctl is-active NetworkManager.service 2>/dev/null || echo yok)\"",
        "printf 'oturum=%s ' \"$(systemctl is-active phosh.service pardusm-kabuk.service 2>/dev/null | grep -m1 '^active$' || echo yok)\"",
        "printf 'gunc=%s ' \"$GUNC_KOD\"",
        "printf 'onceki=%s ' \"$(echo '" + pin + "' | sudo -S sh -c 'test -f /boot/efi/loader/entries/pardusm-onceki.conf && test -f /boot/efi/pardusm/vmlinuz.onceki' 2>/dev/null && echo evet || echo hayir)\"",
        "printf '%s-%s\\n' UEFI RAPOR-SON",
        "test -f /var/lib/pardusm/genisletildi || journalctl -u pardusm-genislet.service --no-pager -n 20",
        "T",
        "sh /tmp/uefi-t.sh",
        "",
    ])
    gonder(betik)
    if not bekle(r"UEFI-RAPOR .*? UEFI-RAPOR-SON", 150):
        son = "\n".join(tampon.splitlines()[-30:])
        raise RuntimeError(f"UEFI-RAPOR satırı gelmedi. Son konsol:\n{son}")

    m = re.search(r"UEFI-RAPOR (.*?) UEFI-RAPOR-SON", tampon, re.S)
    temiz = re.sub(r"\x1b\[[0-9;?]*[a-zA-Z]", "", m.group(1)).replace("\r", " ")
    satir = " ".join(temiz.split())
    print("  Durum:", satir, flush=True)
    alanlar = dict(p.split("=", 1) for p in satir.split() if "=" in p)

    # Temiz kapat
    gonder(f"echo '{pin}' | sudo -S poweroff\n")
    try:
        proc.wait(timeout=30)
    except subprocess.TimeoutExpired:
        proc.terminate()

    beklenen = {
        "mimari": "x86_64",
        "efi": "evet",
        "esp": "vfat",
        "genislet": "evet",
        "cihaz": "amd64-uefi",
        "duvar": "active",
        "duvar_tablo": "var",
        "ag": "active",
        "oturum": "active",
        "gunc": "0",
        "onceki": "evet",
    }
    hatalar = []
    for k, v in beklenen.items():
        if alanlar.get(k) == v:
            print(f"  [GEÇTİ] {k:<10} {alanlar.get(k)}", flush=True)
        else:
            print(f"  [KALDI] {k:<10} {alanlar.get(k)} (beklenen: {v})", flush=True)
            hatalar.append(k)
    kok_gb = int(alanlar.get("kok_gb") or "0")
    if kok_gb >= 6:
        print(f"  [GEÇTİ] {'kok_gb':<10} {kok_gb}G (>= 6G; GPT + ext4 büyüdü)", flush=True)
    else:
        print(f"  [KALDI] {'kok_gb':<10} {kok_gb}G (beklenen >= 6G)", flush=True)
        hatalar.append("kok_gb")
    if hatalar:
        sys.exit(1)
finally:
    if proc.poll() is None:
        proc.terminate()
        try:
            proc.wait(timeout=10)
        except subprocess.TimeoutExpired:
            proc.kill()
    os.close(ana_fd)
    gunluk.close()
PY

echo "== 4/4 SONUÇ: GEÇTİ (x86_64 UEFI disk imajı OVMF + systemd-boot ile doğrulandı)"
