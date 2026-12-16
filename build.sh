#!/bin/bash
# Pardus Mobil imaj derleyici
# Kullanım:  sudo ./build.sh [cihaz]        (varsayılan cihaz: qemu)
# Cihazlar:  cihazlar/<ad>/cihaz.conf
set -euo pipefail
trap 'echo "HATA: build.sh satır $LINENO, çıkış kodu $?" >&2' ERR

KOK="$(cd "$(dirname "$(readlink -f "$0")")" && pwd)"
CIHAZ="${1:-qemu}"

if [ "$(id -u)" -ne 0 ]; then
    echo "Root gerekli, sudo ile yeniden başlatılıyor..."
    exec sudo -E "$0" "$@"
fi

# Kök dosya sistemi bağlamaları özel bir mount namespace'te kalsın. Derleme
# sürerken başlayan bir servis (2026-12-14: polkitd) bağlamayı kendi
# namespace'ine kopyalarsa imaj ayrıldıktan sonra da bağlı kalır ve
# resize2fs onu bozar.
if [ -z "${PARDUSM_OZEL_NS:-}" ] && command -v unshare >/dev/null; then
    export PARDUSM_OZEL_NS=1
    exec unshare --mount --propagation private -- bash "$(readlink -f "$0")" "$@"
fi

# shellcheck source=config/pardusm.conf
source "$KOK/config/pardusm.conf"
CIHAZ_DIZINI="$KOK/cihazlar/$CIHAZ"
[ -f "$CIHAZ_DIZINI/cihaz.conf" ] || { echo "HATA: cihaz bulunamadı: $CIHAZ_DIZINI/cihaz.conf"; exit 1; }
# shellcheck disable=SC1091
source "$CIHAZ_DIZINI/cihaz.conf"
# Eski adlarla yazılmış cihaz.conf dosyaları için geriye uyum
CIHAZ_PAKETLERI="${CIHAZ_PAKETLERI:-${CEKIRDEK_PAKETLERI:-} ${EK_PAKETLER:-}}"

# Linux dosya sisteminde çalış: /mnt/c (Windows) üzerinde izinler ve hız sorun çıkarır.
# Çıktı da burada kalır; GB'lık imajlar OneDrive'a senkronlanmasın.
# /var/tmp değil /srv: /var/tmp 30 günde bir temizlenir.
# Windows'tan erişim: \\wsl$\Ubuntu-24.04\srv\pardusm\cikti
IS="${PARDUSM_IS:-$PARDUSM_VERI/is}/$CIHAZ"
CIKTI="${PARDUSM_CIKTI:-$PARDUSM_VERI/cikti}/$CIHAZ"
ROOTFS="$IS/rootfs"
mkdir -p "$IS" "$CIKTI"

adim() { printf '\n\033[1;33m==> %s\033[0m\n' "$*"; }

# Disk alanı. WSL'de 'df /' sanal diskin kapasitesini (1 TB) gösterir; asıl sınır
# sanal diskin durduğu Windows diskidir (C:). C: dolarsa WSL G/Ç hatasıyla çöker.
# Sanal disk içinde daha önce silinmiş alan yeniden kullanılır, o yüzden başlangıç
# eşiği düşük; asıl koruma derleme boyunca çalışan bekçidir.
bos_mb() { echo $(( $(df --output=avail -k "$1" | tail -n1) / 1024 )); }
GEREKEN_MB=$(( ${PARDUSM_GEREKEN_GB:-2} * 1024 ))
ALT_SINIR_MB="${PARDUSM_ALT_SINIR_MB:-1024}"
for yol in /mnt/c "$IS"; do
    [ -d "$yol" ] || continue
    if [ "$(bos_mb "$yol")" -lt "$GEREKEN_MB" ]; then
        echo "HATA: $yol üzerinde $(bos_mb "$yol") MB boş, en az $GEREKEN_MB MB gerekli."
        echo "      (WSL sanal diski C: üzerinde durur; C: dolarsa WSL çöker.)"
        exit 1
    fi
done

KOK_IMAJ="$CIKTI/pardusm-$CIHAZ-rootfs.img"
bagi_coz() {
    if mountpoint -q "$ROOTFS" 2>/dev/null; then
        umount -R "$ROOTFS" 2>/dev/null || {
            # Meşgulse: içinde hâlâ çalışan süreçler var (yarıda kesilmiş derleme)
            echo "Kök dizin meşgul; içindeki süreçler durduruluyor..." >&2
            fuser -k -TERM -m "$ROOTFS" 2>/dev/null || true
            sleep 3
            fuser -k -KILL -m "$ROOTFS" 2>/dev/null || true
            sleep 1
            umount -R "$ROOTFS" 2>/dev/null || umount -lR "$ROOTFS" || true
        }
    fi
    # İmaj ve geçici LUKS kabına bağlı loop aygıtı kaldıysa ayır
    local l f
    for f in "$KOK_IMAJ" "$KOK_IMAJ.luks"; do
        for l in $(losetup -j "$f" 2>/dev/null | cut -d: -f1); do
            losetup -d "$l" 2>/dev/null || true
        done
    done
}
temizle() {
    [ -n "${BEKCI:-}" ] && kill "$BEKCI" 2>/dev/null || true
    # Yarıda kesildiysek kendi mmdebstrap sürecimizi (ve çocuklarını) durdur
    if [ -n "${MMDEBSTRAP_PID:-}" ] && kill -0 "$MMDEBSTRAP_PID" 2>/dev/null; then
        kill -TERM "$MMDEBSTRAP_PID" 2>/dev/null || true
        sleep 5
        kill -KILL "$MMDEBSTRAP_PID" 2>/dev/null || true
    fi
    # Yarıda kalan LUKS eşlemesi (5b adımı)
    if [ -n "${ESLEME:-}" ] && [ -e "/dev/mapper/$ESLEME" ]; then
        cryptsetup close "$ESLEME" 2>/dev/null || true
    fi
    bagi_coz
    rm -f "$KOK_IMAJ.luks"
}
trap temizle EXIT
trap 'exit 143' TERM INT

# Bekçi: C: üzerinde boş yer alt sınırın altına düşerse derlemeyi durdur.
if [ -d /mnt/c ]; then
    (
        while sleep 10; do
            if [ "$(bos_mb /mnt/c)" -lt "$ALT_SINIR_MB" ]; then
                echo "HATA: C: üzerinde $ALT_SINIR_MB MB'tan az yer kaldı, derleme durduruluyor." >&2
                kill -TERM $$ 2>/dev/null || true
                exit 0
            fi
        done
    ) &
    BEKCI=$!
fi

# LUKS disk şifrelemesi (deneysel): PARDUSM_SIFRELI=1 sudo -E ./build.sh <cihaz>
SIFRELI="${PARDUSM_SIFRELI:-0}"
# Deneysel Pardus Mobil kabuğu açılışta varsayılan oturum olsun mu (Phosh yedekte kalır):
# PARDUSM_KABUK=1 sudo -E ./build.sh <cihaz>
KABUK="${PARDUSM_KABUK:-0}"
# Çekirdek seçimi (GL5.01): varsayilan (cihazın varsayılan/Mobian çekirdeği) veya pardusm
# (scripts/cekirdek-derle.sh ile üretilip yerel depoya eklenen linux-image-*-pardusm-<cihaz>)
CEKIRDEK_SECIMI="${PARDUSM_CEKIRDEK:-varsayilan}"
case "$CEKIRDEK_SECIMI" in
    varsayilan|mobian|pardusm) ;;
    *) echo "HATA: geçersiz PARDUSM_CEKIRDEK='$CEKIRDEK_SECIMI' (beklenen: varsayilan, mobian, pardusm)" >&2; exit 1 ;;
esac
ARACLAR=(mmdebstrap mkfs.ext4 curl dpkg-deb)
if [ "$SIFRELI" = 1 ]; then ARACLAR+=(cryptsetup); fi
if [ "$CIKTI_TURU" = uefi ]; then ARACLAR+=(mkfs.vfat mmd mcopy sfdisk); fi
for arac in "${ARACLAR[@]}"; do
    command -v "$arac" >/dev/null || { echo "HATA: '$arac' yok. Önce: sudo ./scripts/hazirla.sh"; exit 1; }
done
if [ "$(dpkg --print-architecture)" != "$MIMARI" ]; then
    case "$MIMARI" in
        arm64) BINFMT=qemu-aarch64 ;;
        amd64) BINFMT=qemu-x86_64 ;;
        *) BINFMT="qemu-$MIMARI" ;;
    esac
    [ -e "/proc/sys/fs/binfmt_misc/$BINFMT" ] || {
        echo "HATA: $MIMARI öykünmesi (binfmt $BINFMT) kayıtlı değil. Önce: sudo ./scripts/hazirla.sh"
        exit 1
    }
fi

# ---------------------------------------------------------------------------
adim "1/6 Depo tanımları ($SURUM, $MIMARI)"
# İmaja yazılacak kalıcı depolar
KAYNAKLAR=(
    "deb $DEPO $SURUM $BILESENLER"
    "deb $DEPO $SURUM-deb $BILESENLER"
    "deb $GUVENLIK_DEPO $SURUM-deb $BILESENLER"
)
# Derleme sırasında kullanılan sabit ayna (yönlendirme yok)
D_DEPO="${DERLEME_AYNASI:+$DERLEME_AYNASI/pardus}"; D_DEPO="${D_DEPO:-$DEPO}"
D_GUVENLIK="${DERLEME_AYNASI:+$DERLEME_AYNASI/guvenlik}"; D_GUVENLIK="${D_GUVENLIK:-$GUVENLIK_DEPO}"
DERLEME_KAYNAKLARI=(
    "deb $D_DEPO $SURUM $BILESENLER"
    "deb $D_DEPO $SURUM-deb $BILESENLER"
    "deb $D_GUVENLIK $SURUM-deb $BILESENLER"
)
# Pardus Mobil'in kendi deposu (yerel, scripts/paket-derle.sh ile dolar)
PM_DEPO="$PARDUSM_VERI/depo/www"
PM_ANAHTAR="$PM_DEPO/pardusm-depo.gpg"
if [ ! -f "$PM_DEPO/dists/$PARDUSM_DEPO_DALI/InRelease" ] || [ ! -f "$PM_ANAHTAR" ]; then
    echo "HATA: Pardus Mobil deposu yok: $PM_DEPO"
    echo "      Önce: ./scripts/depo-hazirla.sh && ./scripts/paket-derle.sh"
    exit 1
fi
DERLEME_KAYNAKLARI+=("deb file://$PM_DEPO $PARDUSM_DEPO_DALI main")
if [ -n "$PARDUSM_DEPO_URL" ]; then
    KAYNAKLAR+=("deb [signed-by=/usr/share/keyrings/pardusm-depo.gpg] $PARDUSM_DEPO_URL $PARDUSM_DEPO_DALI main")
fi
printf '%s\n' "${DERLEME_KAYNAKLARI[@]}"

# ---------------------------------------------------------------------------
adim "2/6 Pardus imza anahtarı ve paket listesi doğrulama"
PARDUSM_MIMARI="$MIMARI" bash "$KOK/scripts/indeks-guncelle.sh"
DIZIN_INDEKS="$PARDUSM_VERI/indeks/$MIMARI"
TUM_PAKETLER="$DIZIN_INDEKS/tum.txt"

PARDUS_ANAHTAR=$(PARDUSM_MIMARI="$MIMARI" bash "$KOK/scripts/pardus-anahtar.sh")
# Derlemede güvenilen anahtarlar: Pardus + Pardus Mobil deposu
cat "$PARDUS_ANAHTAR" "$PM_ANAHTAR" > "$IS/anahtarlar.gpg"

liste_oku() { grep -hvE '^\s*(#|$)' "$@" | awk '{print $1}'; }
PARDUSM_CEKIRDEK_PAKET=""
if [ "$CEKIRDEK_SECIMI" = pardusm ]; then
    PARDUSM_CEKIRDEK_PAKET=$(grep -E "^linux-image-[0-9].*-pardusm-${CIHAZ}$" "$TUM_PAKETLER" | sort -V | tail -n1 || true)
    if [ -z "$PARDUSM_CEKIRDEK_PAKET" ]; then
        echo "HATA: PARDUSM_CEKIRDEK=pardusm istendi ama depoda linux-image-*-pardusm-${CIHAZ} yok." >&2
        echo "      Önce: sudo ./scripts/cekirdek-derle.sh --aile $CIHAZ cikti && reprepro ile depoya ekleyin." >&2
        exit 1
    fi
    echo "Seçilen Pardus Mobil çekirdeği: $PARDUSM_CEKIRDEK_PAKET"
fi
mapfile -t PAKETLER < <(
    {
        liste_oku "$KOK"/config/paketler/*.list
        if [ -n "${CIHAZ_PAKETLERI// /}" ]; then
            # shellcheck disable=SC2086
            printf '%s\n' $CIHAZ_PAKETLERI
        fi
        if [ -n "$PARDUSM_CEKIRDEK_PAKET" ]; then
            printf '%s\n' "$PARDUSM_CEKIRDEK_PAKET"
        fi
    } | grep -v '^$' | sort -u
)
EKSIK=()
for p in "${PAKETLER[@]}"; do grep -qxF "$p" "$TUM_PAKETLER" || EKSIK+=("$p"); done
if [ ${#EKSIK[@]} -gt 0 ]; then
    echo "HATA: Pardus / Pardus Mobil deposunda olmayan paketler: ${EKSIK[*]}"
    echo "      Pardus Mobil paketleri için: ./scripts/paket-derle.sh"
    exit 1
fi
echo "Kurulacak: ${PAKETLER[*]}"

# ---------------------------------------------------------------------------
adim "3/6 Kök dosya sistemi (mmdebstrap) - bu adım uzun sürer"
# Sistem doğrudan imaj dosyasının içine kurulur (loop bağlama): ayrı bir kök
# dizin + kopyası olmadığı için en yoğun anda gereken disk alanı yarıya iner.
# Dosya seyrek (sparse) oluşturulur, sadece yazılan kadar yer kaplar; 'discard'
# sayesinde silinen dosyaların (ör. .deb önbelleği) yeri de geri verilir.
bagi_coz
rm -rf "$ROOTFS" "$KOK_IMAJ" "$KOK_IMAJ.luks"
mkdir -p "$ROOTFS" "$IS"
# Parola komut satırında (/proc/PID/cmdline) görünmesin diye 0600 geçici dosyayla aktarılır
( umask 077; printf '%s:%s\n' "$KULLANICI" "$PAROLA" > "$IS/parola" )
truncate -s "${PARDUSM_IMAJ_UST_GB:-12}G" "$KOK_IMAJ"
mkfs.ext4 -q -L "$KOK_ETIKET" "$KOK_IMAJ"
mount -o loop,discard "$KOK_IMAJ" "$ROOTFS"
DAHIL=$(IFS=,; echo "${PAKETLER[*]}")

CIHAZ_KANCASI=()
if [ -f "$CIHAZ_DIZINI/ozellestir.sh" ]; then
    CIHAZ_KANCASI=(
        --customize-hook="cp '$CIHAZ_DIZINI/ozellestir.sh' \"\$1/tmp/cihaz-ozellestir.sh\""
        --customize-hook="chroot \"\$1\" /bin/bash /tmp/cihaz-ozellestir.sh"
    )
fi
# APT_SABIT (cihaz.conf, ör. "paket=<sürüm>"): Pardus'ta daha yüksek sürümü olan
# bir paketin belirli sürümü kurulsun diye derleme boyunca apt pin 1001. Kurulu
# sistemde aynı pin'i cihaz paketi /etc/apt/preferences.d ile taşır.
TERCIH_KANCASI=()
if [ -n "${APT_SABIT:-}" ]; then
    for s in $APT_SABIT; do
        printf 'Package: %s\nPin: version %s\nPin-Priority: 1001\n\n' "${s%%=*}" "${s#*=}"
    done > "$IS/apt-tercih"
    TERCIH_KANCASI=(
        --setup-hook="mkdir -p \"\$1/etc/apt/preferences.d\" && cp '$IS/apt-tercih' \"\$1/etc/apt/preferences.d/pardusm-derleme\""
        --customize-hook="rm -f \"\$1/etc/apt/preferences.d/pardusm-derleme\""
    )
fi
# Şifreleme kancası ozellestir.sh'den ÖNCE çalışmalı: o betik sonunda apt
# listelerini siler, sonrasında apt-get install paket bulamaz.
SIFRELEME_KANCASI=()
SIFRELI_UUID=""
if [ "$SIFRELI" = 1 ]; then
    SIFRELI_UUID=$(cat /proc/sys/kernel/random/uuid)
    SIFRELEME_KANCASI=(
        --customize-hook="cp '$KOK/hooks/sifreleme.sh' \"\$1/tmp/sifreleme.sh\""
        --customize-hook="chroot \"\$1\" env SIFRELI_UUID='$SIFRELI_UUID' CIHAZ='$CIHAZ' /bin/bash /tmp/sifreleme.sh"
    )
fi
OVERLAY=()
for d in "$KOK/overlay" "$CIHAZ_DIZINI/overlay"; do
    [ -d "$d" ] && OVERLAY+=(--customize-hook="cp -a '$d/.' \"\$1/\"")
done

# Pardus 25 (trixie tabanlı) birleşik /usr kullanır; mmdebstrap "yirmibes"
# adını tanımadığı için merged-usr kancasını açıkça veriyoruz.
mmdebstrap \
    --architectures="$MIMARI" \
    --variant=important \
    --skip=check/empty \
    --hook-dir=/usr/share/mmdebstrap/hooks/merged-usr \
    "${TERCIH_KANCASI[@]}" \
    --keyring="$IS/anahtarlar.gpg" \
    --include="$DAHIL" \
    --aptopt='Acquire::Retries "5"' \
    --dpkgopt='path-exclude=/usr/share/doc/*' \
    --dpkgopt='path-include=/usr/share/doc/*/copyright' \
    --customize-hook="chroot \"\$1\" env DEBIAN_FRONTEND=noninteractive apt-get -y -o Dpkg::Options::=--force-confold dist-upgrade" \
    "${OVERLAY[@]}" \
    "${SIFRELEME_KANCASI[@]}" \
    --customize-hook="cp '$KOK/hooks/ozellestir.sh' \"\$1/tmp/ozellestir.sh\"" \
    --customize-hook="( umask 077; cp '$IS/parola' \"\$1/tmp/.parola\" )" \
    --customize-hook="chroot \"\$1\" env KULLANICI='$KULLANICI' MAKINE_ADI='$MAKINE_ADI' DIL='$DIL' SAAT_DILIMI='$SAAT_DILIMI' KLAVYE='$KLAVYE' KOK_ETIKET='$KOK_ETIKET' CIHAZ='$CIHAZ' KABUK='$KABUK' /bin/bash /tmp/ozellestir.sh" \
    "${CIHAZ_KANCASI[@]}" \
    --customize-hook="rm -f \"\$1/tmp/cihaz-ozellestir.sh\" \"\$1/tmp/.parola\"" \
    --hook-dir=/usr/share/mmdebstrap/hooks/file-mirror-automount \
    "$SURUM-deb" "$ROOTFS" "${DERLEME_KAYNAKLARI[@]}" &
# Arka planda + wait: betik durdurulursa (TERM/INT) wait hemen döner, EXIT
# kancası (temizle) mmdebstrap'i durdurup imajı düzgünce ayırır. Ön planda
# çalışsaydı bash sinyali mmdebstrap bitene kadar erteler, süreçler sahipsiz kalırdı.
MMDEBSTRAP_PID=$!
wait "$MMDEBSTRAP_PID"
MMDEBSTRAP_PID=""
# Not: mmdebstrap temel (Essential) paketleri yalnızca bu dalda arar. dpkg, libc vb.
# "yirmibes-deb" dalında; "yirmibes" dalında sadece Pardus'un 9 özel paketi var.
# Pardus sürümleri (ör. base-files +pardus) yukarıdaki dist-upgrade ile gelir.
# file-mirror-automount: yerel file:// Pardus Mobil deposunu chroot'a bağlar;
# kendi kancalarımızdan SONRA gelmeli ki depo onlar çalışırken hâlâ bağlı olsun.

# mmdebstrap kendi listesini yazar; kalıcı depo dosyasını biz koyalım
printf '%s\n' "${KAYNAKLAR[@]}" > "$ROOTFS/etc/apt/sources.list"
rm -f "$ROOTFS"/etc/apt/sources.list.d/*.list "$ROOTFS"/etc/apt/sources.list.d/*.sources 2>/dev/null || true
if [ -n "$PARDUSM_DEPO_URL" ]; then
    install -Dm644 "$PM_ANAHTAR" "$ROOTFS/usr/share/keyrings/pardusm-depo.gpg"
fi

# ---------------------------------------------------------------------------
adim "4/6 Çekirdek, initrd ve önyükleme dosyaları"
if [ "$CEKIRDEK_SECIMI" = pardusm ]; then
    VMLINUZ=$(find "$ROOTFS/boot" -maxdepth 1 -name "vmlinuz-*-pardusm-${CIHAZ}" | sort -V | tail -n1)
else
    VMLINUZ=$(find "$ROOTFS/boot" -maxdepth 1 -name 'vmlinuz-*' ! -name '*-pardusm-*' | sort -V | tail -n1)
    [ -n "$VMLINUZ" ] || VMLINUZ=$(find "$ROOTFS/boot" -maxdepth 1 -name 'vmlinuz-*' | sort -V | tail -n1)
fi
[ -f "${VMLINUZ:-}" ] || { echo "HATA: çekirdek bulunamadı (PARDUSM_CEKIRDEK=$CEKIRDEK_SECIMI)"; exit 1; }
KVER=${VMLINUZ##*/vmlinuz-}
INITRD="$ROOTFS/boot/initrd.img-$KVER"
[ -f "$INITRD" ] || INITRD=$(find "$ROOTFS/boot" -maxdepth 1 -name 'initrd.img-*' | sort -V | tail -n1)
[ -f "${INITRD:-}" ] || { echo "HATA: initrd bulunamadı (çekirdek: $KVER)"; exit 1; }
echo "Çekirdek: $KVER (seçim: $CEKIRDEK_SECIMI)"
# Önceki derlemenin çıktılarını sil. DİKKAT: $KOK_IMAJ de $CIKTI içinde ve şu an
# bağlı; "*.img" gibi geniş bir desen onu da silerdi (tests/build-test.sh denetler).
rm -f "$CIKTI"/pardusm-"$CIHAZ"-boot-*.img "$CIKTI"/pardusm-"$CIHAZ"-{boot,dtbo,vbmeta,disk}.img "$CIKTI"/*.simg "$CIKTI"/*.luks "$CIKTI"/vmlinuz "$CIKTI"/initrd.img \
      "$CIKTI"/cmdline.txt "$CIKTI"/SHA256SUMS "$CIKTI"/kaynak-paketler.txt
# GPL: imaja giren her kaynak paketin adı ve sürümü (docs/KAYNAK-KODU.md)
chroot "$ROOTFS" dpkg-query -W -f='${source:Package} ${source:Version}\n' | sort -u > "$CIKTI/kaynak-paketler.txt"
echo "Kaynak paket listesi: $(wc -l < "$CIKTI/kaynak-paketler.txt") kaynak paket"
case "$CIKTI_TURU" in
    qemu)
        cp "$VMLINUZ" "$CIKTI/vmlinuz"
        cp "$INITRD" "$CIKTI/initrd.img"
        echo "$CEKIRDEK_KOMUT" > "$CIKTI/cmdline.txt"
        ;;
    android)
        # boot.img'leri, telefondaki güncellemenin de kullandığı pardusm-bootimg
        # üretir (cihaz paketindeki model tablosu tek doğruluk kaynağı).
        [ -x "$ROOTFS/usr/sbin/pardusm-bootimg" ] \
            || { echo "HATA: cihaz paketi pardusm-bootimg içermiyor"; exit 1; }
        if [ -z "${ANDROID_MODELLER:-}" ]; then
            ANDROID_MODELLER=$(chroot "$ROOTFS" /usr/sbin/pardusm-bootimg --liste | awk '{print $1}' | tr '\n' ' ')
        fi
        for m in $ANDROID_MODELLER; do
            chroot "$ROOTFS" env PARDUSM_KVER="$KVER" /usr/sbin/pardusm-bootimg --uret "$m" "/tmp/boot-$m.img"
            mv "$ROOTFS/tmp/boot-$m.img" "$CIKTI/pardusm-$CIHAZ-boot-$m.img"
            BOYUT=$(stat -c %s "$CIKTI/pardusm-$CIHAZ-boot-$m.img")
            echo "  boot-$m.img: $((BOYUT / 1024 / 1024)) MB"
            if [ "$BOYUT" -gt $(( ${ANDROID_BOOT_SINIR_MB:-64} * 1024 * 1024 )) ]; then
                echo "UYARI: boot-$m.img ${ANDROID_BOOT_SINIR_MB:-64} MB'tan büyük; boot bölümüne sığmayabilir."
                echo "       initramfs'i küçültün (/etc/initramfs-tools/conf.d, MODULES=list)."
            fi
        done
        ;;
    uefi)
        # UEFI (systemd-boot): 512 MB FAT32 EFI Sistem Bölümü (ESP) imajı hazırla
        mkdir -p "$ROOTFS/boot/efi"
        grep -q 'PARDUSM-EFI' "$ROOTFS/etc/fstab" 2>/dev/null \
            || printf 'LABEL=PARDUSM-EFI\t/boot/efi\tvfat\tumask=0077,nofail\t0\t2\n' >> "$ROOTFS/etc/fstab"
        case "$MIMARI" in
            amd64) EFI_AD=BOOTX64.EFI; SD_EFI="$ROOTFS/usr/lib/systemd/boot/efi/systemd-bootx64.efi" ;;
            arm64) EFI_AD=BOOTAA64.EFI; SD_EFI="$ROOTFS/usr/lib/systemd/boot/efi/systemd-bootaa64.efi" ;;
            *) echo "HATA: UEFI için desteklenmeyen mimari: $MIMARI"; exit 1 ;;
        esac
        [ -f "$SD_EFI" ] || { echo "HATA: systemd-boot EFI ikilisi yok: $SD_EFI"; exit 1; }
        ESP_IMAJ="$IS/esp.img"
        rm -f "$ESP_IMAJ"
        truncate -s 512M "$ESP_IMAJ"
        mkfs.vfat -F 32 -n PARDUSM-EFI "$ESP_IMAJ" >/dev/null
        mmd -i "$ESP_IMAJ" ::/EFI ::/EFI/BOOT ::/EFI/systemd ::/loader ::/loader/entries ::/pardusm
        mcopy -i "$ESP_IMAJ" "$SD_EFI" "::/EFI/BOOT/$EFI_AD"
        mcopy -i "$ESP_IMAJ" "$SD_EFI" "::/EFI/systemd/$(basename "$SD_EFI")"
        mcopy -i "$ESP_IMAJ" "$VMLINUZ" ::/pardusm/vmlinuz
        mcopy -i "$ESP_IMAJ" "$INITRD" ::/pardusm/initrd.img
        printf 'default pardusm.conf\ntimeout 3\nconsole-mode max\neditor no\n' > "$IS/loader.conf"
        printf 'title   Pardus Mobil (%s)\nlinux   /pardusm/vmlinuz\ninitrd  /pardusm/initrd.img\noptions %s\n' \
            "$KVER" "$CEKIRDEK_KOMUT" > "$IS/pardusm.conf"
        mcopy -i "$ESP_IMAJ" "$IS/loader.conf" ::/loader/loader.conf
        mcopy -i "$ESP_IMAJ" "$IS/pardusm.conf" ::/loader/entries/pardusm.conf
        ;;
    *) echo "HATA: bilinmeyen CIKTI_TURU: $CIKTI_TURU"; exit 1 ;;
esac

# ---------------------------------------------------------------------------
adim "5/6 ext4 kök imajını küçült"
KULLANILAN=$(df -h --output=used "$ROOTFS" | tail -n1 | tr -d ' ')
umount "$ROOTFS"
# Küçültmeden önce imaj HİÇBİR yerde bağlı olmamalı: bağlı bir dosya sistemini
# küçültmek onu bozar. Loop aygıtı ancak son bağlama da kalkınca serbest kalır.
udevadm settle 2>/dev/null || true
for l in $(losetup -j "$KOK_IMAJ" | cut -d: -f1); do losetup -d "$l" 2>/dev/null || true; done
sleep 1
if [ -n "$(losetup -j "$KOK_IMAJ")" ]; then
    echo "HATA: kök imaj başka bir süreçte hâlâ bağlı, küçültme yapılmadı:" >&2
    losetup -j "$KOK_IMAJ" >&2
    grep -l "$(losetup -j "$KOK_IMAJ" | cut -d: -f1 | head -n1)" /proc/[0-9]*/mountinfo 2>/dev/null \
        | cut -d/ -f3 | while read -r p; do echo "  pid $p: $(cat "/proc/$p/comm")" >&2; done
    exit 1
fi
e2fsck -fy "$KOK_IMAJ" >/dev/null || [ $? -le 1 ]   # 1 = düzeltildi, hata değil
resize2fs -M "$KOK_IMAJ" 2>&1 | tail -n1
e2fsck -fn "$KOK_IMAJ" >/dev/null || { echo "HATA: küçültmeden sonra dosya sistemi tutarsız" >&2; exit 1; }
# En küçük boyuta ~512 MB pay ekle (cihazda ilk açılışta zaten bölüm boyuna genişler)
BLOK_SAYISI=$(dumpe2fs -h "$KOK_IMAJ" 2>/dev/null | awk -F: '/^Block count/{gsub(/ /,"",$2); print $2}')
BLOK_BOYUTU=$(dumpe2fs -h "$KOK_IMAJ" 2>/dev/null | awk -F: '/^Block size/{gsub(/ /,"",$2); print $2}')
BOYUT_MB=$(( BLOK_SAYISI * BLOK_BOYUTU / 1024 / 1024 + 512 ))
truncate -s "${BOYUT_MB}M" "$KOK_IMAJ"
resize2fs "$KOK_IMAJ" >/dev/null 2>&1
echo "Kök imaj: $KOK_IMAJ (dosya sistemi ${BOYUT_MB} MB, kullanılan $KULLANILAN)"

if [ "$SIFRELI" = 1 ]; then
    adim "5b/6 LUKS2 şifreli kap (deneysel)"
    # ext4 imajı, başına LUKS2 başlığı (32 MB pay) eklenmiş bir kaba şifrelenerek
    # yazılır. Parola başlangıçta varsayılan PIN'dir; argon2id maliyeti sabit
    # (4 tur, 256 MB): CI'nin hızlı işlemcisinde ölçülüp telefonda dakikalar sürmesin.
    # DİKKAT: tüm imajlar aynı birim anahtarını paylaşır; telefonda ilk iş
    # "cryptsetup reencrypt" ile yenilenmeli (docs/SIFRELEME.md).
    LUKS_IMAJ="$KOK_IMAJ.luks"
    ESLEME="pardusm_derleme_$$"
    rm -f "$LUKS_IMAJ"
    truncate -s $(( $(stat -c %s "$KOK_IMAJ") + 32 * 1024 * 1024 )) "$LUKS_IMAJ"
    printf '%s' "$PAROLA" | cryptsetup luksFormat -q --type luks2 \
        --uuid "$SIFRELI_UUID" --label pardusm-sifreli \
        --cipher aes-xts-plain64 --key-size 512 \
        --pbkdf argon2id --pbkdf-memory 262144 --pbkdf-parallel 2 --pbkdf-force-iterations 4 \
        --key-file=- "$LUKS_IMAJ"
    printf '%s' "$PAROLA" | cryptsetup open --key-file=- "$LUKS_IMAJ" "$ESLEME"
    # conv=sparse KULLANMA: yazılmayan şifreli bloklar sıfır değil rastgele okunur
    dd if="$KOK_IMAJ" of="/dev/mapper/$ESLEME" bs=4M conv=fsync status=none
    e2fsck -fn "/dev/mapper/$ESLEME" >/dev/null || { cryptsetup close "$ESLEME"; echo "HATA: şifreli kaptaki dosya sistemi tutarsız" >&2; exit 1; }
    cryptsetup close "$ESLEME"
    mv -f "$LUKS_IMAJ" "$KOK_IMAJ"
    cryptsetup luksDump "$KOK_IMAJ" | grep -E '^(Version|UUID|Label|	Cipher|	PBKDF)' || true
fi

# ---------------------------------------------------------------------------
adim "6/6 Cihaza özel çıktı ($CIKTI_TURU)"
case "$CIKTI_TURU" in
    android)
        command -v img2simg >/dev/null || { echo "HATA: img2simg yok. sudo ./scripts/hazirla.sh"; exit 1; }
        # fastboot için seyrek (sparse) biçim; ham imaj yer kaplamasın diye silinir
        img2simg "$KOK_IMAJ" "$CIKTI/pardusm-$CIHAZ-rootfs.simg"
        ;;
    uefi)
        # Önyüklenebilir GPT disk imajı: 1 MiB GPT + 512 MiB FAT32 ESP + ext4 kök + 1 MiB yedek GPT
        KOK_BAYT=$(stat -c %s "$KOK_IMAJ")
        KOK_MB=$(( (KOK_BAYT + 1048575) / 1048576 ))
        ESP_BAS_MB=1
        ESP_BOY_MB=512
        KOK_BAS_MB=$((ESP_BAS_MB + ESP_BOY_MB))
        TOPLAM_MB=$((KOK_BAS_MB + KOK_MB + 1))
        DISK_IMAJ="$CIKTI/pardusm-$CIHAZ-disk.img"
        rm -f "$DISK_IMAJ"
        truncate -s "${TOPLAM_MB}M" "$DISK_IMAJ"
        dd if="$IS/esp.img" of="$DISK_IMAJ" bs=1M seek="$ESP_BAS_MB" conv=notrunc status=none
        if [ "$SIFRELI" = 1 ]; then
            dd if="$KOK_IMAJ" of="$DISK_IMAJ" bs=1M seek="$KOK_BAS_MB" conv=notrunc status=none
        else
            dd if="$KOK_IMAJ" of="$DISK_IMAJ" bs=1M seek="$KOK_BAS_MB" conv=notrunc,sparse status=none
        fi
        case "$MIMARI" in
            amd64) KOK_GPT_TUR=4F68BCE3-E8CD-4DB1-96E7-FBCAF984B709 ;;
            arm64) KOK_GPT_TUR=B921B045-1DF0-41C3-AF44-4C6F280D3FAE ;;
            *) KOK_GPT_TUR=0FC63DAF-8483-4772-8E79-3D69D8477DE4 ;;
        esac
        sfdisk --no-reread --no-tell-kernel "$DISK_IMAJ" >/dev/null <<GPT
label: gpt
unit: sectors
first-lba: 2048
start=$((ESP_BAS_MB * 2048)), size=$((ESP_BOY_MB * 2048)), type=C12A7328-F81F-11D2-BA4B-00A0C93EC93B, name="PARDUSM-EFI"
start=$((KOK_BAS_MB * 2048)), size=$((KOK_MB * 2048)), type=$KOK_GPT_TUR, name="pardusm-root"
GPT
        echo "UEFI disk imajı: $DISK_IMAJ (${TOPLAM_MB} MB: ${ESP_BOY_MB} MB EFI + ${KOK_MB} MB kök)"
        ;;
esac
if [ "$CIKTI_TURU" = android ] || [ "$CIKTI_TURU" = uefi ]; then
    rm -f "$KOK_IMAJ"
fi
( cd "$CIKTI" && find . -maxdepth 1 -type f ! -name 'SHA256SUMS*' ! -name '*.log' -printf '%P\n' | sort | xargs -r sha256sum -- > SHA256SUMS.yeni && mv SHA256SUMS.yeni SHA256SUMS )

if [ -n "${SUDO_UID:-}" ]; then chown -R "$SUDO_UID:$SUDO_GID" "$CIKTI"; fi
adim "Bitti. Çıktılar: $CIKTI"
ls -lh "$CIKTI"
