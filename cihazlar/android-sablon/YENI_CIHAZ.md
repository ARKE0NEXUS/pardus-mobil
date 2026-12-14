# Yeni bir telefon ailesi eklemek

Pardus Mobil'de bir "cihaz" bir SoC ailesidir (ör. sdm845). Aynı kök imaj o
ailenin tüm telefonlarında çalışır; her telefon için sadece ayrı bir `boot.img`
üretilir.

## Önkoşullar

1. **Ana hat (mainline) çekirdek desteği.** Telefonun SoC'si için ana hat
   çekirdek ve telefonun DTB dosyası olmalı. Android'in kendi çekirdeği Phosh'u
   çalıştıramaz (o yol Halium; yol haritasında 4. kademe).
2. **Önyükleyici kilidi açılabilmeli.**
3. Çekirdek bir `.deb` paketi olarak bulunmalı: Pardus deposunda, ya da
   `config/dis-paketler.conf` ile imzası doğrulanarak başka bir Debian tabanlı
   depodan (ör. Mobian) Pardus Mobil deposuna kopyalanabilmeli.

## Adımlar

1. **Çekirdeği depoya alın.** `config/dis-paketler.conf` dosyasına satır ekleyin,
   kaynağın genel anahtarını `depo/dis-anahtarlar/<kaynak>.gpg` olarak koyun:
   ```bash
   ./scripts/dis-paket-al.sh
   ```
2. **Cihaz paketini yazın:** `paketler/pardusm-cihaz-sdm845/` klasörünü
   `paketler/pardusm-cihaz-<soc>/` olarak kopyalayın ve değiştirin:
   - `DEBIAN/control`: paket adı, çekirdek paketi ve SoC'ye özel bağımlılıklar
     (firmware, modem servisleri).
   - `usr/share/pardusm/cihazlar/<soc>.conf`: model tablosu
     (`kısa-ad  device-tree-uyumlu-adı  DTB  ek-parametre`) ve `#@` satırında
     mkbootimg değerleri. Değerler telefonun orijinal `boot.img` dosyasından
     okunabilir: `unpack_bootimg --boot_img boot.img`.
   - Uyumlu adı (compatible) DTB kaynağındaki `compatible = "..."` satırının ilk
     değeridir; telefonda `/proc/device-tree/compatible` ile görülür.
3. **Paketleri derleyin:**
   ```bash
   ./scripts/paket-derle.sh --kontrol   # bağımlılıkları denetle
   ./scripts/paket-derle.sh
   ```
4. **Cihaz tanımı:** bu klasörü `cihazlar/<soc>/` olarak kopyalayıp
   `cihaz.conf` içini doldurun, ardından:
   ```bash
   sudo ./build.sh <soc>
   ```
5. **Kurulum belgesi:** `cihazlar/sdm845/KURULUM.md` örneğine göre
   `cihazlar/<soc>/KURULUM.md` yazın (fastboot kipi tuşları, bölüm adları).

## Telefondaki çekirdek güncellemeleri

Cihaz paketindeki `pardusm-bootimg` ve kancaları (`/etc/kernel/postinst.d`,
`/etc/initramfs/post-update.d`) çekirdek ya da initramfs her güncellendiğinde
`boot.img`'yi yeniden üretip etkin yuvanın boot bölümüne yazar. Kopyalarken
bu dosyaları da alın.
