# Desteklenen cihazlar ve test süreci

Bir cihaz ancak aşağıdaki test sürecinden geçtikten sonra "destekleniyor"
sayılır. Durumlar yalnızca gerçekten denenmiş sonuçlara göre güncellenir.

## Durum çizelgesi

Simgeler: ✅ çalışıyor · ⚠️ kısmen / ek ayarla · ❌ çalışmıyor · ⏳ denenmedi

| Cihaz | Aile | İmaj | Açılış + Phosh | Dokunmatik | Wi-Fi | Mobil veri | Arama | SMS | Ses | Kamera | Durum |
|---|---|---|---|---|---|---|---|---|---|---|---|
| QEMU sanal telefon (`arm64`) | qemu | `sudo ./build.sh qemu` | ✅ | — | — | — | — | — | — | — | Phosh açılıyor; otomatik testte. Pardus Mobil kabuğu sınamaları (kilit, ana ekran, uygulama açma, hareket) sürüyor |
| QEMU akıllı tahta (1920x1080) | qemu | `scripts/qemu-board.sh` | ⏳ | — | — | — | — | — | — | — | Kabuğun yatay büyük ekran düzeni; sınama sürüyor |
| QEMU sanal cihaz (`x86_64` KVM) | qemu-amd64 | `sudo ./build.sh qemu-amd64` | ⏳ | — | — | — | — | — | — | — | Hızlı geliştirme ve CI öykünücüsü (`PARDUSM_CIHAZ=qemu-amd64`); ilk CI sınaması bekleniyor |
| x86_64 UEFI tablet / dizüstü / akıllı tahta (ETAP) | amd64-uefi | `sudo ./build.sh amd64-uefi` | ⏳ | ⏳ | ⏳ | — | — | — | ⏳ | ⏳ | GPT + 512 MB FAT32 EFI (`systemd-boot`) + ilk açılışta `growpart` genişletme; OVMF + gerçek donanım sınaması bekleniyor (`cihazlar/amd64-uefi/KURULUM.md`) |
| OnePlus 6 (enchilada) | sdm845 | `sudo ./build.sh sdm845` | ⏳ | ⏳ | ⏳ | ⏳ | ⏳ | ⏳ | ⏳ | ⏳ | İmaj derleniyor; telefonda denenmedi |
| OnePlus 6T (fajita) | sdm845 | 〃 | ⏳ | ⏳ | ⏳ | ⏳ | ⏳ | ⏳ | ⏳ | ⏳ | İmaj derleniyor; telefonda denenmedi |
| Poco F1 (beryllium) | sdm845 | 〃 | ⏳ | ⏳ | ⏳ | ⏳ | ⏳ | ⏳ | ⏳ | ⏳ | İmaj derleniyor; telefonda denenmedi |
| Xiaomi Redmi Note 9S/9 Pro (miatoll) | sm7125 (ana hat adayı) | — | ⏳ | ⏳ | ⏳ | ⏳ | ⏳ | ⏳ | ⏳ | ⏳ | Halium denemesi kapsam dışı bırakıldı (`H1.04`); ana hat `sm7125` portu olarak izleniyor (`ANA-PLAN.md` `A2.29`) |

Destek düzeyleri:
- **Deneysel:** imaj derleniyor, cihaz açılıyor ve Phosh görünüyor.
- **Günlük kullanım:** ayrıca Wi-Fi, mobil veri, arama, SMS ve ses çalışıyor;
  tanı aracı hatasız (`pardusm-tani` çıkış kodu 0) ve güncelleme (`apt upgrade`)
  sonrası cihaz yeniden açılıyor.

## Test süreci

### 1. Otomatik (her derlemede, donanım gerekmez)

```bash
./tests/run-all.sh         # paket, Flatpak, A/B sağlık, i18n, boot.img, shellcheck, python denetimleri
sudo ./build.sh qemu
./scripts/qemu-test.sh    # sanal telefon açılır; Phosh, dil, kullanıcı, servisler denetlenir
```

`qemu-test.sh` geçmeden gerçek telefona imaj yazılmaz.

### 2. Gerçek telefonda ilk açılış

1. Kurulum: `cihazlar/<aile>/KURULUM.md` (sdm845: `cihazlar/sdm845/KURULUM.md`).
2. Ekran açılmazsa: telefonu USB ile bağlayın. `pardusm-usb-ag` telefona
   `172.16.42.1` adresini verir; bilgisayar DHCP ile adres alır. Uzaktan giriş
   için telefona `openssh-server` kurulup **varsayılan parola değiştirilmelidir**
   (imajda güvenlik gereği kurulu gelmez).
3. Phosh açılınca terminalden tanı aracını çalıştırın:
   ```bash
   pardusm-tani --scan --report
   ```
   Araç modem, SIM, sinyal, mobil veri, SMS desteği, Wi-Fi, ses, Bluetooth,
   pil, sensörler, GPU ve başarısız servisleri denetler; hiçbir ayarı
   değiştirmez. Rapor `~/pardusm-tani-<tarih>.txt` dosyasına yazılır.

### 3. Elle denenecekler

- [ ] Arama yapma ve gelen aramayı yanıtlama; iki yönlü ses, hoparlör
- [ ] SMS gönderme ve alma (Mesajlar)
- [ ] Wi-Fi kapalıyken mobil veriyle web sayfası açma
- [ ] Ekran döndürme, parlaklık, ses tuşları
- [ ] Güç tuşuyla uyku / uyanma; uykudayken gelen arama
- [ ] Şarj, kulaklık, kamera (varsa)
- [ ] `sudo apt update && sudo apt upgrade` sonrası yeniden açılış
  (çekirdek güncellenirse `pardusm-bootimg` boot bölümünü yeniler)

### Acil arama (112) ve VoLTE: kritik

Bir telefon ancak acil arama doğrulandıktan sonra günlük kullanıma
"uygun" sayılabilir. O zamana kadar her cihaz satırında **Arama** sütunu ⏳
kalır ve kullanıcı belgelerinde uyarı bulunur.

1. `pardusm-tani` çıktısında "Modem sesli arama arayüzü var" görülmeli.
   Yoksa hiçbir arama, 112 dahil, yapılamaz.
2. Normal bir numarayı arayın. Arama sürerken başka bir uçbirimde
   `mmcli -m any | grep -i "access tech"` çalıştırın:
   - `lte` kalıyorsa arama **VoLTE** (IMS) ile yapılıyor.
   - `umts` / `gsm`'e düşüyorsa **CSFB** kullanılıyor. Bu, operatörün 2G/3G
     şebekesi açık olduğu sürece çalışır. 2G/3G kapatılan bölgelerde VoLTE
     olmadan arama yapılamaz.
3. **112'yi deneme amaçlı aramayın.** Acil çağrı merkezini meşgul eder ve
   yasal yaptırımı olabilir. Acil arama desteği operatörle birlikte, varsa
   operatörün test olanağıyla doğrulanır. Sonuç bu çizelgeye ve
   `cihazlar/<aile>/KURULUM.md` dosyasına yazılır.
4. SIM'siz ve kilitli ekranda acil arama: Phosh kilit ekranındaki "Acil
   arama" düğmesinin görünüp Telefon uygulamasını açtığı denetlenir
   (numara çevrilmeden).

### 4. Sonucu kaydetme

Yukarıdaki çizelgeyi güncelleyin ve tanı raporunu `docs/raporlar/<cihaz>-<tarih>.txt`
olarak ekleyin. Bilinen sorunlar `cihazlar/<aile>/KURULUM.md` içindeki
"Bilinen kısıtlar" bölümüne yazılır.

## Yeni cihaz ekleme

Pardus Mobil yalnızca **ana hat (mainline) Linux** çekirdeğini destekler (karar `H1.04`).

- Ana hat çekirdekli telefon ve tablet aileleri: `cihazlar/android-sablon/YENI_CIHAZ.md` ve `docs/ANA-PLAN.md` `A3` / `DR5.9` (8 aşamalı Mainline Bringup hattı)
- `amd64` UEFI akıllı tahta ve tabletler: `docs/ANA-PLAN.md` `A2.27` ve `T` bölümü
