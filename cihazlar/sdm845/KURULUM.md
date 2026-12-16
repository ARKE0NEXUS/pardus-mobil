# Pardus Mobil - Snapdragon 845 telefonlara kurulum

Desteklenen modeller (Mobian'ın test ettiği sdm845 ailesi):

| Telefon | boot.img | Not |
|---|---|---|
| OnePlus 6 | `boot-enchilada.img` | A/B yuvalı |
| OnePlus 6T | `boot-fajita.img` | A/B yuvalı |
| Xiaomi Poco F1 (tianma ekran) | `boot-beryllium-tianma.img` | Önce bunu deneyin |
| Xiaomi Poco F1 (ebbg ekran) | `boot-beryllium-ebbg.img` | Dokunmatik çalışmazsa bunu yazın |

> **UYARI:** Bu işlem telefondaki Android'i ve tüm verileri siler.
> Önyükleyici (bootloader) kilidi açık olmalıdır.

## 1. Hazırlık

1. **Android'i son sürüme güncelleyin.** Pardus Mobil, Wi-Fi ve modem
   firmware'ini Android bölümlerinden ilk açılışta kendisi çıkarır
   (`droid-juicer`). Eski firmware modem/veri sorunları çıkarabilir.
   Poco F1 için Android 11 tabanlı son MIUI önerilir.
2. **Önyükleyici kilidini açın.**
   - OnePlus: Geliştirici seçeneklerinde "OEM kilit açma"yı etkinleştirin, sonra
     fastboot kipinde `fastboot oem unlock`.
   - Xiaomi: Xiaomi'nin resmî kilit açma aracı (Mi Unlock) gerekir; bekleme süresi olabilir.
3. Bilgisayarda `fastboot` kurulu olmalı (WSL'de `scripts/setup-host.sh` kurar;
   Windows'ta Android SDK Platform-Tools).

## 2. Fastboot kipine girme

- **OnePlus 6:** Kapalıyken Güç + Ses Açma → yeşil "START" ekranı.
- **OnePlus 6T:** Kapalıyken Güç + iki ses tuşu.
- **Poco F1:** Kapalıyken Güç + Ses Kısma → mavi "FASTBOOT" yazısı.

## 3. Yazma

Önerilen yol: model, kilit ve SHA256 denetimleriyle

```bash
./scripts/flash-phone.sh --dry-run   # önce yalnızca göster
./scripts/flash-phone.sh             # model adını yazarak onaylayın
```

Elle yazmak için komutlar aşağıdadır.

Çıktılar: `\\wsl$\Ubuntu-24.04\srv\pardusm\cikti\sdm845\`

```bash
# Yalnızca OnePlus (A/B): hangi yuvaya yazılacağını seçin
fastboot --set-active=a

fastboot flash boot pardusm-sdm845-boot-<model>.img
fastboot erase userdata
fastboot -S 100M flash userdata pardusm-sdm845-rootfs.simg
fastboot erase dtbo
fastboot reboot
```

- `fastboot erase dtbo`: Android'in donanım tanım eklerini siler; ana hat
  çekirdekle çakışmasınlar diye gereklidir.
- Bir komuttan sonra telefon yanıt vermezse: kapatın, tekrar fastboot kipine
  girin, kalan komutlarla devam edin.

## 4. İlk açılış

- Kullanıcı: `pardus`, PIN/parola: `147147`
- İlk açılışta kök dosya sistemi `userdata` bölümünün tamamına genişler ve
  firmware Android bölümlerinden çıkarılır; ilk açılış uzun sürebilir.
- Çekirdek güncellemeleri `apt upgrade` ile gelir; `pardusm-bootimg` A/B cihazlarda
  yeni `boot.img`'ı yedek (etkin olmayan) yuvaya yazar (`_a` ↔ `_b`) ve `qbootctl` ile
  sonraki açılışa seçer, tek yuvalı cihazlarda `boot` bölümünü yeniler (eskisinin yedeği:
  `/var/lib/pardusm/boot-yedek.img`). A/B cihazlarda sistem sağlıklı açılınca
  `pardusm-acilis-onayla.service` yeni yuvayı kalıcı onaylar.

## Bilinen kısıtlar (Mobian'ın sdm845 notlarından)

- Uyku (suspend) sorunlu olabilir; USB OTG çalışmıyor.
- Sesli arama "tam güvenilir değil"; ses için ek ayar gerekebilir.
- Kamera: OnePlus'ta ön ve makro kamera, Poco F1'de sadece ana arka kamera.
- Poco F1 Bluetooth: `/lib/firmware/updates/qca/beryllium/crnv21.bin` dosyasının
  `/lib/firmware/qca/` altına kopyalanması gerekebilir.

## Android'e geri dönüş

- OnePlus 6/6T: OxygenOS EDL kurtarma paketleri (Windows'ta MsmDownloadTool).
- Poco F1: Xiaomi fastboot ROM + MiFlash.
