# Pardus Mobil — x86_64 UEFI Kurulum Kılavuzu (Tablet, Dizüstü ve Akıllı Tahta)

`pardusm-amd64-uefi-disk.img` doğrudan önyüklenebilir GPT disk imajıdır:
- **Bölüm 1 (`PARDUSM-EFI`, 512 MB FAT32):** `systemd-boot` (`/EFI/BOOT/BOOTX64.EFI`), çekirdek ve initramfs.
- **Bölüm 2 (`pardusm-root`, ext4):** Pardus Mobil kök dosya sistemi; ilk açılışta `pardusm-genislet` (`growpart` + `resize2fs`) ile USB belleğin ya da SSD'nin tamamına kendiliğinden büyür.

## 1. İmajı USB belleğe yazma

**Linux / Pardus:**
```bash
sha256sum -c SHA256SUMS
# DİKKAT: /dev/sdX yerine doğru USB aygıtını yazın (lsblk ile doğrulayın)
sudo dd if=pardusm-amd64-uefi-disk.img of=/dev/sdX bs=4M status=progress conv=fsync
```

**Windows:** Rufus veya BalenaEtcher ile `pardusm-amd64-uefi-disk.img` dosyasını doğrudan USB belleğe yazın.

## 2. Önyükleme (UEFI)

1. BIOS/UEFI ayarlarında **Secure Boot** geçici olarak kapatılmalıdır (imzalı shim/Secure Boot `T1.02` ile eklenecek).
2. Bilgisayar, tablet ya da akıllı tahtayı USB bellekten UEFI kipinde başlatın.
3. İlk giriş: kullanıcı `pardus`, varsayılan PIN/parola `147147` (Hoş Geldin uygulaması hemen değiştirmenizi ister).
4. Pardus Mobil kabuğu 1920×1080 ve geniş ekranlarda akıllı tahta/tablet düzenine kendiliğinden geçer (`PARDUSM_KABUK=1` ile doğrudan kabukla derlenebilir).

## 3. Bilgisayarda QEMU + OVMF (UEFI) ile deneme

```bash
# Linux (KVM ile saniyeler içinde açılır):
qemu-system-x86_64 -M q35 -enable-kvm -cpu host -smp 4 -m 2048 \
    -drive if=pflash,format=raw,readonly=on,file=/usr/share/OVMF/OVMF_CODE_4M.fd \
    -drive if=virtio,format=raw,file=pardusm-amd64-uefi-disk.img \
    -device virtio-gpu-pci,xres=1920,yres=1080 -display gtk,zoom-to-fit=on \
    -device qemu-xhci -device usb-kbd -device usb-tablet \
    -netdev user,id=ag0 -device virtio-net-pci,netdev=ag0
```

## 4. Çekirdek güncelleme güvenliği

`apt upgrade` yeni bir `linux-image-amd64` kurduğunda `pardusm-uefi-guncelle` otomatik çalışır:
önceki çalışan çekirdeği `/boot/efi/pardusm/vmlinuz.onceki` olarak saklar ve `systemd-boot`
menüsüne **"Pardus Mobil (onceki cekirdek)"** geri dönüş girdisini ekler.
