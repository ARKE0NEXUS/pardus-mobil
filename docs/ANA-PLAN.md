# Pardus Mobil ana planı

**Madde sayısı (2026-12-16): 619 etkin ana madde (36 yapıldı, 43 doğrulanıyor, 540 yapılacak) · 57 kapsam dışı/arşiv (Halium, karar `H1.04`).** Ana hat SoC aileleri alt madde şablonları, ekran envanteri `SY` ve `DR5.1`–`DR5.20` tasarımlarıyla toplam ≈ 1.050 etkin iş kalemi.

Sürüm: 2026-12-16. Bu belge projenin bütün iş kollarını tek yerde toplar: neyi, hangi
sırayla, hangi ölçütle yapacağımızı. Yöneticiler ve karar vericiler için stratejik özet ve
kurumsal teklif: [`PROJE-TASLAGI.md`](PROJE-TASLAGI.md). Ayrıntılı tasarımlar ayrı belgelerdedir
(`KABUK-TASARIM.md`, `ORTA-VADE.md`, `SIFRELEME.md`, `CIHAZLAR.md`, `MIMARI.md`, `X86-GELISTIRME.md`; tarihî arşiv:
`KADEME4-HALIUM.md`); bu plan onları birbirine bağlar ve eksiklerini kapatır.

Madde kimlikleri kalıcıdır (`A3.01`, `K3.07` …): commit iletilerinde, sorunlarda ve
`YOL_HARITASI.md`'de bunlarla anılır. Her maddenin işareti:

- `[x]` yapıldı ve doğrulandı (CI, QEMU ya da gerçek cihaz; kanıt yanında)
- `[~]` yazıldı, doğrulama sürüyor
- `[ ]` yapılmadı
- `[-]` kapsam dışı / iptal (proje sahibi kararı; kalıcı kimlik tarihsel iz için korunur)
- **(K)** proje sahibinin kararı gerekiyor · **(C)** gerçek cihaz gerekiyor

---

## 0. Çerçeve

### 0.1 Ne yapıyoruz

Debian 13 / Pardus 25 tabanlı, **yalnızca ana hat (mainline) Linux çekirdeği ve özgür
sürücülerle** çalışan, telefon, tablet ve akıllı tahta için ciddi, uzun ömürlü ve özgür bir
işletim sistemi: kendi kabuğu (C++17 / Qt 6 Widgets, QML yok), kendi Wayland compositor'ü,
imaj tabanlı ve güvenli güncellenen sistem, Türkçe öncelikli. Önce Linux geliştiricileri,
meraklıları, öğrenciler ve okullar; banka uygulamaları ve Google servisleri hedef değil
(Play Integrity aşılamaz).

### 0.2 Tek donanım stratejisi: ana hat (mainline) Linux çekirdeği

> **Strateji kararı (2026-12-15, proje sahibi — `H1.04`):** Halium / `libhybris` yolu resmî
> ürün kapsamından çıkarılıp arşivlenmiştir. Pardus Mobil **yalnızca ana hat Linux çekirdeği
> ve özgür sürücü yığınıyla** geliştirilir.

| Destek düzeyi | Çekirdek ve sürücüler | Ölçüt | Hedef cihaz aileleri |
|---|---|---|---|
| **Altın (Günlük)** | Güncel ana hat Linux LTS (6.12+) + özgür Mesa/PipeWire/ModemManager | Arama, SMS, veri, Wi-Fi, ses, `s2idle` derin uyku ve güvenli A/B güncelleme doğrulandı | `sdm845` (OnePlus 6/6T, Poco F1), ardından Fairphone 4/5 (`sm7225`/`qcm6490`), `sm8250` |
| **Geliştirme / Deneysel** | Ana hat Linux çekirdeği + aygıt ağacı (`.dtb`) | Açılış, ekran, dokunmatik ve ağ çalışıyor; modem/kamera/uyku sürüyor | `sm7125` (Redmi Note 9S/Pro `miatoll` ana hat portu), `msm8953`, `sm8150`–`sm8450`, Snapdragon tabletler |
| **Açık donanım ve büyük ekran** | Ana hat Linux (`arm64` U-Boot/UEFI ve `amd64` UEFI) | Aynı kök dosya sistemi ve uyarlanır kabuk | PinePhone Pro (`rk3399s`), PineTab 2, Librem 5 (`imx8mq`), x86 okul akıllı tahtaları (ETAP) ve tabletler |

Bütün cihazlar aynı kök dosya sistemini, aynı mobil servisleri, aynı kabuğu ve aynı uygulamaları
paylaşır; donanım farkı yalnızca **cihaz katmanında (`CK`)** ve **SoC ailesi çekirdeğinde (`MÇ`)**
kalır.

### 0.3 Neden yalnızca ana hat (mainline) — ciddi mobil işletim sistemi yaklaşımı

1. **Gerçek güvenlik ve uzun ömür:** Halium, telefon üreticisinin terk ettiği 4.9/4.14/5.4
   Android çekirdeklerine ve kapalı blob'lara mahkûmdur; üstelik Android 13 sonrası deneysel
   kalmakta, **GKI 2.0** kullanan yeni cihazlarda `vendor_boot` / `vendor_dlkm` KMI uyumsuzlukları
   kalıcı sorun çıkarmaktadır. Ana hat Linux ile güncel 6.x+ LTS çekirdeği, zamanında CVE
   yamaları, ARM64 `PAC`/`BTI`, `Landlock`, `AppArmor`, `dm-verity` ve `fscrypt` v2 doğal
   olarak çalışır.
2. **Ara katmansız hız ve sade mimari:** `libhybris`, LXC Android sistem kabı, `vendor_boot`
   bağımlılığı, `hwcomposer` compositor yaması, PulseAudio zorunluluğu ve 300 GB Android/AOSP
   derleme sunucusu yoktur. Sistem doğrudan standart bir Linux bilgisayarı gibi DRM/KMS + Mesa
   (`freedreno`/`turnip`/`panfrost`) + PipeWire + ModemManager + `libcamera` (`SoftISP`) +
   `systemd` üzerinde daha hızlı ve düşük gecikmeyle çalışır.
3. **Tam GPL ve tekrarlanabilirlik:** Halium denemesinde (CI `49542987770`) Droidian'ın 13
   kaynak paketi bozuk/eksik çıkmıştı. Ana hat yolunda çekirdek dahil her parça Pardus 25 araç
   zinciriyle, kaynaktan, internetsiz derlenir; cihaz firmware'i asla imaja konmaz, yalnızca
   kullanıcının kendi telefonundan (`droid-juicer`) veya özgür `linux-firmware`'den alınır.
4. **Tek SoC çekirdeği → onlarca model:** Halium'da her telefon ayrı Android çekirdek çatalı
   isterken, ana hat Linux'ta tek bir SoC çekirdeği (`sdm845`, `sm7225`, `sm8250` …) + aygıt
   ağacı (`.dtb`) bütün bir telefon ve tablet ailesini çalıştırır.
5. **Dürüst bedel ve SoC seçimi:** Ana hat Linux'un gerçek gereksinimi, cihazın bütün sürücülerinin
   yukarı akış çekirdekte bulunması ya da uyumlu hâle getirilmesidir. Bu yüzden telefonlarda
   yukarı akış ekosistemi güçlü **Qualcomm Snapdragon** ve açık donanımlar önceliklidir;
   kapalı/eksik sürücüleri nedeniyle **MediaTek telefon SoC'leri (Helio/Dimensity) kapsam dışı**
   tutulur (yalnızca yukarı akış destekli Chromebook `mt8183`/`mt8195` tabletler ayrı değerlendirilir).
   Yazdığımız aygıt ağaçları, UCM2 ve sürücü düzeltmeleri doğrudan Linux, Mesa, postmarketOS ve
   Mobian'a gönderilir; her yeni Linux sürümünde cihazlarımız teknik borç biriktirmeden yaşar.

### 0.4 İlkeler

1. Kanıt olmadan "çalışıyor" denmez: her `[x]` yanında CI numarası ya da cihaz sınaması.
2. Gerçek telefona yazmak, kimlik bilgisi ve yayımlama kararları proje sahibindedir.
3. Her paket (çekirdek dahil) kaynağından, internetsiz, Pardus 25 chroot'unda derlenir; kaynağı yayımlanır (GPL).
4. Compositor ile kabuk ayrı süreçler; kabuk istemcileri standart Wayland protokolleriyle konuşur.
5. Türkçe öncelikli; yerelleştirme, erişilebilirlik ve gizlilik baştan tasarıma girer.
6. **Yalnızca ana hat Linux ve özgür sürücü yığını:** donanım farkı yalnızca cihaz katmanında (`CK`) ve çekirdekte (`MÇ`) kalır, üst katmanlara sızdırılmaz.

### 0.5 Mimari karar: `PID 1 = systemd` (çekirdek-userland arasında kapsayıcı reddi)

Çekirdekle kullanıcı alanı (userland) arasına `devd`/firmware geçiş bölümü koyup `systemd` yerine
tüm userland'i bir kapsayıcı (container) içinde çalıştırma önerisi **değerlendirildi ve reddedildi**:

- **`systemd` doğrudan `PID 1` kalır:** `logind`, `journald`, `systemd-oomd`, `systemd-repart`,
  `dm-verity`, A/B sağlık denetimi ve geri dönüş (`S2`), `s2idle`/cgroupv2 `freezer` (`S1.12`) ve
  servis yalıtımı (`S1.09`) doğrudan `PID 1` entegrasyonu gerektirir. Aradaki ekstra geçiş bölümü
  bu zinciri ikiye böler; açılış süresinde, güç yönetiminde, modem/kamera izinlerinde ve hata
  ayıklamada `Halium`'da kaçınılan türden gereksiz katman üretir.
- **Kapsayıcı doğru katmana konur:** Sistem düz ana hat Linux + `systemd` üzerinde yalın çalışır;
  yalıtım **uygulama katmanında** (`Flatpak` + portallar: `MS1.10`) ve isteğe bağlı **geliştirici
  ortamında** (`distrobox`/`systemd-nspawn`: `S2.08`) sunulur.
- **OEM/üretici ayrımı yine temizdir:** 1–2. katman (ince BSP: `cihaz.yaml` + ana hat çekirdek,
  DTB, UCM2, firmware politikası) ile 3–6. katman (tek genel rootfs) standart Linux ABI'siyle ayrılır
  (`CK2`, `DR5.16`).

---

## Katmanlı mimari (özet)

Ayrıntı: [`MIMARI.md`](MIMARI.md). Altı katman, alttan üste: **1. Cihaz katmanı (`CK`)** her
cihaza ayrı · **2. Mobil çekirdek (`MÇ`)** ana hat Linux (SoC ailesi başına tek çekirdek) ·
**3. Pardus Mobil Temel (`S`)** Debian 13 / Pardus 25, imaj tabanlı · **4. Mobil servisler (`MS`)**
telefon, SMS, Wi-Fi, Bluetooth, kamera, ses odağı, mağaza, OTA · **5. Kabuk (`K`)** · **6. Uygulamalar (`U`)**.
Cihaz farkı yalnızca 1-2. katmanlardadır; 3-6. katmanlar her cihazda aynı ikililerdir. `systemd`
(açılış ve servisler) ile Wayland (ekran) birbirinin yerine geçmez; ikisi de kalır.

---

## CK. Cihaz katmanı (her cihaza ayrı)

- [x] CK1.01 Cihaz paketi düzeni: `paketler/pardusm-cihaz-<aile>` (`qemu`, `sdm845`; yeni ana hat aileleri aynı düzende; eski `halium-miatoll` temizlenecek: `A3.10`).
- [x] CK1.02 sdm845 model tablosu (`sdm845.conf`) ve `pardusm-bootimg` (model başına `boot.img`; 50 birim testi).
- [~] CK1.03 (`cc4ff84`, CI `49772287874` yeşil: `docs/sema/cihaz.schema.json` v1 ve `qemu`/`qemu-amd64`/`amd64-uefi`/`sdm845` tanımları eklendi; kalan: yeni aileler) Tek cihaz tanımı biçimi `cihazlar/<kod>/cihaz.yaml` (`MIMARI.md` 1. bölüm ve `DR5.1` şeması; ana hat telefon, tablet ve akıllı tahta)
  ve JSON Schema doğrulayıcı (CI adımı, altın dosya testleriyle).
- [~] CK1.04 (`cc4ff84`, CI `49772287874` yeşil: `scripts/device_gen.py` ile `cihaz.conf`, boot tablosu, `phoc.ini` ve özet üretimi; kalan: `udev`/`hwdb`, UCM2 ve termal profil üretimi) Tanımdan üretici (`pardusm-cihaz-uret`): `boot.img`/U-Boot/UEFI parametreleri, `udev`/`hwdb` kuralları (dokunmatik/sensör eksen
  dönüşümü), WirePlumber/UCM2 ayarları, compositor ekran ayarı (ölçek, yenileme hızı, köşe/çentik maskesi), modem ve termal profilleri.
- [ ] CK1.05 Ekran: panel türü (OLED/LCD), çözünürlük, ölçek, yenileme hızı adımları (60/90/120 Hz), yuvarlak köşe ve çentik/delik
  maskesi compositor ve kabuğa iletilir (durum çubuğu ve güvenli alanlar buna göre yerleşir; `K3.09`).
- [ ] CK1.06 Dokunmatik: eksen/dönüş kalibrasyonu, çoklu dokunma nokta sınırı, avuç reddi, kenar ölü bölge ve kenar hareket şeridi kalibrasyonu.
- [ ] CK1.07 Ses: cihaz başına ALSA UCM2 profili ve WirePlumber yönlendirme kuralları; arama sırasında ahize/hoparlör/kulaklık/BT HFP geçişi,
  mikrofon kazancı ve yankı giderme (AEC) parametreleri (`E1.09`, `DR5.12`).
- [ ] CK1.08 Kamera: `libcamera` boru hattı (`simple`/`SoftISP`), CAMSS/CCI aygıt ağacı eşlemesi ve IPA/3A ayar dosyaları; ön/arka sensör yönelimi (`A3.04`, `E21.01`).
- [ ] CK1.09 Modem: QMI/QRTR ayarları, IMS/VoLTE/VoWiFi uyumluluk durumu, dual-SIM yuva eşlemesi, cihaz özel tuhaflıklar ve SSR kurtarma parametreleri.
- [ ] CK1.10 Güç: şarj akımı ve gerilim sınırları, sysfs şarj kesme yolu (%80 sınırı: `E17.01`), `s2idle` derin uyku tuhaflıkları ve uyanma kaynakları.
- [ ] CK1.11 Firmware politikası: yalnızca telefonun kendi bölümlerinden (`droid-juicer`) veya özgür `linux-firmware`'den alınır; SHA256 denetimi ve yeniden çıkarma kurtarması; imajda asla kapalı blob yok (`Y1.15`, `A3.07`).
- [ ] CK1.12 Bilinen sorunlar ve yetenek matrisi tanımdan otomatik üretilir: Merkez/Hakkında (`SY5.16`) ve `CIHAZLAR.md`/`D1.07` sayfalarına yansır.
- [x] CK1.13 (`cc4ff84`, CI `Denetim` `49772287874` yeşil: `tests/device-test.sh` şema, olumsuz girdi ve `sdm845.conf` altın dosya testleri) Cihaz katmanı testleri: `cihaz.yaml` şema ve üretilen dosya altın testleri; QEMU tanımı da aynı biçimde doğrulanır.
- [ ] CK1.14 Donanım video kod çözücü/kodlayıcı ve GPU bildirimi: `V4L2` aygıt yolları (`qcom-venus`/`qcom-iris`/`hantro`), desteklenen kodek profilleri (H.264/HEVC/VP9/AV1) ve Mesa sürücü adı (`freedreno`/`turnip`/`panfrost`).
- [ ] CK1.15 Termal bölge haritası ve cilt sıcaklığı kestirimi: SoC, pil, şarj IC ve modem sensör eşlemesi; kademeli kısma eşikleri (`S1.15`, `DR5.11`).
- [ ] CK1.16 Haptik motor profili: LRA/ERM türü, rezonans frekansı ve dokunsal dalga biçimleri (`feedbackd` cihaz eşlemesi).
- [ ] CK1.17 USB-C port yetenekleri ve gadget bileşimi: PD/QC/OTG rolleri, DisplayPort Alt Mode desteği, MTP + USB ağı + UAC/MIDI bileşik aygıt profilleri (`GL8.03`).
- [ ] CK1.18 Aygıt ağacı (Device Tree `.dts`/`.dtsi`) geliştirme ve doğrulama: `dt-validate` / `dtbs_check` YAML binding CI kapısı; her yeni cihaz düğümünün yukarı akış Linux standartlarına uyumu (`A3.01`).
- [ ] CK1.19 Açık önyükleyici katmanı (`U-Boot` / `lk2nd` / `UEFI` BLS): destekleyen cihazlarda Android `boot.img` 64 MB sınırını kaldırarak standart UEFI/`systemd-boot` ve temiz A/B geçişi sağlama (`A3.03`).

### CK2. OEM / üretici ve ince BSP sözleşmesi (1–2. katman ↔ 3–6. katman)
Ayrıntı: `DR5.16`. Üretici ya da bağımsız cihaz bakımcısı yalnızca ince BSP katmanını sağlar; 3–6. katman
(tek genel rootfs) değiştirilmeden her uyumlu cihaza kurulabilir.
- [ ] CK2.01 Sürümlü BSP arayüz sözleşmesi (`pardusm-bsp-abi` v1): çekirdek `Kconfig` zorunlulukları (`PSI`, `MGLRU`, `dm-verity`, `binderfs`, `nftables`, `cgroups` v2), `/dev`/`sysfs` yolları, `udev`/`hwdb` etiketleri, `UCM2` ve `libcamera` dizin yerleşimi.
- [ ] CK2.02 OEM teslim paketi ve manifesti: imzalı `pardusm-cihaz-<kod>` + `linux-image-*-pardusm-<aile>` + `cihaz.yaml` + lisans/GPL kaynak beyanı (`Y1.14`) tek arşivde CI'dan geçer.
- [ ] CK2.03 Üretici fabrika imajı ve üretim hattı testi (FCT): ilk önyüklemede `CK2.01` uyumluluk taraması, ekran/dokunmatik/modem/ses/sensör/şarj otomatik doğrulama raporu (`S3.05`).
- [ ] CK2.04 Cihaz-özel Secure Boot ve imza anahtarı enjeksiyonu: kök dosya sistemi Pardus Mobil anahtarıyla, önyükleyici/çekirdek OEM veya kullanıcı anahtarıyla (`db`/`MOK`) imzalanabilir (`E25.01`).
- [ ] CK2.05 Rootfs değiştirme sınırı ve güncelleme ayrımı: OEM özel bileşenleri 3–6. katman ikililerini yamalayamaz; yalnızca `systemd-sysext`/`confext` (`S2.11`) ve `cihaz.yaml` ile genişletir; böylece genel OTA güncellemeleri bozulmaz.
- [ ] CK2.06 OEM güvenlik yaması ve destek süresi SLA şablonu: en az 5 yıl çekirdek LTS/güvenlik yaması teslimi, CVE müdahale süresi (`DR2`) ve uyumluluk yenileme süreci (`E12.05`).

## MÇ. Mobil çekirdek alt sistemleri (ana hat Linux)

Her alt sistem ana hat Linux çekirdeğinde (önce `sdm845` / OnePlus 6, ardından yeni SoC aileleri)
doğrulanır. Madde başına ölçüt: sürücü yükleniyor · `dtbs_check` temiz · üst katman arayüzü görüyor ·
(C) gerçek işlev çalışıyor · güç tüketimi ölçüldü (`DR1`, `DR2`).
- [x] MÇ1.01 Kendi ana hat çekirdeğimiz kaynaktan derlendi (`A2.03`, CI 49606637932); PSI, MGLRU ve BBR açık.
- [ ] MÇ1.02 Güç yönetimi: Qualcomm `RPMh`/PSCI, `cpuidle`, `cpufreq`/EAS (Enerji Farkındalıklı Zamanlayıcı), `devfreq`, `interconnect`, `genpd` ve termal bölgeler; `s2idle` derin uyku ve
  uyanma (modem, güç düğmesi, RTC, şarj); hedef: ekran kapalıyken saatte < %1 pil ve > %95 derin uyku (`DR2`, `DR5.11`).
- [ ] MÇ1.03 Pil ve şarj: `qcom` fuel gauge / charger sürücüleri — yüzde, gerilim, akım, sıcaklık, şarj döngüsü, tasarım/güncel kapasite UPower'da doğru; aşırı ısınmada şarj kesme ve %80 şarj sınırı sysfs desteği (`E17.01`).
- [ ] MÇ1.04 Modem ve mobil veri: `QRTR`/`QMI`, `rmnet`, `IPA` (donanım paket hızlandırma); `ModemManager`'da SIM, sinyal, 4G/5G ve IPv6/IPv4 veri bağlantısı.
- [ ] MÇ1.05 Ekran: DRM/KMS, MIPI-DSI panel sürücüleri, DPMS açma/kapama, parlaklık (`backlight`, logaritmik eğri), yenileme hızı geçişi ve OLED renk/AOD desteği.
- [ ] MÇ1.06 GPU: Tam özgür Mesa sürücüleri (`freedreno`/`turnip` Adreno, `panfrost`/`panthor` Mali, `etnaviv`, x86 `intel`/`amdgpu`); compositor'de OpenGL ES 3.2 / Vulkan 1.3 çizimi, `dma-buf` sıfır kopyalı paylaşım ve `devfreq` güç yönetimi.
- [ ] MÇ1.07 Dokunmatik: ana hat girdi sürücüleri (`i2c-hid`, `synaptics`, `goodix`, `novatek` …), çoklu dokunma (≥ 5 parmak), tarama hızı, gecikme ölçümü (< 50 ms hedef; `DR2`), isteğe bağlı çift dokunma uyanması.
- [ ] MÇ1.08 Ses ve mikrofon: `ASoC`, `q6dsp`/`q6voice`/`AudioReach` + `ALSA UCM2`; hoparlör, kulaklık (3,5 mm / USB-C), ahize, çoklu mikrofon, donanım arama sesi yönlendirmesi; gidiş-geliş gecikmesi < 30 ms (`DR5.12`).
- [ ] MÇ1.09 Kamera: V4L2/`CAMSS`/`CCI` + ana hat sensör sürücüleri + **`libcamera` `simple`/`SoftISP` (GPU debayering)**; sıfır kopyalı `dma-buf` akışı (`A3.04`).
- [ ] MÇ1.10 Sensörler: IIO alt sistemi (`qcom-ssc`/doğrudan I2C) — ivmeölçer, jiroskop, ortam ışığı, yakınlık (aramada ekran kapatma), manyetometre/pusula, hall sensörü (`iio-sensor-proxy`).
- [ ] MÇ1.11 Wi-Fi ve Bluetooth: `ath10k`/`ath11k`/`ath12k`/`wcn36xx` + `hci_qca` (`droid-juicer`/`linux-firmware` ile); WPA3, 5/6 GHz, düzenleme alanı TR (`E9.07`), Bluetooth ses (A2DP, HFP mSBC, LE Audio).
- [ ] MÇ1.12 Konum: `QMI LOC` / çekirdek `gnss` alt sistemi (GPS, GLONASS, Galileo, BeiDou) → `geoclue`; A-GPS / XTRA indirme gizlilik politikası (isteğe bağlı, varsayılan kapalı).
- [ ] MÇ1.13 Titreşim, LED, bildirim ışığı ve el feneri: `input-ff` (`qcom-spmi-haptics`) / `leds` sınıfları → `feedbackd` (zengin dokunsal desenler: `CK1.16`).
- [ ] MÇ1.14 USB: `configfs` bileşik gadget (USB ağı, MTP, ses/MIDI), USB-C rol değişimi (DRP/OTG, `typec` alt sistemi), harici ekran (DisplayPort Alt Mode; `E7.01`).
- [ ] MÇ1.15 Güvenlik: `lockdown`, `Landlock`, `AppArmor` profilleri, `dm-verity`, `KSPP` sertleştirme eki (cihazda doğrulanarak: `A2.14`, `GL5.03`).
- [ ] MÇ1.16 Çekirdek güncelleme otomasyonu: yeni yukarı akış Linux LTS / aile sürümünde CI derler, `dtbs_check` + QEMU duman testi ve cihaz laboratuvarı açılış testinden geçirir, karşılaştırma raporu üretir (`A2.13`, `GL5.02`).
- [ ] MÇ1.17 Derin uyku, uyanma denetimi ve çökme günlüğü: `suspend_stats`, `wakeup_sources`, Wi-Fi WoWLAN/modem uyanma süzgeçleri, donanım bekçisi (`watchdog`) ve `pstore`/`ramoops` çekirdek çökme kaydı (`S3.04`).
- [ ] MÇ1.18 Donanım video hızlandırma ve gelişmiş DRM: `V4L2` stateful/stateless (`qcom-venus`/`qcom-iris`/`hantro` `E16.08`), `linux-drm-syncobj-v1` (explicit sync), VRR/LTPO yenileme hızı geçişi.
- [ ] MÇ1.19 Depolama ve bellek çekirdek katmanı: UFS/eMMC için F2FS/ext4 optimizasyonu, `zram` sıkıştırma/geri yazma politikası, `fscrypt` v2 satır içi donanım şifrelemesi (`E5.06`).
- [ ] MÇ1.20 ARM64 donanım güvenlik uzantıları: destekleyen SoC'lerde `PAC` (Pointer Authentication), `BTI` (Branch Target Identification), `MTE` (Memory Tagging), `KASLR`, `CFI`, `BPF JIT` kısıtı ve çekirdek modül imzalama.
- [ ] MÇ1.21 Modem ve DSP alt sistem kurtarma (SSR): `remoteproc`/`rmtfs`/QRTR/QMI/DSP çökmesinde cihazı yeniden başlatmadan otomatik toparlanma ve kullanıcıya kesinti bildirimi.
- [ ] MÇ1.22 Ana hat çekirdek yama ağacı yönetimi (`linux-pardusm-<aile>`): Linux LTS (6.12 → 6.18+) tabanında her yamanın gerekçesi ve yukarı akış (`lore.kernel.org`) bağlantısı izlenir; yeni LTS'de yama borcu azaltılır (`A3.08`).
- [ ] MÇ1.23 Ana hat kapsayıcı ve isteğe bağlı Waydroid çekirdek desteği: `CONFIG_ANDROID_BINDERFS=y`, `memfd`, `user_ns`, `cgroupv2` — Halium olmadan saf ana hat çekirdekte yalıtılmış Android kapsayıcısı (`U1.08`).

## MS. Mobil servisler

- [ ] MS1.01 Telefon: gelen/giden arama, bekletme, birleştirme/konferans, DTMF, arama kaydı yok (TCK 132/133 gereği: `Y1.19`); kilitliyken
  gelen arama ekranı (`K2.04`) ve acil arama (`K2.05`); Türkiye numara eşleştirme (`+90`/`05xx`: `E22.05`).
- [ ] MS1.02 SMS/MMS: gönder/al, teslim raporu, çok parçalı Türkçe karakter kodlaması (GSM-7 / UCS-2 maliyet uyarısı), MMS (`E9.03`); bildirimden satır içi yanıtla (`DR5.4`).
- [ ] MS1.03 Mobil veri: doğrulanmış Türk operatör APN/MMS veritabanı (Turkcell, Vodafone, Türk Telekom; `E9.03`), dolaşım uyarısı, ölçülü bağlantı işaretlemesi, veri sayacı ve otomatik sınır.
- [ ] MS1.04 VoLTE/IMS: ana hat Qualcomm/ModemManager VoLTE/IMS desteği takibi, cihaz ve Türk operatörlerine göre doğrulama; 2G/3G kapatılırken sesli arama için kritik (`A3.05`, `DR5.13`).
- [ ] MS1.05 Wi-Fi: bağlanma, gizli ağ, kurumsal (`eduroam` / EAP-TLS / PEAP; MEB/üniversiteler), WPA3-SAE, sıcak nokta (paylaşım, QR katılma).
- [~] MS1.06 (kabuk `0.8.0`: BlueZ D-Bus istemcisi, `DisplayYesNo` eşleştirme ajanı (kilitliyken ret), eşleştir/bağlan/kes/unut, pil düzeyi; sahte BlueZ (`dbusmock`) ile uçtan uca sınandı; kalan: PIN/parola girişi, OBEX, HFP/PBAP/MAP, gerçek cihazda ses) Bluetooth: eşleştirme, kulaklık/hoparlör (PipeWire, pil düzeyi bildirimi), dosya gönderme (OBEX), araç kiti (HFP/PBAP/MAP), BLE cihazlar.
- [ ] MS1.07 Kamera servisi: fotoğraf/video boru hattı (`libcamera` + `SoftISP` → PipeWire), QR/barkod okuma (Wi-Fi, e-Devlet, TOTP, bağlantılar), kilit ekranından hızlı açılış (`GL1.03`, `E21`).
- [ ] MS1.08 Konum servisi: `geoclue` + Flatpak/portal izinleri (kesin/yaklaşık konum seçeneği, tek seferlik izin `G1.09`); konum kullanımında durum çubuğu göstergesi (`E5.01`).
- [ ] MS1.09 Bildirim servisi (`K2.01`, `DR5.4`): kanallar, gruplama, rahatsız etme çizelgesi, odaklanma kipleri (`K2.17`), uygulama başına izin ve 24 saatlik bildirim geçmişi (`K2.16`).
- [~] MS1.10 (`flathub.flatpakrepo` ve `pardusm-uygulamalar/DEBIAN/postinst` Flatpak deposu düzeltildi + `package-test.sh` doğrulaması eklendi; kalan: imzalı Pardus Mobil deposu ve `U1.06` istemci arayüzü) **Pardus Mağaza arka ucu:** Flatpak + imzalı Pardus Mobil uygulama deposu, AppStream üstverisi, "Pardus onaylı" ve mobil uyumluluk etiketleri (`E11.05`), yaş/okul politikası motoru, otomatik güncelleme ve imzalı zararlı paket iptal listesi (`DR5.3`, istemci arayüzü: `U1.06`).
- [ ] MS1.11 **OTA servisi (`pardusm-guncelle`):** istemci (`S2`) + statik sunucu: imzalı dizin, kanallar (kararlı/deneme/gece), aşamalı dağıtım (%1→%100), acil geri çekme, ölçülü ağda bekleme, pil eşiği, yerel LAN/USB güncelleme (`S2.10`), sürüm notları (`DR5.2`).
- [ ] MS1.12 Yedekleme ve geri yükleme motoru: artımlı şifreli arşiv (age/Borg/Restic değerlendirmesi, doğrulama özeti); USB, bilgisayar ya da kendi sunucusu (WebDAV/SFTP); yeni telefona taşıma (arayüz: `U1.10`, `SY6.11`).
- [ ] MS1.13 Cihaz güvenliği servisi (`pardusm-guvenlik-servisi`): D-Bus politika motoru; PIN karmaşıklığı ve kalıcı deneme beklemesi (`GL1.06`), USBGuard durum makinesi (`E5.07`), hareketsizlikte BFU yeniden başlatma (`G1.11`), isteğe bağlı uzaktan silme alıcısı (`G1.06`).
- [ ] MS1.14 Saat, zaman dilimi ve zamanlanmış uyandırma: NITZ + NTP/NTS (`S1.16`), alarm/takvim uyandırma (askıya alınmışken RTC + BFU'da alarm çalışma desteği: `E2.03`, `E5.06`).
- [ ] MS1.15 Hesap ve eşitleme servisi: CalDAV/CardDAV (GNOME Çevrimiçi Hesaplar / `vdirsyncer` değerlendirmesi), SIM'den ve VCF/ICS'den kişi/takvim aktarımı, yinelenen kişi birleştirme.
- [ ] MS1.16 Erişilebilirlik servisleri: ekran okuyucu (`Orca` + Türkçe nöral TTS `E22.03`), büyüteç, canlı altyazı (`E22.04`), Braille (`brltty`), anahtar erişimi (`K5` ile).
- [ ] MS1.17 Ses odağı ve politika yöneticisi: WirePlumber mobil kuralları — gelen aramada/navigasyonda medya duraklatma ve kısma (ducking), kulaklık çıkınca otomatik duraklatma, bağımsız akış ses düzeyleri (zil/medya/arama/alarm/bildirim), güvenli dinleme dB uyarısı (`DR5.12`).
- [ ] MS1.18 Modern mobil ağ yığını: **IPv6-only + 464XLAT/CLAT (`clatd`)** (Türk operatörlerinin IPv6 APN'lerinde IPv4 uygulama uyumu), **VoWiFi (ePDG/IPsec)** araştırması, 5G NSA/SA ağ kipi seçimi ve **2G kapatma anahtarı** (IMSI-catcher koruması; `DR5.13`).
- [ ] MS1.19 Captive portal algılama ve oturum açma servisi: otel/havaalanı/kampüs Wi-Fi bağlantılarında otomatik algılama ve ana tarayıcıdan yalıtılmış geçici WebView penceresi (`U1.12`, `SY4.18`).
- [ ] MS1.20 Anahtar deposu ve kimlik doğrulama servisi: `org.freedesktop.secrets`, donanım destekli anahtar saklama (TEE/TPM/PKCS#11 araştırması), **FIDO2/WebAuthn geçiş anahtarları (Passkeys)** (USB/NFC/BLE) ve parola yöneticisi otomatik doldurma portalı (`U1.13`, `SY5.19`).
- [ ] MS1.21 Arka plan aktarım yöneticisi: uygulama kapansa veya askıya alınsa da süren HTTP/Range indirme ve yükleme servisi; ölçülü ağda duraklatma, kopmada devam, bildirim ilerleme çubuğu.
- [ ] MS1.22 Ortam ve dosya dizinleyici: düşük bellekli yerel SQLite/TinySPARQL fotoğraf, video, müzik ve belge dizini; FreeDesktop Çöp Kutusu (`Trash`) desteği, pil ve disk yazım bütçesine duyarlı tarama.
- [ ] MS1.23 Niyet (Intent) ve derin bağlantı yönlendiricisi: `xdg-open`, URI (`tel:`, `sms:`, `mailto:`, `geo:`, `https:`) ve MIME kayıt defteri, uygulama seçici, doğrulanmış web-uygulama bağlantıları (`E16.03`).
- [ ] MS1.24 Yerel kablosuz hızlı paylaşım servisi: internet gerektirmeden mDNS + yerel HTTPS / Wi-Fi Direct ile telefon ↔ telefon / bilgisayar dosya paylaşımı (QR/PIN onaylı, açık protokol — LocalSend uyumu; `SY4.26`).
- [ ] MS1.25 Çoklu profil ve iş profili servisi: Kişisel / İş / Çocuk (`E10.01`) / Misafir (`E18.05`) profilleri; ayrı şifreli veri alanları, tek dokunuşla İş profilini duraklatma, profil arası pano/dosya sınırı (`DR5.15`, `SY5.17`).

## Y. Yönetişim, ad ve hukuk

### Y1. Ad ve marka
- [ ] **Y1.01 (K)** Proje adı: "Pardus" TÜBİTAK ULAKBİM'in markasıdır; resmî olmayan bir
  proje bu adı ürün adı olarak taşımamalı. Seçenekler: (a) ULAKBİM'le resmî işbirliği ve
  izin, (b) bağımsız ad + "Pardus tabanlı" ibaresi. Karar verilene dek her yerde "resmî
  ürün değildir" notu kalır.
- [ ] Y1.02 Ad kararı sonrası: paket önekleri (`pardusm-*`), depo adı, alan adı, simge,
  açılış ekranı ve belgelerde tutarlı değişiklik planı (geçiş paketleri ile).
- [ ] Y1.03 Logo ve görsel kimlik: kabuğun renk sistemiyle (petrol yeşili tonları) uyumlu,
  özgün; Pardus logosunun kullanımı izne bağlı.
- [ ] Y1.04 Ticari marka denetimi (TÜRKPATENT) ve alan adı.
- [ ] Y1.05 Açık kaynak marka kullanım kılavuzu: topluluk derlemeleri, ekran görüntüleri ve "uyumlu cihaz" rozetinin (`E13.01`) kullanım kuralları.

### Y2. Lisans ve uyum [kimlikler: Y1.10–Y1.19]
- [x] Y1.10 Proje lisansı GPL-3.0-or-later (`LICENSE`).
- [x] Y1.11 Dış paketlerin kaynak paketleri depoya alınıyor, imajlar `source-packages.txt` taşıyor.
- [x] Y1.12 Rust ikililerinde statik crate lisans izi (`Static-Built-Using`, copyright).
- [ ] Y1.13 C++ kabuk ve compositor için `debian/copyright` ayrıntısı: üçüncü taraf Wayland protokol XML'leri (HPND/MIT) ve Qt/wlroots lisans beyanları.
- [ ] Y1.14 Çekirdek ve dış kaynaklar için GPL-2.0/3.0 uyumu: her SoC çekirdek ailesinin tam kaynağı, yama dizisi ve yapılandırması yayımlanır; kaynağı doğrulanmayan ikili asla dağıtılmaz (`0.3`).
- [ ] Y1.15 Üretici bloblarının (firmware, vendor) dağıtılmaması: yalnızca kullanıcının kendi
  cihazından alınır (`droid-juicer`) veya özgür `linux-firmware` kullanılır; imajlara kapalı blob konmaz (`CK1.11`).
- [ ] Y1.16 SBOM (SPDX / CycloneDX) her imaj ve paket için; CI'da üretilip imzalı artefakt olarak saklanır (`Ç1.11`).
- [ ] Y1.17 Katkı şartları (DCO `Signed-off-by` imzası) ve `CONTRIBUTING.md` güncellemesi.
- [ ] Y1.18 KVKK uyumu: sıfır telemetri; çökme raporu isteğe bağlı, yerel ve kişisel veri ayıklanmış; Türkçe gizlilik bildirimi.
- [ ] Y1.19 Telekomünikasyon ve mevzuat uyumu: BTK IMEI kaydı bilgilendirmesi (`E9.06`), TCK 132/133 arama kaydı yasağı notu (`MS1.01`), 112 AML (`E1.08`) ve AFAD hücre yayını (`E1.07`) yasal çerçeve incelemesi.

### Y3. Süreç [kimlikler: Y1.20–Y1.26]
- [ ] Y1.20 Karar günlüğü (`docs/KARARLAR.md`): tarih, karar, gerekçe, alternatifler, kimin kararı.
- [ ] Y1.21 Sürüm adlandırma, takvim ve destek ömrü (ör. yılda iki ana sürüm, Pardus sürümleriyle hizalı; `E12.01`).
- [ ] Y1.22 Güvenlik açığı bildirimi ve koordineli açıklama süreci (`SECURITY.md` var; SLA: kritik CVE < 7 gün `DR2`, CVE/VEX yayımı).
- [ ] Y1.23 Kod inceleme kuralları; `ana` dalına doğrudan itme yerine PR, zorunlu CI kapıları ve imzalı commit politikası (ekip büyüyünce).
- [ ] Y1.24 Topluluk kanalları ve davranış kuralları (iletişim adresleri yalnızca proje sahibinin kararıyla).
- [ ] Y1.25 Mimari değişiklik önerisi (RFC) süreci (`docs/rfc/`) ve ABI/API geriye dönük uyumluluk politikası (`E24.01`).
- [ ] Y1.26 Proje sürekliliği ve devir protokolü: anahtar yedekleme (`DEPO-ANAHTARI.md`), bakım sorumlusu yedekliliği, çeyreklik belge güncellik denetimi.

---

## A. Ana hat (mainline) çekirdekli cihazlar ve bringup hattı

Pardus Mobil'in **tek resmî donanım yolu**. Her SoC ailesi tek bir ana hat Linux çekirdeği ve
cihaza özel aygıt ağacı (`.dtb`) + `cihaz.yaml` ile desteklenir (`DR5.9`).

### A1. Öncü aile: Qualcomm `sdm845` (OnePlus 6/6T, Poco F1) [kimlikler: A2.01–A2.16]
- [x] A2.01 `sdm845` imajı derleniyor (rootfs + model başına `boot.img` + `SHA256SUMS`).
- [x] A2.02 Kurulum belgesi ve `flash-phone.sh` (kilit, model, A/B, onay denetimli; 18 test).
- [x] A2.03 (CI 49606637932: `6.12.117-pardusm-sdm845`, 539 sn, OnePlus 6 aygıt ağacı pakette; telefonda denenmedi) Kendi çekirdeğimiz kaynaktan (Mobian kaynak paketi + Pardus 25 gcc + ek
  yapılandırma: MGLRU, PSI, BBR): `scripts/build-kernel.sh`, Çekirdek iş akışı.
- [ ] **A2.04 (C)** OnePlus 6'da ilk açılış: ekran, dokunmatik, USB ağı, Phosh ve Pardus Mobil kabuğu.
- [ ] A2.05 (C) Wi-Fi (`ath10k` + firmware `droid-juicer` ile), Bluetooth (A2DP/HFP).
- [ ] A2.06 (C) Modem: `rmtfs`, `qrtr`, `ModemManager`; arama, SMS, mobil veri (IPv4 + IPv6/464XLAT), Türk operatör APN'leri.
- [ ] A2.07 (C) Ses: `q6asm`/`q6voice`/ALSA UCM2; ahize, hoparlör, kulaklık, mikrofon ve arama sesi yönlendirmesi.
- [ ] A2.08 (C) Kamera (`libcamera` `SoftISP` + `CAMSS`, `A3.04`): sensör ve ISP durumu ölçülür, iyileştirilir ve belgelenir.
- [ ] A2.09 (C) Sensörler (`iio-sensor-proxy`): ivme, ışık, yakınlık (aramada ekran kapatma), pusula; ekran döndürme.
- [ ] A2.10 (C) Pil ve şarj (`qcom` fuel gauge, %80 şarj sınırı sysfs denetimi), titreşim, LED, parmak izi (ana hat sürücü durumu belgelenir).
- [ ] A2.11 (C) Güç: `s2idle` derin uyku, uyanma, arama/SMS gelince modem uyanması (`< 2 sn`), bekleme pil tüketimi (`< %1 / saat` hedefi).
- [ ] A2.12 (C) Kendi çekirdeğimizle (`6.12.117-pardusm-sdm845`) OnePlus 6'da açılış ve donanım regresyon sınaması (imaj entegrasyonu: `GL5.01`).
- [ ] A2.13 Çekirdek güncelleme takvimi: yukarı akış LTS / Mobian yeni sürüm yayımlayınca CI izler ve derleme tetikler (`MÇ1.16`, `GL5.02`).
- [ ] A2.14 Çekirdek yapılandırması için KSPP güvenlik sertleştirme eki tasarımı ve OnePlus 6'da doğrulaması (`MÇ1.15`, `GL5.03`).
- [ ] A2.15 (C) OnePlus 6T (`fajita`), Poco F1 (`beryllium` tianma/ebbg) ve `Shift6mq` çapraz doğrulaması: tek `sdm845` kök imajının aynı çekirdek + ayrı DTB ile çalıştığının kanıtı.
- [ ] A2.16 (C) `sdm845` ileri donanım sınaması: `qcom-venus` donanım video çözme (`E16.08`), USB-C OTG/DisplayPort, VoLTE/IMS durumu ve SSR modem kurtarma (`MÇ1.21`).

### A2. Yeni ana hat SoC aileleri (öncelik sırasıyla)
Her aile için aynı alt maddeler (`A2.2x.a` … `A2.2x.j`): ana hat çekirdek kaynağı ve sürüm
seçimi · `pardusm-cihaz-<aile>` paketi ve `cihaz.yaml` · önyükleyici düzeni (`U-Boot`/`lk2nd`/`boot.img`/UEFI) · firmware
politikası (`droid-juicer`/`linux-firmware`) · kurulum belgesi · `dtbs_check` ve test listesi · CI imajı ·
(C) ilk açılış · (C) telefon/tablet işlevleri ve pil ölçümü · `docs/CIHAZLAR.md` satırı.
- [ ] A2.21 **Qualcomm `sm7225` / `qcm6490` / `sc7280`** (Fairphone 4, Fairphone 5, Shiftphone 8): çok güçlü ana hat desteği, 5G, OLED, uzun ömürlü onarılabilir donanım.
- [ ] A2.22 **Rockchip `rk3399s` / `rk3566` / `rk3588`** (PinePhone Pro, PineTab 2, açık SBC/tabletler): özgür donanım, `U-Boot`, donanım kesme anahtarları.
- [ ] A2.23 **NXP `imx8mq`** (Purism Librem 5): tam özgür sürücü yığını, donanım kesme anahtarları.
- [ ] A2.24 **Qualcomm `msm8953` / `sdm660`** (Xiaomi Redmi Note 4 `mido`, Redmi Note 5/7 vb.): Türkiye ikinci el pazarında çok yaygın ve ucuz, ana hat çekirdeği olgun.
- [ ] A2.25 **Qualcomm `sm8150` / `sm8250`** (OnePlus 7/7T/8, Poco F2 Pro / F3 `alioth`, Xiaomi Pad 5 `nabu`): güçlü ana hat GPU/ekran/tablet desteği.
- [ ] A2.26 **Ana hat tabletler:** Xiaomi Pad 5 (`sm8250`), Lenovo/Samsung Snapdragon (`sc7180`/`sc7280`), MediaTek `mt8183`/`mt8195` Chromebook/okul tabletleri (`T1.10`).
- [~] A2.27 **`amd64` UEFI tablet, 2-in-1 ve akıllı tahtalar:** standart Debian/Pardus ana hat çekirdeğiyle aynı imajın `amd64` sürümü (`cihazlar/qemu-amd64`, `cihazlar/amd64-uefi`, `pardusm-cihaz-amd64-uefi`, `build.sh` GPT+`systemd-boot` 512 MB ESP, `growpart` genişletme, `scripts/qemu-uefi-test.sh`; `qemu-amd64` CI `49773691546` yeşil, `amd64-uefi` `lsblk -rno` `PARTN` düzeltmesi `5fbacb5` yeniden doğrulama bekliyor; `T1.02`).
- [ ] A2.28 Aile ekleme şablonu: `cihazlar/<aile>/cihaz.yaml`, `paketler/pardusm-cihaz-<aile>/`, çekirdek config parçası ve üretici entegrasyonu (`CK1.04`).
- [ ] A2.29 **Qualcomm `sm7125` (`miatoll` ana hat portu: Redmi Note 9S/9 Pro/Poco M2 Pro) ve `sm8350`/`sm8450`:** Türkiye'de çok yaygın modellerin Halium olmadan doğrudan ana hat Linux çekirdeğiyle getirilmesi; gelecek açık RISC-V/ARM64 donanım takibi.

### A3. Ana hat cihaz getirme (Mainline Bringup) hattı ve ortak mühendislik
- [ ] A3.01 **Mainline cihaz getirme rehberi ve araç takımı ("Ana Hatta Port"):** seri konsol (UART), `ramoops`/`pstore`, USB gadget, stok `dtb`/panel parametre çıkarımı, `dt-validate` ve 8 adımlı doğrulama akışı (`DR5.9`, `D1.03`).
- [~] A3.02 (`faef732`, CI `49772287874` yeşil: `scripts/build-kernel.sh` çoklu aile parametresiyle genelleştirildi; kalan: 2. SoC ailesi CI matrisi) **Çoklu SoC ana hat çekirdek derleme matrisi:** `scripts/build-kernel.sh`'nin aile parametreli (`sdm845`, `qcom-mainline`, `rockchip`, `amd64`) genelleştirilmesi ve CI'da paralel `arm64`/`amd64` paket üretimi.
- [ ] A3.03 **Açık önyükleyici (`U-Boot` / `lk2nd` / `systemd-boot` UEFI) geçişi:** destekleyen Qualcomm ve ARM64 cihazlarda Android `boot.img` kısıtlarını kaldırıp standart UEFI/BLS + güvenli A/B açılışına geçiş (`CK1.19`).
- [ ] A3.04 **Ana hat kamera programı (`libcamera` SoftISP + GPU debayering):** `CAMSS`/sensör aygıt ağacı yamaları, 3A (AE/AWB/AF) profilleri ve `sdm845`/`sm7225`/`sm8250` cihazlarında günlük kullanılabilir kamera (`MÇ1.09`, `E21.01`).
- [ ] A3.05 **Ana hat ses ve VoLTE/IMS programı:** `ALSA UCM2`, `q6voice`/`AudioReach`, `callaudiod`/WirePlumber ve yukarı akış Qualcomm/ModemManager VoLTE/IMS desteği takibi (`MS1.04`, `DR5.12`).
- [ ] A3.06 **Ana hat derin uyku ve güç profili programı (`< %1 / saat`):** `RPMh`/`s2idle`/`wakeup_sources`/modem uyandırma ayarlarının her SoC ailesi için ölçülüp `cihaz.yaml`'a işlenmesi (`MÇ1.02`, `DR5.11`).
- [ ] A3.07 **`droid-juicer` ve `linux-firmware` güvenli firmware hattı:** yeni cihazlar için otomatik firmware çıkarma kuralları, SHA256 bütünlük denetimi ve yeniden çıkarma kurtarması (`CK1.11`).
- [ ] A3.08 **postmarketOS, Mobian ve Linux ana hat topluluklarıyla ortak yama akışı:** paylaşılan `dts`, `ucm2`, `libcamera` ve çekirdek yamalarının yukarı akışa (`lore.kernel.org`) gönderilmesi ve yama borcunun azaltılması (`MÇ1.22`, `E20.01`).
- [ ] A3.09 **Türkiye'de erişilebilir ana hat cihaz kataloğu:** ikinci el bulunabilirlik, kilit açma kolaylığı, ana hat olgunluğu ve destek düzeyi matrisi (`E13.02`).
- [x] A3.10 (`8ed9e28`, CI `Denetim` `49772287874` yeşil) **Arşivlenen Halium iskeletinin depodan temizlenmesi:** `build.sh`, `imaj.yml`, `paketler/pardusm-cihaz-halium-miatoll`, `cihazlar/halium-miatoll`, `config/halium/` ve `scripts/halium-kapanis.py` temizlendi; `pardusm-temel` 0.1.3 saf PipeWire'a döndü.

### A4. `x86_64` hızlı doğrulama ve referans platform kulvarı
Ayrıntı: `DR5.17`. Telefon donanımı beklemeden 3–6. katmanların tamamını günlük geliştirmede ve CI'da
doğrulayan hızlı çapraz mimari referans kulvarı.
- [~] A4.01 (`fe00214`: `scripts/qemu-dev.sh` eklendi, `qemu-amd64` imajı CI `49773691546` yeşil; son commit CI doğrulaması bekleniyor) KVM hızlandırmalı günlük geliştirici VM profili (`qemu-amd64`): tek komutla açılan, ses/ağ/dokunmatik ekranlı ve paylaşım klasörlü yerel test ortamı (`E11.02` ile uyumlu).
- [ ] A4.02 `amd64-uefi` canlı/kurulabilir GPT + `systemd-boot` referans imajı: `OVMF` CI açılış denetimi, `dm-verity` ve Secure Boot/`UKI` (`E25.01`) ön denemeleri (`A2.27`).
- [ ] A4.03 `x86_64` grafik ve video hızlandırma doğrulaması: `intel` (`i915`/`xe`), `amdgpu`, `VA-API`/`V4L2` ve dokunmatik 2'si-1 arada tablet/eski dizüstü profilleri (`E16.08`).
- [ ] A4.04 Çapraz mimari eşitlik kapısı (CI): `amd64` ve `arm64` imajlarının aynı paket kümesini, aynı kabuk/servis sürümlerini ve aynı `DR2` işlevsel senaryolarını geçtiğinin otomatik karşılaştırılması.
- [~] A4.05 (`fe00214`: `docs/X86-GELISTIRME.md` yazıldı; CI doğrulaması bekleniyor) Geliştirici hızlı döngü belgesi (`docs/X86-GELISTIRME.md`): `x86_64`'te kabuk/compositor/OTA geliştirip ardından aynı kaynakla `arm64` (`sdm845`) paketine geçiş akışı.

---

## H. Arşiv: Halium yolu (kapsam dışı — karar H1.04, 2026-12-15)

> **Kapsam dışı (proje sahibi kararı, 2026-12-15):** Ciddi, güvenli, güncel çekirdekli ve
> sürdürülebilir bir mobil işletim sistemi için **yalnızca ana hat (mainline) Linux** seçildi
> (`0.2`–`0.3`, `A` bölümü). Halium ön çalışması tarihsel kayıt olarak korunur; madde kimlikleri
> (`H1.01`–`H7.04`) kırılmasın diye `[-]` (kapsam dışı) işaretli arşivdedir. Ayrıntılı ön
> çalışma arşivi: [`KADEME4-HALIUM.md`](KADEME4-HALIUM.md).

### H1. Temel karar ve ön çalışma (tamamlandı / kapatıldı)
- [x] H1.01 Ön çalışma: Droidian trixie yığını, kapanış hesabı (`scripts/halium-kapanis.py`).
- [x] H1.02 Droidian anahtar parmak izi bağımsız kaynaklardan doğrulandı (2027-01-06'da sona eriyor).
- [x] H1.03 Halium önyükleme düzeni kaynaktan doğrulandı (`boot.img`, `initramfs`, `userdata/rootfs.img`).
- [x] H1.04 (Karar 2026-12-15, proje sahibi): Halium yolu resmî üründen çıkarılıp arşivlendi; ana hat (mainline) tek resmî yol seçildi.
- [-] H1.05 Halium sürümü seçimi — kapsam dışı (karar `H1.04`).
- [-] H1.06 Android/Halium derleme sunucusu — kapsam dışı (karar `H1.04`; ana hat çekirdekler GitHub Actions `arm64`'ta derleniyor).
- [-] H1.07 LineageOS/Halium kaynak aynası — kapsam dışı (karar `H1.04`).
- [-] H1.08 Halium topluluk entegrasyonu — kapsam dışı (karar `H1.04`; işbirliği Linux ana hat / postmarketOS / Mobian'a yönlendirildi: `A3.08`).

### H2–H7. Arşivlenen Halium iş kalemleri (tümü kapsam dışı — karar `H1.04`)
- [-] H2.01 `libhybris` paketlemesi — kapsam dışı.
- [-] H2.02 `libgbinder`, `libglibutil` — kapsam dışı.
- [-] H2.03 `lxc-android` ve `android-service` — kapsam dışı.
- [-] H2.04 `halium-wrappers` — kapsam dışı.
- [-] H2.05 `initramfs-tools-halium` kancası — kapsam dışı.
- [-] H2.06 `ofono` + `ofono-binder-plugin` + `ofono2mm` — kapsam dışı.
- [-] H2.07 `pulseaudio-modules-droid` — kapsam dışı.
- [-] H2.08 `sensorfw` hybris köprüsü — kapsam dışı.
- [-] H2.09 `gst-droid` kamera köprüsü — kapsam dışı.
- [-] H2.10 `feedbackd` hybris arka ucu — kapsam dışı.
- [-] H2.11 `geoclue` hybris sağlayıcısı — kapsam dışı.
- [-] H2.12 `bluebinder` Bluetooth köprüsü — kapsam dışı.
- [-] H2.13 Halium parmak izi (`fpd`) — kapsam dışı.
- [-] H2.14 Halium NFC/FM — kapsam dışı.
- [-] H2.15 `pardusm-halium-api<NN>` paketleri — kapsam dışı.
- [-] H2.16 Droidian karşılaştırmalı test listesi — kapsam dışı.
- [-] H2.17 Droidian `eksik-kaynaklar.txt` paketleme — kapsam dışı.
- [-] H2.18 `miatoll` Halium imajında `flatpak` kurulum hatası — kapsam dışı (`A3.10` ile temizlenir; `miatoll` ana hat `sm7125` yoluna alındı: `A2.29`).
- [-] H2.19 `libhybris` Vulkan/MediaCodec köprüsü — kapsam dışı.
- [-] H3.01 LineageOS + Halium kaynak indirme — kapsam dışı.
- [-] H3.02 Halium 12/13 GSI derlemesi — kapsam dışı.
- [-] H3.03 Android kabı küçültme — kapsam dışı.
- [-] H3.04 Android sistem imajı bütünlüğü — kapsam dışı.
- [-] H3.05 Halium GSI tekrarlanabilir derleme — kapsam dışı.
- [-] H3.06 Android aylık güvenlik bülteni izleme — kapsam dışı.
- [-] H3.07 Halium 9-11 sistem kabı — kapsam dışı.
- [-] H3.08 Halium GSI VNDK matrisi — kapsam dışı.
- [-] H4.01 Halium cihaz tanım biçimi — kapsam dışı (tek ana hat şeması: `CK1.03`).
- [-] H4.02 `scripts/halium-cekirdek.sh` — kapsam dışı (ana hat derleyici: `A3.02`).
- [-] H4.03 Halium çekirdek config denetleyicisi — kapsam dışı.
- [-] H4.04 Halium çekirdek derleme matrisi — kapsam dışı (ana hat matrisi: `A3.02`).
- [-] H4.05 `pardusm-cihaz-halium-*` üretici — kapsam dışı.
- [-] H4.06 Halium uyumluluk denetleyicisi — kapsam dışı.
- [-] H4.07 Halium port belgesi — kapsam dışı (ana hat port rehberi: `A3.01`).
- [-] H4.08 Halium topluluk port ölçütleri — kapsam dışı.
- [-] H4.09 Halium stok vendor veritabanı — kapsam dışı.
- [-] H5.01 `pardusm-compositor` hwcomposer arka ucu — kapsam dışı.
- [-] H5.02 PipeWire Android ses köprüsü — kapsam dışı.
- [-] H5.03 `libcamera` hybris boru hattı — kapsam dışı (ana hat `libcamera` SoftISP: `A3.04`).
- [-] H5.04 `pardusm-kur` Halium desteği — kapsam dışı (`pardusm-kur` ana hat cihazlara odaklanır: `E15.01`).
- [-] H5.05 Halium `cgroup`/`wakelock` uyumu — kapsam dışı.
- [-] H6.01 Halium Dalga 1 (`miatoll`/`sargo`) — kapsam dışı (`miatoll` ana hat `sm7125` olarak `A2.29`'da).
- [-] H6.02 Halium Dalga 2 — kapsam dışı.
- [-] H6.03 Halium Dalga 3 — kapsam dışı.
- [-] H6.04 Halium Dalga 4 — kapsam dışı.
- [-] H6.05 Halium MediaTek araştırması — kapsam dışı.
- [-] H6.06 Halium bakım sorumlusu — kapsam dışı.
- [-] H7.01 Halium çekirdek yaşı politikası — kapsam dışı.
- [-] H7.02 LXC Android kabı yalıtımı — kapsam dışı.
- [-] H7.03 Vendor salt okunur politikası — kapsam dışı.
- [-] H7.04 Halium destek sınır tablosu — kapsam dışı.

---

## S. Sistem tabanı: imaj tabanlı, güvenli güncellenen sistem

### S1. İmaj yapısı
- [x] S1.01 `mmdebstrap` ile Pardus 25 kök dosya sistemi; cihaz başına imaj (`build.sh`).
- [x] S1.02 LUKS2 disk şifreleme (deneysel; `unl0kr`, argon2id 256 MB; QEMU'da açılış, anahtar yenileme ve parola değişimi sınandı: CI 49532150529).
- [ ] **S1.03 (K)** İmaj aracı seçimi: `mkosi`, `systemd-repart` + `systemd-sysupdate`, RAUC,
  OSTree karşılaştırması (`DR5.8`; Pardus 25 deposunda var/yok denetimi ve QEMU prototipiyle). Ölçütler: A/B, imza,
  delta güncelleme, Android `boot.img` / `U-Boot` / `lk2nd` / UEFI önyükleyicileriyle uyum, kurtarma.
- [ ] S1.04 Salt okunur kök (`/usr` imzalı, `dm-verity`), yazılabilir `/etc` overlay katmanı (fabrika ayarında temizlenir) ve `/var`.
- [ ] S1.05 Ayrı şifreli veri bölümü (`/home`, `/var/lib`; LUKS2 + `fscrypt` BFU/AFU geçişi: `E5.06`, `DR5.10`): fabrika ayarı = şifreleme anahtarını yok edip bölümü silmek.
- [ ] S1.06 Bölüm düzeni: telefonda A/B yuvalar (OnePlus 6 gibi; `qbootctl`), A-only cihazlarda yedek boot/kurtarma imajı.
- [ ] S1.07 Mevcut ilk açılış kurulumu: `pardusm-genislet` (ext4/LUKS büyütme; var), benzersiz makine kimliği (`machine-id`) ve SSH/cihaz anahtar üretimi (`S1.10` gelene dek).
- [ ] S1.08 Bellek: `zram` (zstd) + `systemd-oomd` (PSI; kendi çekirdeğimizde açık) + uygulama başına cgroupv2 sınırı (`app-*.scope`); düşük RAM'de donma yerine öndeki uygulamayı ve ses/arama servislerini koruyarak arka planı kapatma.
- [ ] S1.09 Servis yalıtımı: bütün Pardus Mobil servislerinde `ProtectSystem=strict`, `PrivateTmp`, `ProtectHome`,
  `NoNewPrivileges`, `CapabilityBoundingSet`, `SystemCallFilter`; `systemd-analyze security` ortalama exposure < 3.0 CI kapısı (`DR2`, `Q1.11`).
- [ ] S1.10 `systemd-repart` ile bildirimli bölüm kurulumu: `S1.03` sonrası `pardusm-genislet`'in yerini alarak ilk açılışta şifreli veri bölümü ve A/B yuvalarını otomatik oluşturur.
- [~] S1.11 (`141306e`: `pardusm-tani 0.1.2` ile `systemd-analyze` süre ve eşik denetimi eklendi; QEMU CI doğrulaması bekleniyor) Açılış süresi bütçesi (`systemd-analyze` + kritik zincir grafiği): hedef < 15 sn (cihaz), < 90 sn (QEMU, KVM'siz); her imaj CI'da ölçülür (`DR2`).
- [ ] S1.12 Uygulamaların arka planda askıya alınması (cgroupv2 `freezer`): görünmeyen uygulama CPU/pil yemez; bildirim, ses ve etkin indirme izinleriyle dengeli (`E2.02`).
- [ ] S1.13 Dosya sistemi ve flaş (UFS/eMMC) ömrü: F2FS vs ext4 karşılaştırması, düzenli `fstrim`, `noatime`, günlük/önbellek yazım bütçesi (< 150 MB/gün; `DR2`).
- [ ] S1.14 Derin bekleme ve arka plan birleştirme (Doze eşdeğeri): ekran kapalıyken zamanlayıcı birleştirme, ağ bakım pencereleri, agresif `S1.12` dondurma ile `< %1 / saat` bekleme pili (`DR5.11`).
- [ ] S1.15 Termal denetim motoru (`thermald` / `CK1.15` profilleri): SoC/pil/cilt sıcaklığına göre kademeli CPU/GPU/parlaklık/şarj kısıtı ve kritik eşikte güvenli kapatma (`DR5.11`).
- [ ] S1.16 Güvenli zaman eşitleme (`chrony` + NTS / Network Time Security): sahte saatle TLS/sertifika saldırılarına karşı koruma ve çevrimdışı RTC sapma düzeltmesi (`MS1.14`).

### S2. Güncelleme
- [ ] S2.01 İmzalı güncelleme paketi (tüm sistem) ve delta (zchunk / casync / RAUC delta; hedef < 200 MB; `DR5.2`).
- [ ] S2.02 A/B ile güvenli geçiş: etkin olmayan yuvaya yaz → "bir kez dene" (`qbootctl`/önyükleyici bayrağı) → sağlık denetimi → kalıcı.
- [~] S2.03 (`pardusm-tani --health` güvenlik duvarı denetimi + `pardusm-acilis-onayla.service` sıralama düzeltmesi ve `package-test.sh` regresyon testleri eklendi; gerçek cihaz doğrulaması bekliyor) Sağlık denetimi (`pardusm-saglik`): açılıştan 5 dk içinde kabuk hazır, ağ, (telefonsa) modem ve `pardusm-tani` kritik maddeleri.
- [ ] S2.04 Geri dönüş: sağlık denetimi geçmezse veya açılış başarısız olursa önceki yuvaya otomatik dönüş ve kullanıcıya neden bildirimi (`SY1.03`).
- [ ] S2.05 Güncelleme kanalları: kararlı / deneme / gece; Pardus güvenlik güncellemeleriyle hizalı; kanal değiştirme uyarısı.
- [ ] S2.06 Arayüz: Merkez/Ayarlar güncelleme sayfası (`SY5.15`); ölçülü ağda (mobil veri) indirmeme, pil < %30 bekleme, gece yeniden başlatma seçeneği.
- [ ] S2.07 Uygulamalar ayrı: Flatpak (`MS1.10`) sistem imajından bağımsız güncellenir ve tek tıkla önceki sürüme dönebilir.
- [ ] S2.08 Root'lu Pardus kapsayıcısı (`distrobox`/`systemd-nspawn`): salt okunur sistemi bozmadan isteyen geliştirici için tam `apt` ortamı.
- [ ] **S2.09 (K)** `apt` deposunun ve OTA güncelleme sunucusunun yayın yeri (öneri: GitHub Pages / sürüm dosyaları; büyük imajlar için üniversite aynası + CDN).
- [ ] S2.10 Çevrimdışı ve yerel ağ OTA güncellemesi: USB bellekten imzalı güncelleme paketi yükleme ve okul/kurum içi yerel LAN OTA aynası (MEB/kurum ağları: `T1.11`).
- [ ] S2.11 Sistem uzantıları (`systemd-sysext` / `confext`): salt okunur kökü bozmadan isteğe bağlı geliştirici araçları, ek sürücü veya kurum yapılandırma katmanı ekleme.

### S3. Kurtarma
- [ ] S3.01 Kurtarma ortamı (`initramfs` tabanlı, dokunmatik arayüz: `SY1.04`): veri yedeği, onaylı fabrika ayarı, A/B yuva değiştirme, USB ağı, günlük dışa aktarımı.
- [ ] S3.02 Uzaktan tanı: USB ağı (`172.16.42.1`) + açık anahtarlı SSH (kurtarmada da etkin, normal oturumda varsayılan kapalı: `GL8.03`).
- [ ] S3.03 Fastboot ile kurtarma belgesi ve `pardusm-kur --kurtar` (`E15.01`, `DR5.14`).
- [ ] S3.04 **Önyükleme döngüsü koruması (bootloop guard) ve donanım bekçisi:** art arda 3 başarısız açılışta otomatik A/B önceki yuvaya dönüş; önceki yuva da açılamazsa doğrudan kurtarma ortamına (`S3.01`) düşme ve `pstore`/`ramoops` çekirdek çökme günlüğünü saklama (`SY1.06`, `MÇ1.17`).
- [ ] S3.05 Kurtarma ortamından donanım tanılama kipi: ekran ölü piksel/dokunmatik ızgara, fiziksel tuşlar, ses, mikrofon, titreşim, şarj ve depolama SMART sağlığı testi (`SY1.07`).

---

## K. Kabuk (C++17 / Qt 6 Widgets, QML yok)

Ayrıntı: `docs/KABUK-TASARIM.md`. Kabuk süreçlerinin hiçbiri `libQt6Qml`/`libQt6Quick`'e bağlanmaz (CI denetimi).

### K1. Yapılanlar (0.5.0)
- [~] K1.01 (CI `Denetim` yeşil: `49630600922`; QEMU `49630606052`: ana ekran + 25 uygulama + dokunarak açma geçti) Ana ekran: Türkçe arama, kinetik ızgara, yaylı giriş ve açılış geçişi, Pardus Mobil
  vektör simgeleri, süperelips kutular, kendi `.desktop` okuyucusu, açık uygulamayı öne getirme.
- [~] K1.02 (QEMU `49630606052`: çubuk hazır, `phoc` katman geçişi `5df0dc2` ile düzeltildi, yeniden CI doğrulaması bekliyor; tanı `GL3.04`) Gezinme çubuğu: alt kenardan fırlatma = ana ekran, yana = uygulama değiştir.
- [x] K1.03 (CI `49605173048` ve `49630606052`: açılışta kilitli, yanlış PIN açmadı, doğru PIN açtı, `loginctl` yeniden kilit geçti) Kilit ekranı: PIN/PAM, harfli parola, logind Lock, katlanan bekleme, çökmede kilitli dönüş.
- [~] K1.04 (CI `49605173048` ve `49630606052`: durum çubuğu hazır, ağ "kablolu") Durum çubuğu: saat, ağ, pil. Güç düğmesi: kısa = kilit, uzun = kapat.
- [~] K1.05 (QEMU `49630606052`: `denetim-tahta.log` ve `09_Akıllı tahta ve tablet (yatay).png` geçti) Uyarlanır düzen: telefon / tablet / akıllı tahta.
- [~] K1.06 Telefonda Phosh ↔ kabuk geçişi (`polkit` kuralı, `auth_admin` sertleştirmesi `5df0dc2`); `PARDUSM_KABUK=1` imaj seçeneği.
- [x] K1.07 Qt'siz çekirdek kütüphane (`shell_core`), birim ve fuzzing-duman testleri; CI'da `-Werror` + `clang-tidy` temiz (`Denetim` `49638906419` `pardusm-kabuk` yeşil; 0.7.0 modüler mimari doğrulamada).

### K2. Telefon için zorunlular (G1)
- [~] K2.01 (`0dc33b6`, CI `49772287874` ve `49773691546` yeşil: kabuk 0.6.0 `--bildirim` sunucusu ve çekirdek testleri; kalan: satır içi yanıt, kanallar, kalıcı 24 saat geçmiş) Bildirim sunucusu (`org.freedesktop.Notifications` 1.2, ayrı `--bildirim` süreci; `DR5.4`): bildirim kartları, gruplama,
  eylemler, satır içi yanıt, kilit ekranında gizlilik seçeneği, rahatsız etme kipi.
- [~] K2.02 (`0dc33b6`, CI `49772287874` ve `49773691546` yeşil: panel tetiklemeli çekmece ilk sürüm; kalan: yaylı kaydırma ve yana atma fiziği) Bildirim çekmecesi yüzeyi ve fiziği: üst kenardan yaylı aşağı açılma, hızlı ayarlar ızgarası, yana kaydırarak kapatma, uzun basınca bildirim ayarı (`GL2.04` panel tetiklemesiyle).
- [~] K2.03 (`0dc33b6`, CI `49772287874` ve `49773691546` yeşil: temel hızlı ayar ızgarası; `0.8.0`: Bluetooth döşemesi BlueZ'den gerçek durumu okuyor + Bluetooth cihazları alt sayfası; kalan: canlı NM/PipeWire/VPN alt sayfaları ve ses çıkışı seçici) Hızlı ayarlar (`DR5.5`): Wi-Fi, mobil veri, Bluetooth, uçak kipi, el feneri, döndürme kilidi,
  karanlık tema, gece ışığı, rahatsız etme/odaklanma, konum, sıcak nokta, VPN, parlaklık sürgüsü, ses sürgüsü ve ses çıkışı seçici (`SY4.19`).
- [ ] K2.04 Gelen arama ekranı (kilitliyken de, ayrı yüksek öncelikli yüzey): `gnome-calls` / ModemManager ile; yanıtlama/reddetme/mesajla reddetme, yakınlık sensörü ekran kapatma (`SY3.06`).
- [~] K2.05 (`0.7.0`: `emergency_info` veri modeli + `emergency_panel` acil arama/tıbbi kart arayüzü eklendi; CI/QEMU doğrulaması bekleniyor) Kilitliyken acil arama (112) tuş takımı ve tıbbi bilgi kartı (kan grubu, alerji, acil kişiler; `SY3.05`).
- [ ] K2.06 SIM PIN / PUK doğrulama ekranı (`ModemManager` üzerinden, kalan deneme sayısıyla; `SY3.08`).
- [~] K2.07 (`0.7.0`: Qt'siz `idle_manager` karartma/kilitleme durum makinesi ve `core_tests` testleri eklendi; compositor idle protokol bağlantısı kalan) Boşta karartma ve kilitleme (`ext-idle-notify` / `wlr-idle`; ekran kapatma: `wlr-output-power`; kilit zaman aşımı ayarı).
- [~] K2.08 (`0.7.0`: `brightness` gamma 2.2 algısal eğrisi + `system_controls` sysfs/logind parlaklık kontrolü yazıldı; ortam ışığı sensörü kalan) Ekran parlaklığı (`backlight`, `logind SetBrightness`, logaritmik eğri) ve ortam ışığı sensörüyle uyarlamalı otomatik parlaklık (hissteresisli).
- [ ] K2.09 Ekran döndürme (`iio-sensor-proxy` → `wlr-output-management`), döndürme kilidi ve kilitliyken köşede "döndür" öneri düğmesi.
- [ ] K2.10 `polkit` kimlik doğrulama aracısı (yetki isteyen uygulamalar için PIN/parmak izi penceresi; `SY4.12`).
- [ ] K2.11 Ekran klavyesi denetimi: `text-input-v3`/`input-method-v2` üzerinden metin alanı odağında açma/kapama; Türkçe Q ve F düzenleri (`E3`, `E22`).
- [~] K2.12 (`0.7.0`: `brightness` PipeWire ses ayrıştırıcısı + `system_controls` ve hızlı ayar çekmecesi ses denetimi yazıldı; akış seçici kalan) Ses denetimi: donanım ses düğmeleri (`PipeWire`), akış seçici (zil/medya/arama/alarm: `MS1.17`), ses çıkışı değiştirici ve sessiz/titreşim göstergesi (`SY4.10`).
- [ ] K2.13 Pil düşük (%15/%5) uyarıları, aşırı ısınma/düşük depolama bildirimleri, şarj animasyonu, güç tasarrufu kipi (`SY4.16`).
- [ ] K2.14 Ekran görüntüsü (güç + ses kısma, `screencopy` ile), kayan önizleme kartı, kırpma/işaretleme ve paylaşım (`SY4.11`, `E16.01`).
- [~] K2.15 (`d839c1b`: kilit D-Bus sinyali ve kilitliyken hassas hızlı ayar/bildirim sınırı yazıldı; CI doğrulaması bekleniyor) Kilit ekranı güvenlik sınırları: kilitliyken uçak kipi, mobil veri kapatma, sıcak nokta, USB veri ve hassas hızlı ayarları PIN'siz değiştirme engeli (`G1.05`, `E18.02`).
- [ ] K2.16 Bildirim kanalları, sessiz bildirimler ve 24 saatlik bildirim geçmişi (yanlışlıkla kaydırılan bildirimleri geri görme; `MS1.09`, `SY4.24`).
- [ ] K2.17 Odaklanma ve uyku kipleri: İş / Ders / Uyku profilleri (seçili uygulama/bildirim süzgeci, gri tonlama, takvim/saat otomasyonu).
- [ ] K2.18 Canlı etkinlik çubuğu (durum çubuğu hap göstergesi): süren arama, zamanlayıcı, yol tarifi, ekran/ses kaydı ve etkin indirme için anlık durum ve tek dokunuşla dönüş.

### K3. Gezinme ve çoklu görev (G2)
- [~] K3.01 (`d1f3642`: `--son` süreci, yatay kart listesi ve sabitleme yazıldı; kalan: `screencopy` canlı önizleme ve CI doğrulaması) Son uygulamalar ekranı (`--son`, `DR5.6`): canlı kartlar (`screencopy` / `ext-image-copy-capture`), yatay
  yaylı kaydırma, yukarı atarak kapatma, "tümünü kapat", uygulama kilitleme/sabitleme (`SY4.08`).
- [~] K3.02 (`d1f3642`: gezinme çubuğu → son uygulamalar bağlantısı yazıldı; QEMU doğrulaması bekleniyor) Ana ekranda alt kenardan yukarı = son uygulamalar; yana = son uygulamaya dön.
- [ ] K3.03 Uygulama değiştirme sırasında kart geçişi (yaylı; prototip parametreleriyle).
- [ ] K3.04 Ana ekran düzeni veri modeli ve kalıcılığı: klasörler, sabitlenmiş alt satır (dock), özel sıralama, uygulama gizleme (JSON şeması + yedekleme; etkileşim arayüzü: `GL4.02`).
- [ ] K3.05 Arama sağlayıcıları mimarisi: D-Bus `SearchProvider2` köprüsüyle ayarlar, kişiler, dosyalar, hesap makinesi ve çevrimdışı sözlük sorgulama (arayüz sunumu: `GL4.05`).
- [ ] K3.06 Bölünmüş ekran (tablet/akıllı tahta ve geniş telefonlarda yatay kip, sürüklenebilir ayırıcı: `SY4.21`), yüzen pencere (tablet/masaüstü kipi: `E7.02`).
- [ ] K3.07 **Resim içinde resim (PiP) ve sistem geneli kenar geri hareketi:** sol/sağ kenardan içe kaydırmayla öngörülü geri hareketi (görsel ok ipucu) ve video/harita/görüşme için sürüklenip ölçeklenebilir PiP penceresi (`SY4.20`).
- [ ] K3.08 Uygulama yaşam döngüsü ve durum geri yükleme: OOM veya cgroup dondurma (`S1.12`) öncesi son kare anlık görüntüsü + durum kaydetme sinyali; yeniden dokununca `< 300 ms` hızlı devam (`DR2`).
- [ ] K3.09 Ekran kesikleri, yuvarlak köşeler ve klavye çakışma güvenli alanları (`CK1.05`): klavye açılınca pencereyi yeniden boyutlandırma/kaydırma ve çentik/delik çevresinde güvenli kenar boşlukları.

### K4. Kendi compositor'ümüz (G3)
- [ ] K4.01 `uygulamalar/pardusm-compositor` (C++17 + `wlroots` 0.18, `DR5.7`): DRM/KMS, `libinput`, `libseat`, sahne grafiği (`wlr_scene`).
- [ ] K4.02 Protokoller: `xdg-shell`, `layer-shell`, `ext-session-lock`, `foreign-toplevel` (ext + wlr),
  `screencopy` / `ext-image-copy-capture`, `input-method-v2`, `text-input-v3`, `virtual-keyboard`,
  `idle-notify`, `output-power`, `output-management`, `presentation-time`, `viewporter`, `fractional-scale`,
  `xdg-activation`, `cursor-shape`, `data-control` (pano), `wp-security-context-v1`.
- [ ] K4.03 `pardusm-hareket-v1` özel protokolü (`protokoller/pardusm-hareket-v1.xml`): kenar hareket yakalama ve çift tamponlu canlı sahne dönüşümü.
- [ ] K4.04 Prototipteki 1:1 hareketler: uygulama penceresi parmağa bağlı 1→0.58 küçülür, parmak hızını koruyarak yayla oturur.
- [ ] K4.05 Sunucu tarafı `ext-session-lock-v1`: kilit ekranı ölürse yüzeyi boşaltıp kilidi korur, yeni çıktıları otomatik kilitler (istemci geçişi: `GL1.01`).
- [-] K4.06 Halium için `hwcomposer` arka ucu — kapsam dışı (karar `H1.04`; compositor yalnızca saf DRM/KMS + Mesa kullanır).
- [ ] K4.07 Çoklu ekran ve harici ekran (USB-C DisplayPort Alt Mode): bağımsız ölçek, masaüstü kipi görev çubuğu ve pencere yerleştirme (`E7.01`, `SY4.17`).
- [ ] K4.08 Performans hedefleri: 60/90/120 fps akıcılık, kaçan kare < %1, dokunma gecikmesi < 50 ms; `presentation-time` ölçüm aracı (`DR2`).
- [ ] K4.09 QEMU'da Pixman ile tam otomasyon sınaması; gerçek cihazda özgür Mesa GL/Vulkan (`freedreno`/`turnip`/`panfrost`).
- [ ] K4.10 Pil ve çizim optimizasyonu: tam ekran video/oyunda **doğrudan tarama (direct scanout)**, kısmi yeniden çizim (damage tracking), `linux-drm-syncobj-v1` (explicit sync) ve VRR/LTPO yenileme hızı geçişi.
- [ ] K4.11 Renk yönetimi ve erişilebilirlik gölgelendiricileri: `color-management-v1` (sRGB/Display-P3), gece ışığı renk sıcaklığı matrisi (`E4.01`), renk körlüğü (Daltonizm) filtreleri ve odaklanma gri tonlaması (`K2.17`).
- [ ] K4.12 Compositor güvenlik sınırları: ayrıcalıklı protokolleri yalnızca compositor'ün başlattığı kabuk süreçlerine (`WAYLAND_SOCKET`) sınırlama, parola/hassas yüzeylerde ekran görüntüsü ve kayıt maskeleme (`E5.09`), Flatpak `wp-security-context-v1` kimlik doğrulaması.

### K5. Erişilebilirlik ve yerelleştirme
- [ ] K5.01 Ekran okuyucu (`Orca` + `E22.03` nöral Türkçe ses) uyumu: Qt erişilebilirlik ağacı (`AT-SPI2`), odak sırası, etiketler (`DR2`: 0 etiketsiz etkileşimli öğe).
- [ ] K5.02 Büyük yazı (%85–%200), kalın yazı, yüksek karşıtlık (≥ WCAG AA 4.5:1), hareketleri azaltma (yay yerine anlık geçiş).
- [ ] K5.03 Dokunma ergonomisi standartları: en az 48×48 mantıksal px dokunma alanları, başparmak bölgesinde birincil eylemler (ekranı aşağı indirme kipi: `E4.07`).
- [ ] K5.04 Bütün metinler çeviri sistemine (`Qt Linguist .ts` / `gettext`): Türkçe (%100) ve İngilizce taban, Weblate entegrasyonu (`E14.02`).
- [ ] K5.05 Sağdan sola (RTL) diller için ayna düzen denetimi ve çift yönlü metin (BiDi) testleri.
- [ ] K5.06 Gelişmiş erişilebilirlik donanımı: harici Braille ekranı (`brltty`), anahtar erişimi (switch access), sesli denetim, renk körlüğü filtreleri (`K4.11`), işitme cihazı uyumu (BT ASHA/LE Audio) ve canlı altyazı arayüzü (`E22.04`).

### K6. Kabuk kalitesi
- [ ] K6.01 Arayüz test çerçevesi: Qt Test (`offscreen`) ile bileşen birim testleri, altın ekran görüntüsü karşılaştırması ve erişilebilirlik ağaç doğrulaması (CI entegrasyonu: `GL6.02`).
- [ ] K6.02 QEMU'da uçtan uca senaryo testleri (var: kilit, ana ekran, uygulama açma, hareket, akıllı tahta); bildirim, hızlı ayarlar, son uygulamalar, PiP, gelen arama ve captive portal eklenecek.
- [ ] K6.03 Bellek, CPU ve uyanma bütçesi: süreç başına PSS/RSS ve saniyede uyanma sayısı ölçümü (hedef: kabuk + servisler < 600 MB `DR2`), bellek sızıntısı takibi.
- [ ] K6.04 Tema sistemi: açık/koyu, dinamik vurgu rengi (duvar kâğıdından türetme `GL4.07`), GTK4/libadwaita ve Qt 6 arasında tek renk paleti eşlemesi.
- [ ] K6.05 Yerel geliştirici üst katmanı (HUD, varsayılan kapalı): anlık FPS, kare süresi grafiği, dokunma koordinatları, yerleşim sınırları ve canlı Wayland/D-Bus olay göstergesi (`SY4.25`, `E24.02`).

---

## U. Uygulamalar

- [x] U1.01 Pardus Mobil Merkezi (`uygulamalar/pardusm-merkez`, Rust + GTK4): sistem, güvenlik, şifreleme, tanı (QEMU 04 ekranı, CI 49587855075).
- [x] U1.02 Hoş Geldin (`uygulamalar/pardusm-hosgeldin`, Rust + GTK4): ilk ayarlar, zorunlu parola değişimi, şifreleme adımı (QEMU 03 ekranı, CI 49532150529).
- [x] U1.03 Varsayılan uygulamalar (GNOME mobil uyumlu temel seti, `geary`).
- [ ] U1.04 Birleşik Ayarlar uygulaması: Merkez ile GNOME Ayarlar'ın mobil karşılığının tek uygulamada birleştirilmesi (`SY5.01`–`SY5.19`, `GL7.01`).
- [ ] U1.05 Telefon ve Mesajlar uyarlamaları: `gnome-calls`/`chatty` üzerinde Türk operatör APN/MMS (`MS1.03`), çift SIM (`E1.01`), numara engelleme (`E1.06`), `+90` numara eşleştirme (`E22.05`).
- [ ] U1.06 **Pardus Mağaza istemci uygulaması:** `MS1.10` ve `DR5.3` arka ucunu kullanan mobil öncelikli mağaza arayüzü (`SY6.09`; GNOME Yazılım'ın yerini aşamalı olarak alır).
- [ ] U1.07 Seçili Pardus uygulamalarının mobil arayüz uyarlaması (360 px genişlik, dokunma, karanlık tema): Pardus Yazılım Merkezi, Pardus Hata Bildirici, Pardus Kalem (uyumluluk tarama matrisi: `E6.02`).
- [ ] U1.08 Android uygulamaları (isteğe bağlı): Waydroid — saf ana hat çekirdekte (`MÇ1.23` `binderfs` + Mesa `freedreno`/`turnip` donanım hızlandırma; Halium gerektirmez), yalıtımlı dosya/izin köprüsü. Banka ve Play Integrity gerektiren uygulamalar hedef değil (dürüst not).
- [ ] U1.09 Yalıtılmış PWA (Web Uygulaması) çalıştırıcı çerçevesi: ayrı profil/çerez yalıtımı, `.desktop` ve simge üretici, alan adı sabitleme (Türkiye kamu paketi: `E9.01`).
- [ ] U1.10 Yedekleme ve geri yükleme arayüzü (`MS1.12` motoru üstünde, Merkez/Ayarlar içinde adım adım şifreli yedek ve aktarım: `SY6.11`).
- [ ] **U1.11 (K)** Kamera uygulaması seçimi (`Megapixels` / `Snapshot` / özgün mobil kamera; ana hat `libcamera` + `SoftISP`, 3A ve QR tarama: `A3.04`, `E21`).
- [ ] U1.12 Yalıtılmış ve düzenli güvenlik yamalı ortak WebView bileşeni (PWA `U1.09`, captive portal `MS1.19` ve uygulama içi bağlantılar için izleyici engellemeli).
- [ ] U1.13 Parola yöneticisi ve 2FA (TOTP) uygulaması entegrasyonu (KeePassXC / açık 2FA uyumlu; `MS1.20` Secret Service ve klavye otomatik doldurmayla bütünleşik).
- [ ] U1.14 Belge/QR tarayıcı (PDF dışa aktarım, perspektif düzeltme, çevrimdışı Türkçe OCR), PDF açıklama/imzalama ve yerel ses kaydedici (gürültü gidermeli; `SY6.12`).
- [ ] U1.15 Dosyalar uygulamasında ağ ve çevrimdışı aktarım eklentileri: SMB/SFTP/WebDAV bağlantıları, Çöp Kutusu (`MS1.22`) ve yerel hızlı paylaşım (`MS1.24`).

---

## T. Akıllı tahta ve dokunmatik cihazlar (ikincil hedef — ETAP yerine geçmez)

Aynı kabuk büyük dokunmatik ekranlarda kendini uyarlar (`K1.05`). **Karar (`T1.11`, 2026-12-15):**
ana odak telefon ve tablettir; bu bölüm Pardus ETAP'ın rakibi değil, bağımsız okullar/kiosk/tabletli
sınıflar için isteğe bağlı modül ve ETAP'la ortak bileşen paylaşımı (`E6.04`) olarak tutulur (`DR5.15`).
- [~] T1.01 1920x1080 yatay akıllı tahta düzeni QEMU'da (`scripts/qemu-tahta.sh`; QEMU `49630606052`: geçti, yeniden doğrulama `49642064328` sürüyor).
- [~] T1.02 `amd64` imaj: x86 akıllı tahta bilgisayarları ve tabletler için önyüklenebilir GPT + `systemd-boot` UEFI disk imajı (`cihazlar/amd64-uefi`, `scripts/qemu-uefi-test.sh`) ve hızlı KVM öykünücüsü (`cihazlar/qemu-amd64`), aynı kök dosya sistemi (`A2.27`; CI doğrulaması sürüyor, Secure Boot araştırması ayrı).
- [ ] T1.03 (C) Tahta dokunmatik çerçeveleri (IR/kapasitif): çoklu dokunma (≥ 10–20 nokta), kalibrasyon aracı (`SY7.04`),
  avuç içi reddi; Türkiye okullarındaki etkileşimli tahta donanım envanteri.
- [ ] T1.04 Kalem girişi (tablet ve tahta): basınç, eğim, silgi ucu; düşük gecikmeli çizim ve beyaz tahta uygulaması.
- [ ] T1.05 Çok kullanıcı ve hızlı kullanıcı değiştirme (öğretmen/öğrenci/EBA kimlik araştırması); oturum bitince temizlenen misafir oturumu.
- [ ] T1.06 Kiosk ve sınav kipi: yalnızca izinli uygulamalar, ağ/URL beyaz listesi, USB bellek engeli, oturum sonunda otomatik sıfırlama (`SY7.03`, `E10.03`).
- [ ] T1.07 Okul ağı dağıtım ve yerel yönetim katmanı: okul içi çevrimdışı depo/OTA önbelleği (`S2.10`), toplu güncelleme penceresi, sınıf filo konsolu (genel MDM protokolü: `E10.02`).
- [ ] T1.08 Ekran klavyesi büyük ekran düzeni (iki el, bölünmüş, sürüklenebilir yüzen klavye, Türkçe Q ve F).
- [ ] T1.09 Sınıf araçları: ekran dondurma, her uygulamanın üstünde kalemle işaretleme, beyaz tahta kipi, ekran yansıtma (Miracast/yerel WebRTC; `SY7.02`).
- [ ] T1.10 Tablet ailesi (`A2.26`) ile ortak paketler, yatay/dikey uyarlama ve çoklu pencere profili.
- [x] **T1.11 (Karar 2026-12-15, proje sahibi)** Pardus ETAP'ın yerine geçilmez; `T` bölümü ikincil hedef (ortak bileşen paylaşımı, kiosk ve tabletli sınıf kipi) olarak düşürüldü; MEB/ETAP ile isteğe bağlı bileşen paylaşımı (`E6.04`).
- [ ] T1.12 Sıfır-dokunuş QR kurulumu: Hoş Geldin başlangıcında (`SY2.10`) yönetici QR kodu okutularak Wi-Fi, MDM kaydı, sertifika ve okul uygulama setinin otomatik yüklenmesi.
- [ ] T1.13 Öğretmen/sınıf yönetim konsolu (`SY7.05`): sınıf içi bağlı tahta/tabletlerin görülmesi, dosya dağıtma/toplama, ekran paylaşımı ve sınav kilidi yönetimi.

---

## Ç. Altyapı, derleme ve dağıtım

- [x] Ç1.01 GitHub Actions: Denetim (shellcheck, paket testleri, Rust ve C++ derlemeleri),
  İmaj (`qemu`/`sdm845`/yeni ana hat aileleri), Çekirdek iş akışları; `arm64` yerel sunucuda.
- [x] Ç1.02 Uygulamalar Pardus 25 chroot'unda internetsiz derleniyor (Rust ve C++).
- [ ] Ç1.03 Ölçeklenebilir ana hat derleme altyapısı (isteğe bağlı): çoklu SoC çekirdek matrisi (`A3.02`),
  `arm64`/`amd64` paralel imaj derlemesi ve paylaşımlı önbellek (AOSP derleme sunucusu gerekmez; bugünkü işler GitHub Actions `arm64`'ta çalışır).
- [ ] Ç1.04 Tekrarlanabilir derlemeler: `SOURCE_DATE_EPOCH`, sabitlenmiş paket anlık görüntüleri, iki bağımsız
  derlemenin bit-bit karşılaştırma raporu (`E5.10`, `GL8.05`).
- [ ] Ç1.05 İmza anahtarları: donanım anahtarında (HSM/YubiKey), çevrimdışı kök anahtar, rotasyon ve iptal planı (var: `DEPO-ANAHTARI.md`).
- [ ] Ç1.06 Depo yayımı (`S2.09` kararından sonra): imzalı `apt` deposu, Flatpak deposu, imaj dosyaları ve `SHA256SUMS` ayrık imzası.
- [ ] Ç1.07 Ayna ağı (Türkiye üniversiteleri / ULAKNET) ve CDN, otomatik ayna sağlık kontrolü.
- [ ] Ç1.08 Haftalık/gece imajları ve commit kimliklerinden otomatik sürüm notları üretimi.
- [ ] Ç1.09 CVE takibi: Linux ana hat/LTS + Debian güvenlik bültenleri + Pardus + Mesa/Wayland/ModemManager; otomatik uyarı ve kritik açıkta < 7 gün yama takibi (`DR2`).
- [ ] Ç1.10 Çekirdek, kabuk ve mobil servisler için **ABI/API uyumluluk denetimi** (`abi-dumper`/`abidiff` CI adımı) ve sürümleme sözleşmesi (`E24.01`).
- [ ] Ç1.11 Tedarik zinciri bütünlüğü: SLSA Seviye 2+ derleme kanıtı (provenance), imzalı git etiketleri, otomatik SPDX SBOM (`Y1.16`) ve lisans/CVE kapısı.
- [ ] Ç1.12 Aşamalı dağıtım (canary %1→%10→%50→%100) ve acil geri çekme (kill-switch) OTA yayın hattı otomasyonu (`DR5.2`).
- [ ] Ç1.13 Çoklu mimari paralel derleme ve önbellek altyapısı (`arm64` + `amd64`, paylaşımlı derleme önbelleği: `GL6.03`).

## Q. Test ve kalite

- [x] Q1.01 QEMU otomatik sınama: açılış, Phosh, Türkçe, parola akışı, disk şifreleme, uygulama
  pencereleri (`wlrctl` + ekran ölçütü), kabuk ve akıllı tahta senaryoları.
- [ ] Q1.02 Cihaz laboratuvarı: gerçek telefonlar USB + akıllı güç rölesi + seri konsol (UART) + kamera ile CI'a bağlı (otomatik `fastboot`/U-Boot yazma ve açılış testi); önce OnePlus 6 (`sdm845`), sonra 2. ana hat SoC ailesi (`sm7225`/`sm8250`/`sm7125`).
- [ ] Q1.03 Donanım test senaryoları: arama (iki SIM arası), SMS, mobil veri hızı, Wi-Fi
  dolaşım, askıya alma/uyanma döngüsü (1000 kez), bekleme pil tüketimi (saatlik), sıcaklık.
- [ ] Q1.04 Performans ölçümü ve gerileme kapısı: açılış süresi, kabuğun ilk karesi, uygulama açılış/devam süresi, dokunma gecikmesi, bellek (`DR2`, `E12.07`).
- [ ] Q1.05 Güncelleme testleri: her kararlı sürümden bir sonrakine yükseltme, güç kesilmesi (`E12.02`), bozuk imza reddi ve geri dönüş senaryosu (`S2.04`).
- [~] Q1.06 (`16a4d9b`: 4 `libFuzzer` hedefi + duman sınaması ve ASan/UBSan eklendi; kalan: `cihaz.yaml`/Wayland hedefleri ve CI doğrulaması) Bulanık sınama (fuzzing) hedefleri ve korpusları: `.desktop` okuyucu, SVG yol çözücü, `cihaz.yaml` okuyucu, bildirim biçimlendirici ve Wayland/IPC ayrıştırıcıları (CI çalıştırması: `GL6.05`).
- [ ] Q1.07 Kullanılabilirlik testleri: öğrenciler, öğretmenler ve görme engelli kullanıcılarla oturumlar; bulguların herkese açık özeti.
- [ ] Q1.08 Termal ve pil gerilim testi: 2 saatlik yüksek CPU/GPU/video/modem yükü altında sıcaklık eğrisi, termal kısma (`S1.15`) ve şarj kesme doğrulaması.
- [ ] Q1.09 Ağ ve kesinti dayanıklılık testi: Wi-Fi ↔ 4G/5G geçişi, IPv6-only/464XLAT benzetimi (`MS1.18`), zayıf sinyal, captive portal (`MS1.19`) ve uçak kipi döngüleri.
- [ ] Q1.10 Erişilebilirlik otomatik CI kapısı: Qt/GTK erişilebilirlik ağacında 0 etiketsiz öğe, ≥ WCAG AA 4.5:1 kontrast ve ≥ 48 px dokunma hedefi denetimi (`DR2`, `K5`).
- [~] Q1.11 (`141306e`: `pardusm-tani 0.1.2` ile `systemd-analyze security` ve açık port denetimi eklendi; kalan: Flatpak/USBGuard bypass testleri) Güvenlik ve sızma test paketi: `systemd-analyze security` eşiği (< 3.0), açık port/nftables doğrulaması, Flatpak portal/kaçış sınamaları, kilit ekranı ve USBGuard bypass testleri (`G1`).

## G. Güvenlik ve gizlilik

- [x] G1.01 Güvenlik duvarı (`nftables`) ve otomatik güvenlik güncellemeleri (`pardusm-guvenlik`).
- [x] G1.02 Zorunlu parola değişimi; varsayılan parolayla günlük kullanım engelli (`pardusm-parola-denetle`).
- [ ] G1.03 Doğrulanmış açılış (verified boot) ve geri alma koruması (anti-rollback): kendi anahtarlarımızla imzalı `boot.img`/UEFI çekirdek (cihazın AVB2/Secure Boot izni ölçüsünde) + `dm-verity` salt okunur kök (`S1.04`, `DR5.10`).
- [ ] G1.04 Uygulama yalıtımı: Flatpak portalları + `wp-security-context-v1` (`K4.12`); kamera/mikrofon/konum etkin kullanımında kabuk gizlilik göstergeleri (`E5.01`).
- [~] G1.05 (`d839c1b`: kilitliyken bildirim gizliliği ve hızlı ayar kısıtı eklendi; kalan: USBGuard `E5.07` ve CI doğrulaması) Kilit ekranı gizlilik ve güvenlik koruması: bildirim içeriğini gizleme (`DR5.4`), kilitliyken hassas hızlı ayarları kapatma (`K2.15`) ve USB veri erişimini engelleme (`E5.07`, `MS1.13`).
- [ ] G1.06 Kayıp/çalıntı cihaz koruması: isteğe bağlı ve kendi sunucusuna/imzalı SMS komutuna dayalı uzaktan kilitleme ve güvenli silme (`MS1.13`, `E5.08`) — araştırma.
- [ ] G1.07 Bağımsız güvenlik denetimi ve tehdit modeli doğrulaması (sürüm 1.0 öncesi; rapor kamuya açık yayımlanır: `D1.06`).
- [ ] G1.08 **Bellek ve derleyici sertleştirmesi:** tüm sistem ikililerinde PIE, Full RELRO, `-fstack-clash-protection`, `-D_FORTIFY_SOURCE=3`, ARM64 `PAC`/`BTI`; `hardened_malloc`/Scudo değerlendirmesi ve medya/görüntü/belge ayrıştırıcılarının sıkı `seccomp` kutularında çalışması (`MÇ1.20`).
- [ ] G1.09 **İnce izin kapsamları (Scoped Permissions):** Fotoğraf seçici (yalnızca seçilen görseller), kişi kapsamı, "yalnızca bu kez" tek seferlik izin, 90 gün kullanılmayan uygulamada otomatik izin iptali, sensör (ivme/jiroskop) erişim engelleme anahtarı (`SY4.22`).
- [ ] G1.10 **Ağ ve kimlik gizliliği:** DHCP ana makine adı gizleme, BLE rastgele özel adres (RPA), VPN kesinti anahtarı (kill-switch + IPv6 sızıntı engeli), uygulama başına ayrık VPN tünelleme ve isteğe bağlı Tor/Orbot yönlendirmesi (`E5.03`–`E5.05`).
- [ ] G1.11 **Fiziksel erişim ve adli bilişim karşıtı koruma:** hareketsizlikte otomatik yeniden başlatma (BFU kilidine dönüş, ör. 24–72 saat ayarlanabilir; `MS1.13`), isteğe bağlı panik/zorlama PIN'i (duress PIN — veri kaybı riski açıkça belgelenerek; `DR5.10`).
- [ ] G1.12 **Mağaza ve çalışma zamanı güvenliği:** Flatpak izin denetçisi, zararlı/ihlalci uygulamalar için şeffaf imzalı iptal listesi (`MS1.10`) ve Merkez/Ayarlar güvenlik durumu panosu (`SY5.18`).

## D. Belgeler ve topluluk

- [x] D1.01 Kullanıcı kılavuzu ve SSS (`docs/KULLANICI.md`), cihaz test süreci (`docs/CIHAZLAR.md`).
- [ ] D1.02 Web sitesi (`Y1.01` ad kararından sonra): indirme, cihaz listesi, WebUSB kurulum sihirbazı (`E15.02`), başarım panosu (`E12.07`).
- [ ] D1.03 Ana hat port rehberi (`A3.01`: `dtbs_check`, UART/ramoops, `libcamera`, UCM2), geliştirici rehberi (kabuk, compositor, paketleme, SDK: `E11.01`).
- [ ] D1.04 Tanıtım videoları: gerçek QEMU ve gerçek cihaz kayıtları (yalnızca gerçekleşeni anlatır; `video.yml`).
- [ ] D1.05 Okul pilotu (`T` bölümüyle): bir okulda sınıf içi deneme, öğretmen/öğrenci geri bildirimi ve kamu raporu.
- [ ] D1.06 Güvenlik ve mimari belgeleri: tehdit modeli (`docs/TEHDIT-MODELI.md`), karar günlüğü (`docs/KARARLAR.md`), RFC arşivi (`Y1.25`) ve 1.0 gizlilik teknik incelemesi.
- [ ] D1.07 Otomatik üretilen cihaz yetenek kartları (`cihaz.yaml` `CK1.12` kaynağından): VoLTE, 112, kamera, pil, çekirdek yaşı, EOL tarihi ve bilinen sorunlar.

---

## E. Genişletme: eksik kalan iş kolları

Gözden geçirmede bulunan boşluklar ve ileri düzey mobil işletim sistemi yetenekleri. Her madde ilgili katmana bağlıdır (parantez içinde).

### E1. Telefon ve mesajlaşmanın ayrıntıları (MS)
- [ ] E1.01 Çift SIM (DSDS): SIM seçimi (arama/veri/SMS için ayrı varsayılanlar), SIM adları, renkleri, SIM başına zil sesi ve aramada SIM değiştirme.
- [ ] E1.02 eSIM: cihaz ve modem desteği araştırması (`lpac` / `ModemManager` eSIM), QR ile profil ekleme/silme/etkinleştirme.
- [ ] E1.03 USSD kodları (bakiye, paket sorgulama) ve SIM Araç Takımı (STK) operatör menüleri.
- [ ] E1.04 Arama yönlendirme, arama bekletme, numara gizleme (`ModemManager`/`ofono` ek servis arayüzü).
- [ ] E1.05 Sesli mesaj (voicemail) numarası, bildirimi ve görsel sesli mesaj (VVM) araştırması.
- [ ] E1.06 Numara engelleme ve istenmeyen arama/SMS süzgeci (yerel kara/beyaz liste, isteğe bağlı topluluk listesi, gizli numara reddi).
- [ ] E1.07 **Hücre yayını (Cell Broadcast) acil durum uyarıları:** AFAD/operatör uyarıları; deprem
  ve afet uyarısı tam ekran (`SY3.07`), sessiz kipi aşan sesle ve BFU kilitliyken bile çalışır (Türkiye için kritik; operatör ve mevzuat desteği araştırılır: `Y1.19`, `DR5.13`).
- [ ] E1.08 **112 konum bildirimi (AML):** acil aramada konumun SMS/HTTPS ile otomatik iletilmesi;
  Türkiye'deki 112 altyapısı ve yasal çerçeve araştırması (`Y1.19`, `DR5.13`).
- [ ] E1.09 Arama sesinde yankı ve gürültü giderme (`PipeWire` WebRTC AEC/AGC/NS), HD ses (AMR-WB / EVS) ve işitme cihazı uyumu (`CK1.07`, `DR5.12`).
- [ ] E1.10 SMS/MMS yedeği ve dışa aktarımı; Android'den SMS içe aktarma (`E8.01`).
- [ ] E1.11 Matrix (`chatty`) ve isteğe bağlı XMPP (OMEMO şifreleme); RCS yok (açık uygulaması yok; dürüst not).
- [ ] E1.12 WhatsApp/Telegram/Signal durumu: Telegram'ın Linux istemcisi (mobil uyum ölçülür), WhatsApp
  yalnızca web/PWA; Waydroid seçeneği (`U1.08`). Kullanıcı belgesinde dürüst tablo.

### E2. Bildirim ve arka plan (MS, K)
- [ ] E2.01 **Google'sız anlık bildirim (push):** UnifiedPush dağıtıcısı (`ntfy` / NextPush uyumlu; kendi sunucusu
  ya da isteğe bağlı topluluk sunucusu, tek kalıcı düşük güç bağlantısı); destekleyen uygulamalar (Matrix, Mastodon, e-posta).
- [ ] E2.02 Arka plan politikası: görünmeyen uygulamanın askıya alınması (`S1.12`, `S1.14`) ile bildirim
  ve etkin medya/konum alabilmesi arasındaki denge; uygulama başına "arka planda çalışabilir" izni ve pil uyarısı.
- [ ] E2.03 Zamanlanmış uyanma: alarm, takvim hatırlatıcısı, e-posta eşitleme (`systemd` zamanlayıcıları + RTC + `S1.14` birleştirme).

### E3. Klavye, giriş ve ses (K)
- [ ] E3.01 Türkçe sözcük tahmini ve otomatik düzeltme (`squeekboard` / yeni Wayland klavye + `presage` / `hunspell-tr` + morfolojik Türkçe ek desteği).
- [ ] E3.02 Türkçe F ve Q klavye düzenleri, emoji/GIF/özel karakter paneli, boşluk çubuğunda imleç kaydırma, uzun basarak Türkçe harf seçimi (`E22.01`).
- [ ] E3.03 Çevrimdışı Türkçe konuşmadan yazıya (açık Whisper/Vosk modeli, cihazda; başarım, RAM ve boyut ölçülür) — araştırma.
- [ ] E3.04 El yazısı girişi (tablet ve akıllı tahta, kalemle `T1.04`) — araştırma.
- [ ] E3.05 Donanım klavyesi (USB/BT, kısayollar, Türkçe Q/F) ve fare/dokunmatik yüzey ile kullanım (masaüstü kipi: `E7`).

### E4. Ekran ve deneyim (K, CK)
- [ ] E4.01 Gece ışığı (mavi ışık azaltma), saat ya da gün batımına göre; compositor gölgelendiricisiyle (`K4.11`).
- [ ] E4.02 Karanlık tema her yerde (GTK4, Qt 6, Flatpak portalı `org.freedesktop.appearance.color-scheme`), zamanlanmış geçiş ve uygulama başına zorlama.
- [ ] E4.03 Yazı boyutu ve ekran ölçeği ayarı (`fractional-scale` ile kabuk + GTK/Qt uygulamaları birlikte).
- [ ] E4.04 Değişken yenileme hızı (destekleyen panellerde 60/90/120 Hz + VRR/LTPO: `K4.10`), pil kipinde 60 Hz.
- [ ] E4.05 Her zaman açık ekran (AOD) — yalnızca OLED panellerde (`CK1.05`), piksel yanması koruma kaydırması ve saatlik pil etkisi ölçülerek.
- [ ] E4.06 Duvar kâğıdı seçimi, özgür Pardus doğa/mimari duvar kâğıtları, kilit ekranı duvar kâğıdı ve dinamik tema rengi (`GL4.07`).
- [ ] E4.07 Tek elle kullanım kipi: alt çubuktan aşağı kaydırınca görünümü %40 aşağı indirme ve otomatik geri dönüş (`K5.03` dokunma ergonomisiyle).
- [ ] E4.08 Ses ve titreşim profilleri (normal / titreşim / sessiz), özgün özgür zil ve bildirim sesleri (Türk müzik ezgileri dahil).

### E5. Güvenlik ve gizlilik derinleştirme (G)
- [ ] E5.01 Gizlilik paneli (`SY5.09`): hangi uygulama ne zaman ve ne kadar süre kamera/mikrofon/konum/pano kullandı; durum çubuğunda canlı yeşil/turuncu nokta göstergesi (`G1.04`).
- [ ] E5.02 Wi-Fi MAC rastgeleleştirme (ağ başına kalıcı veya oturumluk), Bluetooth görünürlüğü zaman aşımı ve BLE RPA (`G1.10`).
- [ ] E5.03 VPN: WireGuard ve OpenVPN (`NetworkManager`), her zaman açık VPN, kesinti anahtarı (kill-switch) ve ayrık tünelleme (`G1.10`).
- [ ] E5.04 Şifreli DNS (DNS-over-TLS / DNS-over-HTTPS, `systemd-resolved`) ve isteğe bağlı yerel reklam/izleyici engelleme listesi.
- [ ] E5.05 Uygulama başına ağ güvenlik duvarı (`nftables` + cgroupv2; Wi-Fi / mobil veri / arka plan ayrı izin: `GL8.04`) — araştırma ve uygulama.
- [ ] E5.06 Dosya düzeyinde şifreleme (`fscrypt` v2, `MÇ1.19`) ile **BFU/AFU ayrımı:** yeniden başlatma sonrası kilitliyken bile alarm, gelen arama ve AFAD uyarısı çalışır, ama kişisel veriler şifreli kalır (`DR5.10`) — araştırma ve geçiş.
- [ ] E5.07 Kilitliyken USB'de yalnızca şarj (`USBGuard` / `udev` + `GL8.03`): kilitliyken MTP, USB ağı ve yeni USB aygıtları kapalı; kilit açılınca onaylı geçiş (`G1.05`, `SY4.23`).
- [ ] E5.08 Güvenli silme ve fabrika ayarı (LUKS2/`fscrypt` anahtar yuvalarını kriptografik olarak yok etme + depolama trim).
- [ ] E5.09 Ekran görüntüsü, son uygulamalar kartı ve ekran paylaşımında hassas yüzeylerin (parola alanları, gizli sekmeler) maskelenmesi (`K4.12`).
- [ ] E5.10 Tedarik zinciri güvenliği: yeniden üretilebilir derleme raporları (`Ç1.04`), SLSA kanıtı (`Ç1.11`), imzalı commit'ler, SPDX SBOM (`Y1.16`).

### E6. Pardus ekosistemiyle bütünleşme (MS, U)
- [ ] E6.01 **Telefon ↔ Pardus masaüstü:** KDE Connect / GSConnect uyumlu servis: bildirim eşitleme,
  dosya gönderme, pano paylaşımı, telefondan SMS yazma, pil durumu, uzaktan kumanda (`SY8.03`, süreklilik uzantısı: `E23.04`).
- [ ] E6.02 Pardus ve ETAP uygulama kataloğu mobil uyumluluk taraması: tüm mevcut Pardus uygulamalarının 360 px / Wayland / dokunma uyumluluk matrisi ve takip listesi (uyarlama işi: `U1.07`).
- [ ] E6.03 Pardus deposu ile ortak paket bakımı: mobil düzeltmelerin Pardus'a geri gönderilmesi (`E20.03`).
- [ ] E6.04 ETAP (akıllı tahta) ile ortak bileşenler: kabuğun tahta kipi, sınıf yönetimi ve MEB uyumu (`T1.11`).

### E7. Masaüstü kipi ve çok ekran (K4)
- [ ] E7.01 Harici ekran (USB-C DisplayPort Alt Mode) takılınca masaüstü kipi: görev çubuğu (`SY4.17`),
  yeniden boyutlandırılabilir ve kenara yaslanan pencereler, bağımsız DPI ölçeği, klavye ve fare (telefon dokunmatik yüzey olarak kullanılabilir — yakınsama; `K4.07`).
- [ ] E7.02 Tablette ve tahtada çoklu pencere kipi: bölünmüş ekran, uygulama çiftleri, yüzen pencere ve sürükle-bırak dosya aktarımı (`K3.06`, `SY4.21`).

### E8. Android'den geçiş ve veri (U, MS)
- [ ] E8.01 **Geçiş yardımcısı (`SY6.11`):** Android telefondan kişiler (VCF), takvim (ICS), fotoğraf, müzik ve
  belgeler (MTP/USB veya yerel Wi-Fi `MS1.24`), SMS (XML/yedek dosyası) aktarımı; Türkçe adım adım sihirbaz.
- [ ] E8.02 Hoş Geldin'e "Eski telefonumdan aktar" adımı (`SY2.07`, `GL7.03`).
- [ ] E8.03 Bulut ve kendi sunucusu: Nextcloud, OwnCloud ve WebDAV/CalDAV/CardDAV (`MS1.15`), isteğe bağlı otomatik şifreli fotoğraf yedekleme.

### E9. Türkiye'ye özgü (U, MS)
- [ ] E9.01 Türkiye kamu hizmetleri PWA paketi (`U1.09` çalıştırıcısı üstünde): e-Devlet, MHRS, e-Nabız, EBA, e-Okul, UYAP, GİB/İVD, PTT için doğrulanmış, yalıtılmış mobil web uygulaması kısayolları (KADES gibi yerel uygulama gerektiren servisler için dürüst durum notu).
- [ ] E9.02 T.C. kimlik kartı NFC okuma (`PACE`/`BAC`) ve e-imza (akıllı kart / PKCS#11) desteği — araştırma (yasal çerçeve ve açık sürücü durumu dahil; `E23.03`).
- [ ] E9.03 Türk operatörleri için doğrulanmış APN, MMS, IPv6/464XLAT ve IMS/VoLTE ayarları (Turkcell, Vodafone, Türk Telekom; `MS1.03`, `MS1.18`, `DR5.13`).
- [ ] E9.04 Resmî tatiller, akademik/MEB takvimi, isteğe bağlı namaz vakitleri ve Türkçe takvim abonelikleri.
- [ ] E9.05 Türkçe erişilebilirlik sesi: temel `espeak-ng` + çevrimdışı nöral Türkçe TTS (`E22.03`), Türkçe Braille tablosu.
- [ ] E9.06 Kayıtlı IMEI (BTK) gerekliliği, e-Devlet IMEI sorgulama kısayolu ve yurt dışından getirilen cihazlar için kullanıcı bilgisi (`Y1.19`).
- [ ] E9.07 Wi-Fi düzenleme alanı `TR` (`wireless-regdb`: Türkiye kanal ve TX güç sınırları, varsayılan etkin).

### E10. Eğitim ve kurumlar (T)
- [ ] E10.01 Çocuk profili (`MS1.25`, `SY5.13`): yaşa göre uygulama izinleri, günlük ekran süresi ve uyku sınırı, DNS/tarayıcı içerik süzgeci (ebeveyn PIN'i ile kilitli).
- [ ] E10.02 Kurumsal ve okul cihaz yönetimi (MDM protokolü): imzalı politika profilleri, QR ile sıfır-dokunuş kayıt (`T1.12`), uygulama izin listesi, uzaktan kilitleme/silme, uyumluluk raporları (`DR5.15`; okul ağı yerel dağıtımı: `T1.07`).
- [ ] E10.03 Sınav kipi (`T1.06`) ve sınıf kipi (`T1.09`, `T1.13`): öğretmen ekranı yansıtma, öğrenci ekranını dondurma, kilitli sınav oturumu.
- [ ] E10.04 Kurumsal ağ ve güvenlik: kurumsal CA kök sertifikası (MEB Fatih dahil; belirgin sistem uyarısıyla), EAP-TLS kurumsal Wi-Fi ve VPN profilleri, İş profili (`MS1.25`).

### E11. Geliştirici deneyimi (D, Ç)
- [ ] E11.01 **Pardus Mobil SDK:** uygulama şablonları (C++/Qt 6 Widgets, GTK4/libadwaita, Rust), mobil
  uyumluluk kontrol listesi, insan arayüzü kılavuzu (HIG), simge/tema belirteçleri ve Flatpak manifesti rehberi.
- [ ] E11.02 **Öykünücü (`pardusm-oykunucu`):** QEMU imajımız tek komutla geliştiricinin
  bilgisayarında (Linux/Windows/macOS) telefon/tablet/akıllı tahta boyutlarında, donanım benzetimiyle (`E24.03`) açılır (`SY8.04`).
- [ ] E11.03 Telefonla geliştirme aracı (`pardusm-cli`, `SY8.05`): USB ağı üzerinden uygulama yükleme, canlı günlük
  okuma, ekran görüntüsü/videosu alma, kabuk komutları ve tanı paketi çekme.
- [ ] **E11.04 (K)** Kabuk uzantı/eklenti politikası kararı: (a) güvenlik ve kararlılık için üçüncü taraf kabuk eklentisi yok (önerilen), ya da (b) ayrı süreçli ve imzalı bileşen/eklenti arayüzü.
- [ ] E11.05 Uygulama yazarlarına "Pardus Mobil uyumlu" rozeti ve otomatik CI uyumluluk testi (360 px genişlik, dokunma hedefi, portal izinleri, karanlık tema; `DR5.3`).

### E12. Kalite, sürüm ve destek (Q, Ç)
- [ ] E12.01 Sürüm politikası: kararlı sürüm başına destek süresi (ör. 24 ay güvenlik yaması); cihaz başına açık destek bitiş tarihi (EOL) ve uyarı (`Y1.21`).
- [ ] E12.02 Güncelleme sırasında güç kesilmesi testi (yüzlerce rastgele kesinti; %100 açılış kanıtı, `DR2`, `Q1.05`).
- [ ] E12.03 Uzun süre testi: 7 gün kesintisiz karma kullanım (bellek sızıntısı, bekleme pili, modem/Wi-Fi kopma toparlanması).
- [ ] E12.04 Çökme raporlama: yerel `systemd-coredump` + `pstore`/`ramoops` (`MÇ1.17`) + yalnızca kullanıcının inceleyip onayladığı, kişisel veri ayıklanmış rapor dışa aktarımı.
- [ ] E12.05 Tanı paketi: Merkez'den tek dokunuşla günlük, çekirdek ve donanım raporu (IMEI/MAC/IP/telefon numarası otomatik maskelenmiş; `GL8.01`).
- [ ] E12.06 Hata takip ve özellik isteği süreci (Türkçe ve İngilizce GitHub sorun şablonları, öncelik etiketleri, ilk yanıt hedefi).
- [ ] E12.07 Başarım panosu: `DR2` ölçütlerinin (açılış, bellek, pil, dokunma gecikmesi, kare hızı) her sürümde otomatik ölçülüp herkese açık yayımlanması (`Q1.04`).

### E13. Donanım programı (A, Q)
- [ ] E13.01 "Pardus Mobil uyumlu" ana hat cihaz sertifikası: `CIHAZLAR.md` test süreci + cihaz laboratuvarı (`Q1.02`) sonucu + açık rapor.
- [ ] E13.02 Önerilen ana hat cihaz listesi (Türkiye ikinci el bulunabilirliği, yaklaşık fiyat aralığı, önyükleyici kilit açma kolaylığı ve ana hat olgunluğuyla; `A3.09`).
- [ ] E13.03 Yerli / bölgesel donanım üreticisi ile işbirliği (uzun vade): kilidi açık, ana hat çekirdek destekli telefon/tablet/tahta — araştırma.
- [ ] E13.04 Bağış/ödünç ana hat cihaz havuzu (geliştiriciler ve çekirdek/DT bakımcıları için şeffaf envanterle).

### E14. Sürdürülebilirlik ve topluluk (Y, D)
- [ ] E14.01 Finansman ve destek seçenekleri: TÜBİTAK/kamu Ar-Ge destekleri, üniversite bitirme/tez projeleri, şeffaf topluluk bağışları — araştırma.
- [ ] E14.02 Çeviri platformu (Weblate) ve gönüllü çevirmen kılavuzu (`K5.04` ile otomatik eşitleme).
- [ ] E14.03 Katkı merdiveni: "ilk katkı" etiketli görevler, geliştirici eşleştirme, cihaz bakımcılığı süreci.
- [ ] E14.04 Etkinlikler: üniversite özgür yazılım atölyeleri, öğrenci yarışmaları, "bir günde port" günleri.
- [ ] E14.05 Yıllık şeffaflık raporu: tamamlanan hedefler, gecikenler, güvenlik olayları/CVE yanıt süreleri ve mali özet.

### E15. Kurulum ve bilgisayarla bağlantı (U, Ç)
- [ ] E15.01 **Windows kurulum programı (`Pardus Mobil Kurucu`, `pardusm-kur` ortak Rust çekirdeği üstünde; `DR5.14`):** fastboot/WinUSB sürücü yardımcısı, model tanıma,
  imaj indirme ve SHA256/imza denetimi, pil ve önyükleyici kilidi ön denetimi, onaylı yazma (`flash-phone.sh`'nin 18 güvenlik denetimini taşır; `SY8.01`).
- [ ] E15.02 **Tarayıcıdan kurulum (WebUSB fastboot, `SY8.02`):** kurulum gerektirmeden telefonu doğrudan tarayıcıdan yazar; yalnızca imzalı resmî imajlar ve açık adım onaylarıyla.
- [ ] E15.03 Pardus/Linux grafik kurulum aracı ve macOS için `pardusm-kur` paketi (tek ortak çekirdek: `S3.03`, `DR5.14`; `amd64`/U-Boot USB/SD yazma dahil).
- [ ] E15.04 **MTP ve PTP:** telefon USB ile bilgisayara bağlanınca dosyalar görünür (`umtp-responder`; USB
  ağıyla birlikte bileşik aygıt `GL8.03`); kilitliyken kapalı (`E5.07`), kilit açılınca kip seçiciyle (`SY4.23`).
- [ ] E15.05 USB OTG: harici bellek (exFAT/ext4/FAT32), klavye, fare, USB-C DAC kulaklık, Ethernet adaptörü; SD kart (biçimlendirme, şifreleme seçeneği, güvenli çıkarma).
- [ ] E15.06 Fabrika imajına dönüş: Android'e güvenli geri dönme rehberi ve `pardusm-kur` yedek geri yükleme (`DR5.14`).

### E16. Sistem bütünlüğü ve ortak arayüzler (MS, K)
- [ ] E16.01 **Paylaş menüsü (`SY4.13`):** portal tabanlı (`xdg-desktop-portal`), uygulamalar arası metin/dosya/bağlantı paylaşımı, hızlı paylaşım (`MS1.24`) ve EXIF temizleme seçeneği (`E21.04`).
- [ ] E16.02 Mobil uyumlu dosya ve fotoğraf seçici (portal arka ucu) ve kapsamlı tekil erişim (`G1.09`).
- [ ] E16.03 Varsayılan uygulamalar (tarayıcı, e-posta, telefon, SMS, harita, parola yöneticisi) ve bağlantı/MIME işleyicileri (`MS1.23`).
- [ ] E16.04 Pano yöneticisi: kilitliyken kapalı, parola/hassas içerik için 60 sn otomatik temizleme, isteğe bağlı kısa geçmiş ve masaüstü paylaşımı (`E6.01`).
- [ ] E16.05 Yazdırma (CUPS, IPP Everywhere / AirPrint uyumlu sürücüsüz ağ yazıcıları ve PDF'e yazdır).
- [ ] E16.06 Ekran kaydı (sesli/sessiz, dokunma göstergeli) ve ekran paylaşımı (PipeWire screencast portalı); kablosuz ekran (Miracast/WebRTC) araştırması.
- [ ] E16.07 Medya denetimleri (MPRIS): kilit ekranında (`GL1.02`) ve bildirim çekmecesinde albüm kapaklı müzik/video denetimi + ses çıkışı seçici (`SY4.19`).
- [ ] E16.08 Donanımla video çözme ve kodlama (`V4L2` stateful/stateless, `venus`/`iris`, `CK1.14`, `MÇ1.18`) ve tarayıcı/video oynatıcılarda etkinleştirme; pil etkisi ölçülür (`DR5.12`).
- [ ] E16.09 Uygulama başına **pil, mobil/Wi-Fi veri ve depolama kullanımı** (cgroupv2 + ağ muhasebesi) — Merkez/Ayarlar'da grafiklerle (`SY5.06`–`SY5.08`, `GL7.02`).
- [ ] E16.10 Depolama yönetimi: kategori dökümü, güvenli önbellek temizleme, büyük/yinelenen dosya bulucu, Çöp Kutusu (`MS1.22`), düşük alan (< %10) proaktif uyarısı.

### E17. Güç ve pil sağlığı (MÇ, MS)
- [ ] E17.01 Şarj sınırı (%80 / %85 / %90 seçilebilir, `CK1.10`) ve gece akıllı şarj (alarm saatine kadar yavaş tamamlama), pil sağlığı raporu (döngü sayısı, tasarım vs güncel kapasite, sıcaklık geçmişi).
- [ ] E17.02 Hızlı şarj (USB-PD / QC) cihaz desteğine göre; şarj sırasında termal koruma (`S1.15`) ve isteğe bağlı "yavaş şarj" anahtarı.
- [ ] E17.03 Pil tasarrufu ve süper tasarruf kipleri: arka plan kısıtı (`S1.14`), 60 Hz, düşük CPU sınırı, karanlık tema, otomatik yüzde eşiği (%20).
- [ ] E17.04 Uyanık tutan süreçlerin görünürlüğü (`systemd` inhibitörleri + `wakeup_sources` özeti: `MÇ1.17`) ve aşırı pil tüketen uygulama uyarısı.

### E18. Acil durum ve güvenlik özellikleri (MS, K)
- [ ] E18.01 **Acil SOS:** güç düğmesine 5 kez hızlı basınca (geri sayım + isteğe bağlı yüksek siren) 112 araması ve seçilen acil kişilere konumlu SMS (`SY4.09`, `E1.08`).
- [ ] E18.02 Kilitliyken kapatma ve yeniden başlatmayı PIN'e bağlama seçeneği (hırsızlıkta cihazın şebekeden kesilmesini zorlaştırır; `K2.15`).
- [ ] E18.03 Parmak izi (ana hat `fprintd` + `libfprint` özgür sürücüsü olan cihazlarda) ile kilit açma, `polkit` ve parola yöneticisi onayı (yeniden başlatma sonrası ilk açılışta her zaman PIN zorunlu; sürücüsü olmayan cihazlarda dürüstçe desteksiz belgelenir).
- [ ] E18.04 Unutulan PIN politikası: güçlü şifreleme gereği veri korunarak arka kapı kurtarma yok; dürüst belge, kurulumda uyarı ve kurtarmadan fabrika ayarı yolu.
- [ ] E18.05 Misafir kullanıcı (`MS1.25`): telefonu geçici olarak başkasına verirken ayrı yalıtılmış oturum ve tek dokunuşla sıfırlama.

### E19. Uygulama alanları (U)
- [ ] E19.01 Çevrimdışı harita ve sesli yol tarifi (OpenStreetMap / Organic Maps veya GNOME Haritalar vektör harita; çevrimdışı Türkçe sesli yönlendirme `E22.03`).
- [ ] E19.02 Adım sayar ve kişisel sağlık verisi (ivmeölçer donanım adım sayacı, tamamen yerel şifreli saklama, bulut yok) — araştırma.
- [ ] E19.03 Akıllı saat ve bileklik eşlemesi (Gadgetbridge benzeri açık BLE köprüsü: bildirim, saat eşitleme, adım/nabız) — araştırma.
- [ ] E19.04 Oyun kumandaları (USB/BT HID) ve oyunlar (Flatpak); dokunma/GPU başarım profili ve rahatsız etme otomasyonu.
- [ ] E19.05 Temassız ödeme (NFC HCE / banka) yok: yalnızca Google/banka kapalı sertifikasyonuyla mümkün; dürüst not ve kullanıcı beklenti yönetimi.
- [ ] E19.06 DRM'li yayın hizmetleri (Widevine L1) yok ya da sınırlı (tarayıcıda L3/SD): dürüst not ve özgür/web seçenekleri.

### E20. Yukarı akışa katkı (Y, A)
- [ ] E20.01 Aygıt ağacı (`.dts`), `ALSA UCM2`, `libcamera` SoftISP, `Mesa` ve sürücü düzeltmelerinin ana hat Linux'a, postmarketOS'a, Mobian'a ve `sdm845-mainline`'a gönderilmesi (`A3.08`).
- [ ] E20.02 Kabuk ve compositor düzeltmelerinin `wlroots`, `layer-shell-qt`, `Qt Wayland` ve `squeekboard`'a gönderilmesi.
- [ ] E20.03 Debian ve Pardus paket düzeltmelerinin yukarı akışa gönderilmesi (mobil uyum ve `arm64` yamaları: `E6.03`).
- [-] E20.04 Halium/`libhybris` yamalarının yukarı akışa gönderilmesi — kapsam dışı (karar `H1.04`).

### E21. Kamera, görüntü işleme ve gelişmiş ses boru hattı (MS, U, MÇ)
- [ ] E21.01 Kamera 3A ve ISP boru hattı: otomatik pozlama, beyaz dengesi, dokunarak odaklama ve pozlama kilidi (ana hat `libcamera` `SoftISP` + GPU debayering, `CK1.08`, `A3.04`).
- [ ] E21.02 Hesaplamalı fotoğrafçılık: seri çekim, çok kareli HDR/gece kipi, panorama ve düşük gecikmeli deklanşör (GPU/OpenCL/Vulkan — araştırma).
- [ ] E21.03 Donanım hızlandırmalı video kaydı: H.264/HEVC kodlama (`E16.08`), ses-görüntü eşzamanlama, duraklat/devam ve elektronik görüntü sabitleme (EIS).
- [ ] E21.04 Fotoğraf gizliliği ve tarama: paylaşımda EXIF/GPS konum üstverisini varsayılan silme seçeneği (`E16.01`) ve belge/QR/barkod tarayıcı (`U1.14`).
- [ ] E21.05 Gelişmiş ses kodekleri ve erişilebilir ses: Bluetooth AAC/aptX/LDAC/LE Audio (LC3), HFP geniş bant (mSBC), USB-C DAC (UAC2), mono ses ve sol/sağ kanal dengesi (`DR5.12`).

### E22. İleri düzey giriş ve Türkçe dil teknolojileri (K, U)
- [ ] E22.01 Gelişmiş dokunmatik klavye: kaydırarak yazma (swipe/glide), Türkçe otomatik diyakritik düzeltme (`turkce` → `Türkçe`), bağlama duyarlı klavye (URL/e-posta/sayı/PIN), klavye üstü pano ve parola otomatik doldurma şeridi (`MS1.20`).
- [ ] E22.02 Şifreli yerel kişisel sözlük (öğrenilen sözcükler cihazda kalır, tek tıkla silinebilir) ve hızlı dil geçişi (TR/EN/diğer).
- [ ] E22.03 Çevrimdışı nöral Türkçe metinden sese (TTS — açık Piper/ONNX modeli, ARM64'te gerçek zamanlı; ekran okuyucu `E9.05` ve yol tarifi `E19.01` için).
- [ ] E22.04 Çevrimdışı Türkçe canlı altyazı (erişilebilirlik: sistem sesini anlık metne dökme; küçük açık modelle başarım ve pil ölçümü — araştırma).
- [ ] E22.05 Türkiye yerel biçim uyumu: `+90`/`05xx`/`5xx` telefon numarası normalleştirme ve kişi eşleştirme (`MS1.01`), Türkçe alfabetik sıralama (`Ç, Ğ, İ, Ö, Ş, Ü`), tarih/saat/ondalık biçimleri.

### E23. Bağlanabilirlik, yakınlık ve süreklilik (MS, K, U)
- [ ] E23.01 İleri Wi-Fi: Wi-Fi 6/6E, WPA3-SAE/OWE, Passpoint (Hotspot 2.0), SSID başına HTTP/SOCKS/PAC vekil sunucu ve QR ile Wi-Fi paylaşımı/katılma (`SY5.01`).
- [ ] E23.02 İnternet paylaşımı: USB tethering (RNDIS/NCM), Bluetooth PAN paylaşımı ve güvenli Wi-Fi sıcak noktası (WPA3, bağlı cihaz listesi, veri/süre kotası).
- [ ] E23.03 NFC tam yığını: NDEF etiket okuma/yazma, dokunarak Wi-Fi/BT eşleştirme ve T.C. kimlik/akıllı kart altyapısı (`E9.02`; ödeme kapsam dışı: `E19.05`).
- [ ] E23.04 Masaüstü sürekliliği (`E6.01` üstüne): Pardus bilgisayardan gelen arama bildirimi/yanıtlama, paylaşılan pano geçmişi, telefonu USB/ağ web kamerası ve mikrofon olarak kullanma (PipeWire/UVC gadget) — araştırma.
- [ ] E23.05 Araç içi güvenli sürüş kipi: büyük dokunma hedefleri, sesli mesaj okuma (`E22.03`), navigasyon + arama + müzik hızlı erişimi, bildirim süzgeci.

### E24. Geliştirici platformu, kararlı ABI ve teşhis araçları (Ç, K, D)
- [ ] E24.01 Kararlı platform API/ABI sözleşmesi: ana sürüm serisi boyunca Qt/GTK/Portal/D-Bus arayüzlerinin kırılmaması (`Ç1.10`, `Y1.25`).
- [ ] E24.02 Cihaz içi geliştirici ve tanı araçları: canlı `journalctl` süzgeci, Wayland/D-Bus izleyici, CPU/RAM/pil/uyanma profili, FPS ve dokunma noktası HUD'ı (`K6.05`, `SY4.25`).
- [ ] E24.03 **Öykünücü donanım benzetimi (`E11.02`):** QEMU/öykünücüde sahte modem (gelen arama, SMS, AFAD hücre yayını enjeksiyonu), GPS rota simülasyonu, pil/şarj/sıcaklık/sensör (döndürme, yakınlık) ve çentik benzetimi — CI ve geliştiriciler için.
- [ ] E24.04 Güvenli geliştirici kilidi: USB üzerinden yalnızca açık anahtarlı SSH, tek oturumluk yetki onayı, geliştirici seçenekleri varsayılan kapalı (`SY5.14`).

### E25. İleri düzey açılış zinciri, dosya sistemi, tedarik zinciri ve gözlemlenebilirlik (S, G, Ç, Q)
- [ ] E25.01 **UKI (`systemd-stub`/`systemd-ukify`) + Measured Boot + TPM 2.0:** tek imzalı birleşik çekirdek imajı, PCR ölçümlü açılış ve `TPM 2.0` bağlı `LUKS2` / `systemd-creds` donanım sırları (`x86_64` hemen; ARM64 `fTPM`/`OP-TEE` araştırması).
- [ ] E25.02 **Salt okunur imaj formatı kıyaslaması:** `EROFS` / `squashfs` + `composefs` vs `ext4` + `dm-verity` (`S1.04`): imaj boyutu, rastgele okuma gecikmesi, açılış süresi ve RAM önbellek etkisi (`DR2`).
- [ ] E25.03 **Tedarik zinciri imzalama ve doğrulama hattı:** `cosign`/`sigstore` veya çevrimdışı `minisign` imza + `in-toto` derleme kanıtı (`SLSA`) + `diffoscope` tekrarlanabilirlik fark raporu (`E5.10`, `Ç1.04`, `Ç1.11`).
- [ ] E25.04 **`eBPF` tabanlı düşük ek yüklü gözlemlenebilirlik:** isteğe bağlı geliştirici profilinde `bpftool` ile uyandırma, güç, dosya G/Ç, ağ ve syscall anomalisi izleme (`E24.02`).
- [ ] E25.05 **Zorunlu erişim denetimi (MAC) karar notu:** `AppArmor` + `Landlock` + `seccomp` vs `SELinux` — Pardus 25 / Debian 13 uyumu, politika bakım yükü ve mobil kapsayıcı izolasyonu karşılaştırması.
- [ ] E25.06 **`systemd-homed` / taşınabilir şifreli kullanıcı profili araştırması:** imzalı/şifreli kullanıcı ev dizininin cihazlar arası taşınabilirliği ve `MS1.25` çoklu profille ilişkisi.
- [ ] E25.07 **İsteğe bağlı köksüz (rootless) `XWayland` uyumluluk katmanı:** eski X11 Linux uygulamaları için yalnızca talep üzerine açılan yalıtılmış `XWayland` (`Flatpak` dahil); ayrıca yerel X11 masaüstü kullanmama kararının kaydı.
- [ ] E25.08 **Alt seviye donanım kurtarma ve flashlamadan çekirdek sınama:** geliştirici kipinde **`kexec`** ile mevcut sistemden test çekirdeği/initrd yükleme (üretim imajında kapalı, `lockdown`) + **EDL (Qualcomm 9008)**, **DFU**, **Maskrom (Rockchip)** ve **UUU (NXP)** kurtarma rehberleri (`S3.03`, `A3.01`).
- [ ] E25.09 **Kare-süresi ve güç profili izleme hattı:** `Perfetto` / `ftrace` iz yakalama, compositor kare-bütçesi profillemesi ve CI regresyon grafikleri (`DR2`, `K4.08`).

### E26. Modern bağlantı, içerik standartları ve isteğe bağlı yerel YZ (MS, U, E)
- [ ] E26.01 **UWB (Ultra Wideband) araştırması:** çekirdek/sürücü durumu, hassas mesafe ölçümü ve güvenli yakın paylaşım olasılığı.
- [ ] E26.02 **Qi kablosuz şarj ve ters şarj:** çekirdek/PMIC desteği, termal sınırlar ve `%80` şarj limiti (`E17.01`) uyumu.
- [ ] E26.03 **USB4 / Thunderbolt / DisplayPort Alt Mode:** `amd64` 2'si-1 arada ve üst sınıf tablet/telefonlarda tek kablo güç + ekran + ağ (`E7.01`, `CK1.17`).
- [ ] E26.04 **Bulutsuz eşitleme ve mesh VPN:** **Syncthing** (cihazlar arası şifreli fotoğraf/belge eşitleme) ve isteğe bağlı **Headscale/Tailscale** uyumlu mesh VPN (`E5.03` WireGuard üstünde).
- [ ] E26.05 **İçerik ve iletişim standartları:** açık **IMAP/SMTP/JMAP** e-posta doğrulaması, **podcast** oynatıcı ve **EPUB/PDF** e-kitap okuyucu (`SY6` uygulamaları).
- [ ] E26.06 **İsteğe bağlı cihaz-içi (yerel) yapay zekâ araştırması:** NPU / Vulkan compute hızlandırma (`llama.cpp` vb.), tamamen çevrimdışı Türkçe metin özetleme/arama/sesli not transkripsiyonu (**varsayılan kapalı**, telemetrisiz, `opt-in`; ayrıntılı modül: `E31`).

### E27. Kamu, kurumsal ve yüksek güvence kipi (G, S, MS, Y)
Ayrıntı: `DR5.18`. Bakanlıklar, belediyeler, Ar-Ge kuruluşları ve yüksek güvenlik gereksinimli kurumlar için standart Pardus Mobil çekirdeği üstünde tek politikayla etkinleştirilebilen sertleştirme katmanı.
- [ ] E27.01 **Yüksek Güvence Sertleştirme Profili (`pardusm-profil-kamu`):** MDM veya kurulumla açılan tek profil: kablosuz radyo kesme matrisi, Bluetooth/NFC/Wi-Fi Direct varsayılan kapalı, tarayıcıda JIT kapalı (`W^X`), zorunlu Always-On WireGuard/IPsec VPN, zorunlu DNS-over-TLS, yalnızca imzalı kurum mağazası ve sıkı `USBGuard` beyaz listesi (`SY5.21`).
- [ ] E27.02 **Mevzuat ve Standart İzlenebilirlik Matrisi (`docs/UYUM-MATRISI.md`):** Sistem gereksinimlerinin **TSE / Common Criteria (MDFPP — Mobile Device Fundamentals Protection Profile)**, **ISO/IEC 27001**, **CB DDO Bilgi ve İletişim Güvenliği Rehberi (BİGR)** ve **AB Cyber Resilience Act (CRA)** maddeleriyle birebir eşleştirilmesi.
- [ ] E27.03 **Uzaktan Cihaz Tasdiki (Remote Attestation — DICE / TPM 2.0 / Measured Boot):** Kurumsal VPN, e-posta ve kamu servislerine erişim öncesi cihazın değiştirilmemiş, imzalı Pardus Mobil imajı ve etkin `dm-verity` çalıştırdığını kriptografik olarak kanıtlama (`E25.01` üstüne, `SY5.21`).
- [ ] E27.04 **Kriptografik Çeviklik ve Kuantum Sonrası Hazırlık (PQC):** OTA imzalarında hibrit Ed25519 + ML-DSA (Dilithium), TLS 1.3 ve VPN anahtar değişiminde hibrit X25519 + ML-KEM-768 (Kyber) desteği (`OpenSSL 3.5+` / `liboqs` takibi) — uzun ömürlü veriler için "şimdi topla, sonra çöz" (HNDL) koruması.
- [ ] E27.05 **Hava Boşluklu (Air-Gapped) Kurum ve Saha Dağıtım Hattı:** İnternetsiz kurum ağlarında çevrimdışı imaj üretimi, yerel HSM/YubiKey imzalı depo aynası, fiziksel medyadan delta OTA (`S2.10`) ve çevrimdışı SPDX SBOM/denetim raporu paketi.
- [ ] E27.06 **Akıllı Kart / e-İmza / Donanım Kimlik Entegrasyonu:** `pcscd` / OpenSC / PKCS#11 üzerinden USB-C veya NFC akıllı kart (T.C. e-İmza, TÜBİTAK AKİS, YubiKey PIV) ile oturum/VPN (EAP-TLS/IKEv2)/SSH kimlik doğrulaması ve PDF belge imzalama (`E9.02` ile bütünleşik).
- [ ] E27.07 **Saha Görev Terminali ve Kiosk Profili:** Enerji, sağlık, belediye ve afet saha ekipleri için tek amaçlı görev kipi: harita + bas-konuş (PTT) + form/kamera + çevrimdışı eşitleme + yüksek güneş parlaklığı ve eldiven dokunmatik duyarlılığı.
- [ ] E27.08 **Fiziksel Gizlilik ve Adli İz Azaltma Sertleştirmesi:** Bellek serbest bırakmada sıfırlama (`init_on_free=1`), kapanışta hassas RAM/takas temizliği, donanım/yazılım kamera-mikrofon-modem kesme göstergesi, zorlama/panik sıfırlama tetikleyicisi (`G1.11`) ve değiştirilebilir ağ kimlikleri.

### E28. Uygulama ekosistemi, çapraz çerçeveler ve geliştirici ekonomisi (U, MS, D, Ç)
- [ ] E28.01 **Çoklu UI Çerçevesi Mobil Rehberi (Qt 6, GTK4, Flutter Linux-Wayland, Slint, PWA):** Yerel C++/Qt 6 ve Rust/GTK4 yanında Türkiye'deki mobil geliştiricilerin hızla uygulama taşıyabilmesi için **Flutter Linux (Wayland/arm64 + dokunmatik klavye ve portal yamaları)** ve **Slint** şablonları ve CI uyumluluk denetimi.
- [ ] E28.02 **Birleşik Platform İzin ve Yaşam Döngüsü SDK'sı (`libpardusm-uygulama`):** Uygulamaların çentik/güvenli alan (`K3.09`), ekran yönü, tema belirteçleri, dokunsal geri bildirim (`feedbackd`), arka plan dondurma sinyali (`K3.08`), bildirim kanalları ve UnifiedPush aboneliğini tek kararlı C/C++/Rust/Python arayüzünden kullanması.
- [ ] E28.03 **Yalıtılmış Android Uyumluluk Politikası ve Güvenlik Sınırları (`U1.08` derinleştirme):** İsteğe bağlı Waydroid kapsayıcısında ayrı ağ ad alanı (`nftables`), seçici dosya köprüsü (tüm `/home` erişimi kapalı), isteğe bağlı açık konum/microG değerlendirmesi, tek dokunuşla dondurma/kapatma ve RAM/pil bütçesi sınırı (`SY5.20`).
- [ ] E28.04 **Kamu ve Kurum Servisleri Göç Programı (PWA → Yerel Uygulama):** Bakanlık, belediye ve üniversite web servislerinin yalıtılmış PWA (`E9.01`), UnifiedPush (`E2.01`), akıllı kart/e-İmza (`E27.06`) ve kamera/QR portallarıyla sorunsuz çalışması için kurum entegrasyon kiti ve örnek referans uygulamaları.
- [ ] E28.05 **Geliştirici Portalı, Otomatik Kabul Hattı ve Akademik İnkübasyon:** Flatpak gönderiminde otomatik statik tarama (lisans, SBOM, 360 px mobil uyum, 0 izleyici), TEKNOFEST / TÜBİTAK 2209-A/B öğrenci proje şablonları ve şeffaf güvenlik açığı ödül (bug bounty) çerçevesi.
- [ ] E28.06 **Çoklu Ortam ve Grafik Hızlandırma Ekosistemi:** Vulkan 1.3 (`turnip`/`panthor`), Mesa `zink`, oyun/grafik başarım profili (GameMode eşdeğeri), donanım video kod çözme doğrulaması (`E16.08`) ve açık kaynak oyun/eğitim uygulamaları uyumluluk listesi.

### E29. Afet haberleşmesi, acil dayanıklılık ve şebekesiz iletişim (MS, MÇ, E1)
Ayrıntı: `DR5.19`. Türkiye'nin deprem ve afet gerçeklerine göre baz istasyonu/elektrik kesintisinde dahi hayati iletişim sağlayan açık protokol katmanı.
- [ ] E29.01 **Şebekesiz Afet Haberleşme Kipi (Off-Grid Mesh):** GSM şebekesi çöktüğünde Wi-Fi Direct / BLE Mesh ve harici USB-C/BT **LoRa (Meshtastic / Reticulum)** köprüsü üzerinden çevrimdışı metin, GPS konumu ve SOS işareti (beacon) paylaşımı (`SY6.14`).
- [ ] E29.02 **Deprem ve Afet Modu (≥ 72 Saat Ultra Pil + Acil Araçlar):** Tek dokunuşla veya AFAD uyarısı sonrası açılan profil: gereksiz servisleri ve arka planı durdurma, OLED siyah-beyaz/düşük parlaklık, yüksek desibel SOS düdüğü, mors kodlu fener, çevrimdışı toplanma alanı haritası (`E19.01` OSM katmanı) ve tıbbi bilgi kartı (`K2.05`).
- [ ] E29.03 **Uydu Haberleşmesi ve 3GPP NTN (Non-Terrestrial Networks) Hazırlığı:** Yeni nesil ana hat modemlerde 3GPP Rel-17/18 uydu acil mesajlaşma arayüzlerinin `ModemManager` düzeyinde izlenmesi ve afet uygulamasına soyut arayüz hazırlanması.
- [ ] E29.04 **Kesintili / Zayıf Sinyal Saha İletişimi (DTN):** Zayıf veya aralıklı şebekede gecikme toleranslı mesaj kuyruklama, veri sıkıştırma ve kritik harita/belge çevrimdışı önbelleği.
- [ ] E29.05 **Şifreli Gerçek Zamanlı VoIP ve Kilit Ekranı Çağrı Bütünleşmesi:** Açık SIP / WebRTC (Matrix Element Call / Linphone uyumlu) için PipeWire WebRTC AEC/NS (`E1.09`) ve kilit ekranında yerel çağrı arayüzü bütünleşmesi (`MS1.01`).

### E30. Öz-iyileştirme, kriptografik denetim günlüğü ve filo sağlığı (S, MS, Q, Ç)
- [ ] E30.01 **Öz-İyileştiren (Self-Healing) Servis Gözetmeni:** Kritik servislerde (`ModemManager`, `PipeWire`, `NetworkManager`, `rmtfs`, kabuk alt süreçleri) `systemd` watchdog (`WatchdogSec=`), üstel geri çekilme, alt sistem kurtarma (`MÇ1.21`) ve kullanıcıya şeffaf kesinti bildirimi.
- [ ] E30.02 **Değiştirilemez Yerel Güvenlik Denetim Günlüğü (Tamper-Evident Audit):** `journald` Forward Secure Sealing (FSS) ile PIN başarısızlığı, USB bağlantısı, sertifika ekleme, yetki yükseltme ve OTA geçişlerinin kriptografik mühürlü kaydı (kurumsal DFIR için; `SY5.18`).
- [ ] E30.03 **Öngörücü Depolama ve Pil Sağlığı Koruması:** UFS/eMMC flaş aşınma yüzdesi (`mmc-utils` / `ufs-utils`) ve pil döngü/kapasite eğilimi takibi; donanım arızası öncesi proaktif yedekleme uyarısı (`SY5.07`–`SY5.08`).
- [ ] E30.04 **Kurumsal Filo Sağlık Paneli (Yalnızca MDM, Kendi Sunucusunda, Sıfır Kişisel Veri):** Yalnızca kurum/okul yöneticisinin kaydettiği cihazlarda kendi sunucusuna sürüm, güvenlik yama düzeyi, pil sağlığı, depolama doluluğu ve başarısız OTA sayısını anonim bildirme (bireysel cihazlarda kesinlikle kapalı).
- [ ] E30.05 **Yapılandırma Sapma (Drift) Koruması:** Salt okunur kök + bildirimli `/etc` katmanında kritik sistem/güvenlik ayarlarının açılışta bütünlük denetimi ve istenmeyen sapmalarda otomatik onarım.

### E31. Gizlilik öncelikli, isteğe bağlı cihaz-içi yapay zekâ katmanı (MS, U, MÇ)
Ayrıntı: `DR5.20`. Hiçbir veri buluta çıkmaz, varsayılan **kapalıdır (opt-in)** ve ağ erişimi olmadan cihaz içinde çalışır.
- [ ] E31.01 **Yalıtılmış Cihaz-İçi Çıkarım Servisi (`pardusm-yz-servisi`):** Paylaşımlı yerel motor (ONNX Runtime / `llama.cpp` CPU-Vulkan-NPU arka ucu); `PrivateNetwork=yes` (sıfır internet erişimi), `cgroupv2` RAM/CPU tavanı ve pil < %25 veya termal eşikte otomatik duraklatma (`SY5.22`).
- [ ] E31.02 **Açık Ağırlıklı Türkçe Dil ve Konuşma Model Paketleri:** Çevrimdışı Türkçe nöral TTS (`E22.03`), Türkçe konuşmadan yazıya (`E3.03`), canlı altyazı (`E22.04`), belge OCR (`U1.14`) ve isteğe bağlı hafif Türkçe metin özetleme/çeviri modelleri — SHA256 doğrulamalı, Pardus Mağaza'dan isteğe bağlı kurulum.
- [ ] E31.03 **Ana Hat NPU / DSP Hızlandırıcı Sürücü Takibi:** Qualcomm `fastrpc`/Hexagon, Rockchip `rknpu` (Teflon/Rocket) ve x86 `drm/accel` alt sistemlerinin yukarı akış Linux'ta izlenmesi ve `cihaz.yaml`'a (`yz_hizlandirici`) işlenmesi.
- [ ] E31.04 **YZ Şeffaflık, Lisans ve KVKK Sözleşmesi:** Her modelin açık lisansı, eğitim veri özet bilgisi, RAM/disk maliyeti ve tek dokunuşla tamamen kaldırma/devre dışı bırakma garantisi (`Y1.18`, `SY5.22`).

### E32. Stratejik yönetişim, pilot programları ve ölçekleme ekonomisi (Y, D, E14)
Ayrıntı: [`PROJE-TASLAGI.md`](PROJE-TASLAGI.md). Teknik yol haritasını kurumsal karar, finansman ve saha pilotlarına bağlayan program yönetimi iş kolu.
- [ ] E32.01 **Kurumsal Paydaş ve İşbirliği Protokolleri:** TÜBİTAK ULAKBİM (Pardus çekirdek hizalaması ve marka kararı `Y1.01`), MEB (ETAP ortak bileşen paylaşımı `T1.11`), Üniversiteler (BAP/tez/ayna ağı `Ç1.07`), Yerli Donanım Üreticileri (`E13.03`, `CK2`) ve Telekom Operatörleri (VoLTE/112 AML/AFAD test laboratuvarı).
- [ ] E32.02 **Aşamalı Ekip ve Yetkinlik Ölçekleme Planı:** Çekirdek tohum ekibinden (3–4 mühendis) kurumsal ürün ekibine (8–10) ve ulusal platform ekibine (15–18) geçişin rol tanımları (Çekirdek/BSP, Kabuk/Compositor, Güvenlik/OTA, Uygulama/UX, QA/Cihaz Lab) ve iş paketi (İP1–İP8) kırılımı.
- [ ] E32.03 **Üç Kulvarlı Saha Pilot Programı:** (1) Geliştirici & Akademik Pilot (50–100 cihaz, `sdm845`/`amd64`), (2) Kamu/Kurum Yüksek Güvence Pilotu (20–50 cihaz, MDM + `E27.01`), (3) Eğitim/Tablet Kiosk Pilotu (1–3 okul, `T` modülü); her kulvarda giriş/çıkış KPI'ları ve kamuya açık değerlendirme raporu.
- [ ] E32.04 **Toplam Sahip Olma Maliyeti (TCO) ve Dijital Egemenlik Ölçüm Modeli:** Lisans/bağımlılık tasarrufu, ana hat Linux LTS ile 5+ yıl donanım ömrü uzatma (e-atık azaltımı), veri egemenliği ve yerel Ar-Ge katma değer göstergeleri.
- [ ] E32.05 **1.0 Sürüm Yayın ve Yönetici Onay Kapısı (GA Launch Readiness Review):** Bağımsız güvenlik denetimi (`G1.07`), %100 GPL/SBOM tamlığı, 112/VoLTE/AFAD doğrulama raporu, cihaz laboratuvarı yeşil sonucu, marka/hukuk onayı ve 24+ ay destek SLA taahhüdü.

## GL. Yapılmış parçaların geliştirilmesi

Bugün çalışan (ya da yazılmış) her parça için sıradaki somut iyileştirmeler.

### GL1. Kilit ekranı (`--kilit`)
- [ ] GL1.01 İstemci tarafı `ext-session-lock-v1` geçişi (compositor `K4.05` hazır olunca; `phoc`'ta otomatik layer-shell geriye dönüşüyle).
- [ ] GL1.02 Bildirim özetleri (gizlilik ayarına göre: tam/yalnızca ad/kapalı) ve MPRIS medya denetimleri (`E16.07`).
- [ ] GL1.03 Kilit ekranından kamera ve el feneri kısayolu; acil arama düğmesi (`K2.05`) ve pil/şarj ayrıntısı (`SY3.09`).
- [ ] GL1.04 Yukarı kaydırarak tuş takımına geçiş (prototip hareketi) ve saat/tuş takımı yay geçişi; dokunmatik erişilebilirlik odak sırası.
- [ ] GL1.05 PIN uzunluğu bilinirse otomatik onay (isteğe bağlı), karıştırılmış tuş takımı seçeneği ve parmak izi doğrulama halkası (`E18.03`).
- [~] GL1.06 (`0.7.0`: `lock_state.cpp` ile kalıcı PIN beklemesi yazıldı; CI doğrulaması bekleniyor) Yanlış deneme bekleme süresinin yeniden başlatmalar arasında kalıcı olması (şifreli/korumalı sayaç, `MS1.13`).

### GL2. Durum çubuğu (`--panel`)
- [ ] GL2.01 Sinyal gücü (dBm/çubuk), ağ teknolojisi (5G/4G/VoLTE) ve operatör adı (`ModemManager`), Wi-Fi gücü, VPN, Bluetooth, rahatsız etme ve uçak kipi göstergeleri.
- [ ] GL2.02 D-Bus `PropertiesChanged` sinyallerine tam abonelik (süreli yoklama yerine; sıfır gereksiz uyanma, pil tasarrufu).
- [ ] GL2.03 Çentik/delik ve yuvarlak köşeye göre uyarlanır yerleşim (`CK1.05`), canlı gizlilik noktaları (`E5.01`) ve canlı etkinlik hapı (`K2.18`).
- [~] GL2.04 (`0dc33b6`, CI `49772287874` yeşil: panelden çekmece tetiklemesi eklendi; parmakla pürüzsüz sürükleme iyileştirilecek) Üst durum çubuğundan parmakla aşağı çekme hareketini bildirim çekmecesine (`K2.02`) pürüzsüz aktarma.

### GL3. Gezinme çubuğu (`--gezinme`)
- [ ] GL3.01 Hareket eşik geçişlerinde dokunsal geri bildirim (`feedbackd`, `CK1.16`).
- [ ] GL3.02 Tam ekran uygulamalarda (video/oyun) otomatik gizlenme ve yalnızca kenar kaydırmayla belirme; tek elle kipi için aşağı kaydırma (`E4.07`).
- [~] GL3.03 (`d1f3642`: sürükle-bırak → `--son` bağlantısı eklendi; `pardusm-hareket-v1` geçişi G3'te) Sürükle-bırak = son uygulamalar (`K3.01`), kenar geri hareketi (`K3.07`) ve `pardusm-hareket-v1` protokolüne geçiş (`K4.03`).
- [~] GL3.04 (CI 49611241143 kök neden bulundu: `phoc` 22 px şeritten yukarı çıkınca `wl_pointer.leave` yollayıp `mouseReleaseEvent`'i üstteki pencereye iletiyordu) Gezinme çubuğuna gerçek dokunmatik için yerel `QTouchEvent` ve fare/`phoc` için aktif sürüklemede üst kenar `leaveEvent` desteği eklendi; yeni QEMU çalışmasında doğrulanıyor.

### GL4. Ana ekran
- [ ] GL4.01 Bileşenler (widget): saat, hava durumu, takvim, müzik, hızlı not; uyarlanır ızgarada yeniden boyutlandırılabilir.
- [ ] GL4.02 Dokunmatik düzenleme kipi: sürükleyerek yeniden sıralama, üst üste sürükleyip klasör oluşturma, yaylı klasör açılışı ve uygulama gizleme (veri modeli: `K3.04`).
- [ ] GL4.03 Okunmamış bildirim sayısı rozetleri (`K2.01` sunucusundan canlı güncelleme).
- [ ] GL4.04 Uygulama kısayolları (uzun basınca `.desktop` eylemleri: "Yeni mesaj", "Son arama", "Uygulama bilgisi", "Kaldır").
- [ ] GL4.05 Kategorili arama sonuç görünümü: uygulamalar, kişiler, ayarlar, dosyalar, anlık hesap makinesi ve çevrimdışı sözlük (`K3.05`).
- [ ] GL4.06 Özgün vektör simge setinin genişletilmesi (Ayarlar, Mağaza, Yazılım, Terminal, Belge, Fotoğraf, E-posta, Kişiler, Notlar, Ses Kaydedici …).
- [ ] GL4.07 Dinamik tema motoru: açık/koyu, vurgu rengi, duvar kâğıdından otomatik renk paleti (`K6.04`, `E4.06`).
- [ ] GL4.08 Başarım: simge ve `.desktop` önbelleğinin diske yazılması (soğuk açılış hızı), tembel yükleme ve 60/120 fps kaydırma profili.

### GL5. Çekirdek ve açılış
- [~] GL5.01 (`faef732`, CI `49772287874` yeşil: `PARDUSM_KERNEL=pardusm|mobian` seçeneği eklendi; `A2.12` cihaz doğrulaması bekleniyor) `build.sh` ve imaj iş akışında seçilebilir çekirdek (`PARDUSM_KERNEL=pardusm|mobian`; `A2.12` doğrulaması sonrası).
- [ ] GL5.02 Otomatik çekirdek derleme akışında sürüm farkı/yapılandırma karşılaştırma raporu ve QEMU duman testi (`MÇ1.16`, `A2.13`).
- [ ] GL5.03 `config/cekirdek/*.ek` sertleştirme ekinin KSPP/ARM64 PAC-BTI seçenekleriyle genişletilmesi (`A2.14`, `MÇ1.20`).
- [ ] GL5.04 Plymouth önyükleme animasyonu entegrasyonu (`SY1.01`) ve `systemd-analyze` açılış süresi bütçe grafiği (`S1.11`).

### GL6. Test ve CI
- [ ] GL6.01 QEMU sınamalarının video kaydı (QMP ekran görüntüsü dizisinden; hareket ve geçişler görsel olarak incelenebilir).
- [~] GL6.02 (`0dc33b6`, CI `49772287874` yeşil: `ui_tests.cpp` offscreen Qt Test CI'da koşuyor; altın ekran gerileme denetimi kalan) `denetim.yml` içinde Qt Test offscreen widget testleri (`K6.01`) ve görsel altın ekran gerileme denetimi.
- [~] GL6.03 (`8ed9e28`, CI `49772287874` yeşil: `concurrency` ve Cargo önbelleği eklendi; `ccache`/chroot önbelleği kalan) `ccache`, `sccache` (Rust) ve paket/chroot önbelleğiyle CI süresinin yarıya indirilmesi (`Ç1.13`).
- [ ] GL6.04 Her çalışmanın ekran görüntüsü ve başarım sonuçlarını özet sayfası olarak yayımlama (`Y1.01`/`S2.09` kararından sonra; `E12.07`).
- [~] GL6.05 (`16a4d9b`: ASan/UBSan + bulanık sınama duman kapısı `denetim.yml`'ye eklendi; sürekli `libFuzzer` korpus işi kalan) CI'da ASan/UBSan/LSan bellek sızıntısı ve sürekli `libFuzzer` işleri (`K6.03`, `Q1.06`).

### GL7. Pardus Mobil Merkezi ve Hoş Geldin (Rust + GTK4)
- [ ] GL7.01 Merkez'in tam birleşik Ayarlar uygulamasına (`U1.04`, `SY5`) evrilmesi: modüler sayfa yönlendirici, anlık ayar araması, D-Bus asenkron durum akışı.
- [~] GL7.02 (`pardusm-merkez 0.5.0`: `SY5.18` güvenlik durumu panosu eklendi; uygulama grafikleri/yedekleme kalan) Merkez'e güvenlik durumu panosu (`SY5.18`), uygulama başına pil/veri/depolama grafikleri (`E16.09`), yedekleme (`U1.10`) ve tek dokunuşlu maskelenmiş tanı paketi (`E12.05`).
- [ ] GL7.03 Hoş Geldin sihirbazına eksik adımların eklenmesi: erişilebilirlik (`SY2.09`), Wi-Fi/SIM PIN (`SY2.04`), saat/bölge (`SY2.05`), gizlilik (`SY2.06`), Android'den aktarım (`SY2.07`), etkileşimli hareket öğreticisi (`SY2.08`), okul QR kurulumu (`SY2.10`).
- [~] GL7.04 (`0.5.0`: modüler `pages/*` mimarisi, İngilizce kod tabanı + `po/tr.po` Türkçe katalogları ve `i18n-test.sh` eklendi; offscreen GTK4/AT-SPI2 testleri kalan) Merkez ve Hoş Geldin için tam erişilebilirlik (`AT-SPI2`/Orca), klavye gezinmesi, İngilizce/Türkçe çeviri desteği ve CI'da offscreen GTK4 arayüz testleri.

### GL8. Mevcut sistem araçları ve çekirdek kütüphane
- [ ] GL8.01 `pardusm-tani`: yapısal JSON/HTML rapor çıktısı, otomatik kişisel veri (IMEI/MAC/IP/telefon) maskeleme (`E12.05`), VoLTE/464XLAT/`s2idle` derin uyku denetimleri.
- [ ] GL8.02 `pardusm-bootimg`: `cihaz.yaml` (`CK1.03`) tüketimi, A/B etkin olmayan yuvaya güvenli yazma + `qbootctl` "bir kez dene" bütünleşmesi, boot.img v0–v4 ile DTBO/`vbmeta` desteği.
- [ ] GL8.03 `pardusm-usb-ag`: kilit ekranı politikasıyla bütünleşme (`E5.07`: kilitliyken veri kapalı, kurtarmada açık), `configfs` bileşik USB aygıtı (MTP `E15.04` + NCM ağ + MIDI/UAC seçilebilir).
- [ ] GL8.04 `pardusm-guvenlik`: `nftables` + cgroupv2 uygulama başına ağ kuralları (`E5.05`), VPN kill-switch (`G1.10`), geliştirici dışı SSH kapalı doğrulaması.
- [ ] GL8.05 `build.sh` ve `flash-phone.sh`: `flash-phone.sh`'nin 18 güvenlik denetiminin `pardusm-kur` ortak motoruna taşınması (`E15.01`, `DR5.14`), `build.sh`'de deterministik tekrarlanabilir imaj (`Ç1.04`) ve SPDX SBOM üretimi (`Y1.16`).
- [~] GL8.06 (`0.7.0`: `shell_core` 13 modül + `core_tests.cpp` + `fuzz_smoke` + 4 libFuzzer hedefi; 100+ test hedefi sürüyor) `shell_core` (Qt'siz C++17 kütüphanesi): birim testlerin bildirim kuyruğu, arama derecelendirme, klasör/düzen, PiP/kenar-geri fiziği ve fuzzing korpuslarıyla (`Q1.06`) 100+ teste çıkarılması.

## SY. Ekran ve sayfa envanteri (işletim sistemindeki her ekran)

Her ekranın kimliği, sahibi (süreç ya da uygulama) ve durumu. Ekranlar Türkçe adlarıyla;
her biri `DR1` tamamlanma tanımına göre (QEMU ekran görüntüsü + Türkçe/İngilizce metin + erişilebilirlik).

### SY1. Açılış ve kurtarma
- [ ] SY1.01 Önyükleme logosu (`plymouth`; cihaz katmanına göre çözünürlük ve ölçek; `GL5.04`).
- [x] SY1.02 Disk şifresi ekranı (`unl0kr`; şifreli kök; CI 49532150529).
- [ ] SY1.03 Güncelleme uygulanıyor / önceki sürüme geri dönüldü bildirimi (OTA, `S2.04`).
- [ ] SY1.04 Kurtarma ortamı (`S3.01`): ana menü, veri yedeği, fabrika ayarı (onaylı), A/B yuva seçimi, USB ağı bilgisi, günlük dışa aktarımı.
- [ ] SY1.05 "Pil çok düşük, şarja takın" ve kapalıyken şarj animasyonu.
- [ ] SY1.06 Önyükleme döngüsü (bootloop) koruması ve otomatik geri dönüş uyarı ekranı (`S3.04`).
- [ ] SY1.07 Donanım tanılama ve fabrika test ekranı: ekran/dokunmatik ızgara, tuşlar, ses, mikrofon, titreşim, pil ve depolama testi (`S3.05`).

### SY2. İlk kurulum sihirbazı (Hoş Geldin)
- [x] SY2.01 Karşılama ve dil (Hoş Geldin, Rust; QEMU 03 ekranı, CI 49532150529).
- [x] SY2.02 Zorunlu PIN/parola değişimi (CI 49532150529).
- [x] SY2.03 Disk şifrelemesi adımı (yalnızca şifreli kökte; CI 49532150529).
- [ ] SY2.04 Wi-Fi ve mobil veri (SIM PIN dahil) adımı (`GL7.03`).
- [ ] SY2.05 Tarih, saat ve bölge (otomatik NTS/NITZ veya elle).
- [ ] SY2.06 Gizlilik tercihleri (konum, çökme raporu: varsayılan kapalı; KVKK özeti).
- [ ] SY2.07 Eski telefondan aktarma (`E8.02`).
- [ ] SY2.08 Kabuk seçimi (Phosh / Pardus Mobil kabuğu) ve etkileşimli hareket öğreticisi.
- [ ] SY2.09 Erişilebilirlik hızlı açma (yazı boyu, yüksek karşıtlık, ekran okuyucu) sihirbazın ilk ekranında.
- [ ] SY2.10 Okul / kurum sıfır-dokunuş QR kurulum (MDM kayıt) adımı (`T1.12`).
- [ ] SY2.11 Parmak izi kaydetme (`E18.03`) ve acil durum (tıbbi bilgi + SOS kişileri) kurulum adımı.

### SY3. Kilit ekranı (`--kilit`)
- [x] SY3.01 Kilit ve PIN tuş takımı (CI 49605173048: yanlış PIN açmaz, doğru açar; 05 ekranı).
- [~] SY3.02 Harfli parola kipi (ekran klavyesiyle).
- [~] SY3.03 Çok yanlışta katlanan bekleme ekranı (`GL1.06`).
- [ ] SY3.04 Kilitli bildirim özeti, MPRIS medya denetimi (`GL1.02`), kamera/el feneri kısayolu (`GL1.03`).
- [~] SY3.05 (`0.7.0`: `emergency_info` + `emergency_panel` eklendi; CI/QEMU doğrulaması bekleniyor) Acil arama (112) tuş takımı ve tıbbi bilgi kartı (`K2.05`).
- [ ] SY3.06 Gelen arama (kilitliyken tam ekran, mesajla reddetme; `K2.04`).
- [ ] SY3.07 Acil durum uyarısı tam ekran (AFAD hücre yayını; `E1.07`).
- [ ] SY3.08 SIM PIN / PUK ekranı (`K2.06`).
- [ ] SY3.09 Kilit ekranı şarj/pil ayrıntısı, parmak izi halkası (`GL1.05`) ve AOD görünümü (`E4.05`).
- [ ] SY3.10 İş profili ayrı kilit ekranı ve çocuk profili "süre doldu / ebeveyn PIN'i" ekranı (`MS1.25`, `E10.01`).

### SY4. Kabuk ekranları
- [x] SY4.01 Ana ekran: saat, tarih, arama, ızgara (CI 49605173048, 06 ekranı; uygulama açma 07).
- [~] SY4.02 Arama sonuçları ve "uygulama yok" durumu (`GL4.05`).
- [~] SY4.03 Uygulama açılış geçişi ve "açılamadı" bildirimi.
- [~] SY4.04 Durum çubuğu (saat, ağ, pil; CI 49605173048 "hazır"; `GL2`).
- [~] SY4.05 Gezinme çubuğu (hareket kararı QEMU'da henüz doğrulanamadı: `GL3.04`).
- [~] SY4.06 Bildirim çekmecesi ve bildirim kartları (`K2.01`–`K2.02`; 0.6.0'da eklendi, tam QEMU ekran doğrulaması sürüyor).
- [~] SY4.07 Hızlı ayarlar ızgarası ve ayrıntı açılır sayfaları (Wi-Fi listesi, Bluetooth aygıtları, VPN, odaklanma) (`K2.03`; ilk sürüm 0.6.0'da eklendi; Bluetooth aygıtları sayfası 0.8.0'da).
- [~] SY4.08 Son uygulamalar (`K3.01`; `--son` eklendi, `screencopy` ve QEMU doğrulaması sürüyor).
- [ ] SY4.09 Güç menüsü (uzun basma: kapat, yeniden başlat, kilitle, kurtarma, acil SOS; `E18.01`–`E18.02`).
- [ ] SY4.10 Ses (akış başına) ve parlaklık göstergesi (`K2.12`).
- [ ] SY4.11 Ekran görüntüsü ve ekran kaydı önizlemesi, kırpma ve paylaş (`K2.14`, `E16.06`).
- [ ] SY4.12 `polkit` yetki penceresi (`K2.10`).
- [ ] SY4.13 Paylaş menüsü (`E16.01`) ve dosya/fotoğraf seçici (`E16.02`).
- [ ] SY4.14 Ana ekran bileşenleri, klasör görünümü, düzenleme kipi ve uzun basma menüsü (`GL4`).
- [ ] SY4.15 Ekran klavyesi düzenleri (TR Q/F, bağlam kipleri), pano/otomatik doldurma şeridi ve emoji paneli (`E3`, `E22.01`).
- [ ] SY4.16 Pil düşük / aşırı ısınma / depolama dolu / modem kurtarma sistem uyarıları (`K2.13`).
- [ ] SY4.17 Masaüstü kipi görev çubuğu ve pencere başlık çubuğu (`E7.01`).
- [ ] SY4.18 Captive portal (otel/kampüs/havaalanı Wi-Fi oturum açma) yalıtılmış penceresi (`MS1.19`).
- [ ] SY4.19 Ses çıkışı seçici alt sayfası (Ahize / Hoparlör / Bluetooth / USB-C DAC; `MS1.17`, `K2.03`).
- [ ] SY4.20 Resim içinde resim (PiP) penceresi ve kenar geri hareketi görsel göstergesi (`K3.07`).
- [ ] SY4.21 Bölünmüş ekran ayırıcı ve uygulama çifti seçici (`K3.06`, `E7.02`).
- [ ] SY4.22 Uygulama izin istemi penceresi (tek seferlik / kullanırken / reddet + fotoğraf/kişi kapsamı; `G1.09`).
- [ ] SY4.23 USB bağlantı kipi seçici penceresi (Yalnızca şarj / MTP / USB ağı / USB paylaşım / MIDI; `E5.07`, `E15.04`).
- [ ] SY4.24 Bildirim geçmişi (son 24 saat) ve sessiz bildirimler görünümü (`K2.16`).
- [ ] SY4.25 Geliştirici üst katman göstergesi (FPS, kare süresi, dokunma izi, bellek HUD'ı; `K6.05`).
- [ ] SY4.26 Yerel kablosuz hızlı paylaşım alma/gönderme onay penceresi (`MS1.24`).

### SY5. Ayarlar (tek uygulama; Merkez ile birleşik: `U1.04`, `GL7.01`)
Her sayfa için alt maddeler: tasarım · D-Bus bağlantısı · QEMU senaryosu · Türkçe/İngilizce metin · erişilebilirlik.
- [ ] SY5.01 Ağ ve internet: Wi-Fi (liste, gizli ağ, kurumsal/eduroam, vekil sunucu, QR ile katıl/paylaş), mobil ağ
  (çift SIM, eSIM, APN, 5G/4G/3G, 2G kapatma, VoLTE/VoWiFi, dolaşım), sıcak nokta/USB/BT paylaşım, VPN (WireGuard/OpenVPN/kill-switch), şifreli DNS, uçak kipi, veri kullanımı.
- [ ] SY5.02 Bağlı cihazlar: Bluetooth (eşleştirme, kodek ve ses profilleri), USB (şarj/MTP/USB ağı), yazıcılar,
  Pardus bilgisayar bağlantısı (`E6.01`), yerel hızlı paylaşım (`MS1.24`), NFC, harici ekran (`E7.01`).
- [ ] SY5.03 Ekran: parlaklık (otomatik), karanlık tema, gece ışığı, yazı boyutu, ölçek, yenileme
  hızı (60/90/120 Hz), döndürme, ekran zaman aşımı, AOD, renk profili, duvar kâğıdı ve vurgu rengi.
- [ ] SY5.04 Ses ve titreşim: akış başına ses düzeyleri, zil/bildirim sesleri, profiller, dokunma titreşimi, ses çıkışı ve güvenli dinleme uyarısı.
- [ ] SY5.05 Bildirimler: uygulama ve kanal başına izin, kilit ekranı gizliliği, rahatsız etme çizelgesi, odaklanma kipleri (`K2.17`), bildirim geçmişi (`K2.16`), UnifiedPush dağıtıcısı (`E2.01`).
- [ ] SY5.06 Uygulamalar: liste, ince izin kapsamları (`G1.09`), varsayılan uygulamalar ve bağlantı işleyicileri (`MS1.23`), ağ güvenlik duvarı (`E5.05`), depolama, pil, arka plan izni.
- [ ] SY5.07 Pil: yüzde, uygulama başına kullanım grafiği (`E16.09`), %80 şarj sınırı ve gece akıllı şarj (`E17.01`), tasarruf kipi, pil sağlığı (döngü/kapasite), uyanık tutan süreçler (`E17.04`).
- [ ] SY5.08 Depolama: kategori dağılımı, önbellek temizleme, büyük dosyalar, Çöp Kutusu, SD kart / USB OTG.
- [ ] SY5.09 Gizlilik: gizlilik paneli (`E5.01`), konum (kesin/yaklaşık), kamera/mikrofon/sensör izinleri, pano temizleme, EXIF koruma, çökme raporu (varsayılan kapalı).
- [ ] SY5.10 Güvenlik: kilit (PIN/parola/parmak izi/panik PIN), güvenlik duvarı, şifreleme durumu (LUKS2/`fscrypt`),
  USB veri kilidi, kilitliyken kapatma ve hızlı ayar kısıtı, hareketsizlikte BFU yeniden başlatma, acil SOS, tıbbi bilgi, kurumsal sertifikalar.
- [ ] SY5.11 Hesaplar: çevrimiçi hesaplar (CalDAV/CardDAV, Nextcloud/WebDAV), e-posta, otomatik eşitleme.
- [ ] SY5.12 Erişilebilirlik: ekran okuyucu (Orca + nöral Türkçe ses), büyüteç, renk körlüğü filtreleri (`K4.11`), yüksek karşıtlık, hareketleri azaltma, tek elle kipi, mono ses, canlı altyazı, Braille/anahtar erişimi.
- [ ] SY5.13 Dijital denge, odaklanma kipleri ve çocuk profili (`E10.01`, `K2.17`).
- [ ] SY5.14 Sistem: dil ve bölge, klavye ve sözlük (`E22`), tarih ve saat (NTS), kullanıcılar (misafir), yedekleme (`U1.10`), geliştirici
  seçenekleri (açık anahtarlı SSH, USB ağı, HUD, günlükler; varsayılan kapalı), kabuk seçimi, fabrika ayarı.
- [ ] SY5.15 Sistem güncellemesi: kanal, indirme, yerel USB/LAN güncelleme, sürüm notları, A/B yuva ve geri dönüş durumu (`MS1.11`).
- [ ] SY5.16 Telefon hakkında: model, SoC ailesi, ana hat çekirdek sürümü, önyükleyici, sürüm, IMEI ve BTK bilgisi (`E9.06`), yasal bilgiler/KVKK,
  kaynak kodu (GPL) ve SBOM bağlantısı, bilinen sorunlar (`CK1.12`), tek dokunuşlu maskelenmiş tanı raporu (`E12.05`).
- [ ] SY5.17 İş profili ve çoklu kullanıcı yönetimi: İş profili oluşturma/duraklatma, çocuk ve misafir profilleri, profil arası veri politikası (`MS1.25`).
- [~] SY5.18 (`pardusm-merkez 0.5.0`: `security_page.rs` güvenlik durumu panosu eklendi; denetim günlüğü ve CA görünümü kalan) Güvenlik durumu ve denetim günlüğü: doğrulanmış açılış, şifreleme, güvenlik duvarı, açık portlar, 2G koruması, çekirdek yama düzeyi, kurulu CA sertifikaları (`G1.12`).
- [ ] SY5.19 Parola yöneticisi, otomatik doldurma ve geçiş anahtarları (`Passkeys`/FIDO2) sayfası (`MS1.20`, `U1.13`).
- [ ] SY5.20 Android Uyumluluk (Waydroid) yalıtım, dosya paylaşım, dondurma ve kaynak sınırı sayfası (`E28.03`, `U1.08`).
- [ ] SY5.21 Kurumsal / Kamu Yüksek Güvence Profili, MDM politikası, uzaktan cihaz tasdiki (Attestation) ve akıllı kart/e-İmza sayfası (`E27.01`, `E27.03`, `E27.06`).
- [ ] SY5.22 Cihaz-içi yapay zekâ modelleri, çevrimdışı dil paketleri ve sıfır-ağ gizlilik denetimi sayfası (`E31.01`–`E31.04`).

### SY6. Temel uygulamaların ekranları
- [ ] SY6.01 Telefon: tuş takımı, son aramalar, kişiler, arama sırasında (sessiz, hoparlör/BT seçici, bekletme,
  tuş takımı, konferans), çift SIM seçici, sesli mesaj (`gnome-calls` uyarlaması; Çağrılar QEMU'da açılıyor: 07 ekranı).
- [ ] SY6.02 Mesajlar: konuşma listesi, konuşma, MMS ek, Matrix/XMPP, engellenenler, SMS yedek/içe aktarma (`E1.10`).
- [ ] SY6.03 Kişiler: liste, kişi kartı, yinelenen birleştirme, içe/dışa aktarma (VCF, SIM, CardDAV).
- [ ] SY6.04 Kamera: fotoğraf, video, QR/belge tarayıcı, 3A/ayarlar; Galeri: albümler, görüntüleyici, temel düzenleme, Çöp Kutusu.
- [ ] SY6.05 Dosyalar: konumlar, SD/USB OTG, ağ paylaşımları (SMB/SFTP/WebDAV), Çöp Kutusu, paylaş (`U1.15`).
- [ ] SY6.06 Saat: alarm (kademeli ses, askıdan uyandırma `E2.03`), dünya saati, kronometre, zamanlayıcı.
- [ ] SY6.07 Takvim, Harita (çevrimdışı ve sesli yol tarifi: `E19.01`), Hava, Hesap makinesi, Not/Metin, Müzik, Video, PDF Belge.
- [ ] SY6.08 Web tarayıcı (mobil kip, izleyici engelleme, yalıtılmış PWA kısayolları: `U1.09`, `E9.01`).
- [ ] SY6.09 Pardus Mağaza: keşfet, kategori, arama, uygulama sayfası (Türkçe izinler, kaynak bağlantısı, onay/uyumluluk rozetleri), güncellemeler,
  kurulu uygulamalar, önceki sürüme geri alma, okul kipi (`MS1.10`, `U1.06`, `DR5.3`).
- [x] SY6.10 Pardus Mobil Merkezi: sistem, güvenlik, şifreleme, tanı (Rust; QEMU 04 ekranı, CI 49587855075) → Ayarlar ile birleşme (`GL7.01`).
- [ ] SY6.11 Geçiş yardımcısı (`E8.01`), Yedekleme ve geri yükleme (`U1.10`, `MS1.12`).
- [ ] SY6.12 Ses kaydedici, Belge tarayıcı (PDF dışa aktarım; `U1.14`) ve Parola/2FA yöneticisi (`U1.13`).
- [ ] SY6.13 Sistem izleyicisi (canlı CPU/RAM/pil/ağ/uyanma görünümü; `E24.02`) ve çevrimdışı Türkçe sözlük.
- [ ] SY6.14 Afet ve Acil Durum uygulaması: şebekesiz Mesh SOS (`E29.01`), 72 saat Afet Kipi (`E29.02`), yüksek desibel düdük/mors feneri, çevrimdışı toplanma haritası ve tıbbi kimlik kartı (`K2.05`).

### SY7. Akıllı tahta / tablet ekranları
- [~] SY7.01 Yatay ana ekran ve kilit ekranı (`scripts/qemu-board.sh`, 09-10 ekranları; CI doğrulaması sürüyor).
- [ ] SY7.02 Öğretmen paneli: ekran dondurma, üstüne çizim, beyaz tahta, ekran yansıtma (`T1.09`).
- [ ] SY7.03 Sınav kipi giriş/çıkış ekranı (`T1.06`), misafir/öğrenci hızlı kullanıcı değiştirme (`T1.05`).
- [ ] SY7.04 Dokunmatik çerçeve çoklu nokta kalibrasyon aracı (`T1.03`).
- [ ] SY7.05 Sınıf yönetimi konsolu: bağlı tahtalar/tabletler, dosya dağıtma/toplama, sınav kilidi durumu (`T1.13`).

### SY8. Bilgisayar tarafı ekranlar
- [ ] SY8.01 Windows ve Linux kurulum programı (`pardusm-kur`): cihaz bulma, sürücü denetimi, model/pil/kilit doğrulama, imaj seçimi, imza denetimi, onay, yazma, sonuç (`E15.01`, `E15.03`).
- [ ] SY8.02 Tarayıcıdan kurulum sayfası (WebUSB fastboot; `E15.02`).
- [ ] SY8.03 Pardus masaüstünde telefon bağlantısı ve süreklilik paneli (`E6.01`, `E23.04`).
- [ ] SY8.04 Öykünücü penceresi ve donanım benzetim denetim çubuğu (`E11.02`, `E24.03`).
- [ ] SY8.05 Geliştirici CLI ve tanı paneli (`pardusm-cli`: canlı günlük, ekran kaydı, paket yükleme; `E11.03`).

## DR. Derinleştirme: tamamlanma tanımı, ölçütler, bağımlılıklar, ayrıntılı tasarımlar

### DR1. Tamamlanma tanımı (bir madde ne zaman `[x]` olur)

Bütün maddeler için: kod depoda · CI yeşil (Denetim + ilgili İmaj/Çekirdek iş akışı) ·
otomatik test ya da QEMU senaryosu eklendi · belgelendi (kullanıcıya dokunuyorsa
`docs/KULLANICI.md`) · kanıt (CI numarası / ekran / cihaz) maddenin yanına yazıldı.
Katmana göre ek koşullar:

| Katman | Ek koşul |
|---|---|
| CK cihaz | `cihaz.yaml` şema, `dtbs_check` ve altın dosya testinden geçti; cihazda (C) `docs/CIHAZLAR.md` satırı dolduruldu |
| MÇ çekirdek | ilgili alt sistem ana hat çekirdekte ve cihazda doğrulandı; `s2idle`/güç tüketimi ölçüldü; yapılandırma farkı ve yukarı akış yama izi (`MÇ1.22`) belgelendi |
| S temel | QEMU'da güç kesilmesi / bootloop / geri dönüş senaryosu geçti; `systemd-analyze security` exposure puanı düşmedi |
| MS servis | D-Bus arayüzü belgelendi; servis yalıtımı (`S1.09`) uygulandı; QEMU'da duman ve hata kurtarma testi |
| K kabuk | Qt'siz çekirdek mantık birim testli (`kabuk_cekirdek`); QML/Quick bağımlılığı yok; QEMU ekran görüntüsü; erişilebilirlik adı ve odak sırası; Türkçe ve İngilizce metin |
| U uygulama | mobil uyum (360 px genişlik, ≥ 48 px dokunma hedefi), karanlık tema, Türkçe/İngilizce çeviri, Flatpak ya da Pardus paketi |
| A ana hat | kaynaktan, Pardus 25 chroot'unda internetsiz derlendi (`Y1.14` GPL); gerçek cihazda (C) doğrulandı; yamalar yukarı akışa önerildi (`A3.08`) |
| G güvenlik | tehdit modeli (`D1.06`) güncellendi; `Q1.11` olumsuz/atlatma (bypass) testi eklendi |
| Ç / Q altyapı | CI kapısı zorunlu ve tekrarlanabilir; kırmızıya düştüğünde net hata ve tanı çıktısı üretir |
| SY ekran | ilgili sahip süreç/uygulamada QEMU ekran görüntüsü + 0 etiketsiz erişilebilirlik öğesi + Türkçe/İngilizce metin |

### DR2. Ölçülebilir hedefler

Her sürümde ölçülür, `E12.07` panosunda yayımlanır. "Hedef" sürüm 1.0 içindir.

| Ölçü | Nasıl ölçülür | Hedef | Bugün |
|---|---|---|---|
| Açılış süresi (güç → kilit ekranı) | `systemd-analyze` + kilit "hazır" satırı | < 15 sn (cihaz), < 90 sn (QEMU, KVM'siz) | ölçülmedi |
| Ekran uyanma (güç tuşu → kilit görünür) | çekirdek + compositor `presentation-time` | < 250 ms | ölçülmedi |
| Kilit açma (PIN onayı → ana ekran) | günlük zaman damgaları | < 400 ms (PAM bekletmesi hariç) | ölçülmedi |
| Dokunma gecikmesi | yüksek hızlı kamera / `presentation-time` | < 50 ms | ölçülmedi |
| Hareket akıcılığı | `presentation-time`, kaçan kare | 60/120 fps, kaçan kare < %1 | ölçülmedi |
| Uygulama soğuk açılışı (dokunma → ilk kare) | günlük + toplevel olayı | < 1,5 sn (GTK4/Qt uygulamaları) | ölçülmedi |
| Dondurulmuş uygulamaya dönüş (warm resume) | `cgroup` çözülme → ilk kare (`K3.08`) | < 300 ms | ölçülmedi |
| Kamera açılışı (dokunma → ilk vizör karesi) | kamera servisi zaman damgası | < 1,2 sn | ölçülmedi |
| Ses gidiş-geliş gecikmesi (arama / PipeWire) | `pw-top` + UCM döngü testi | < 30 ms | ölçülmedi |
| Boşta bellek (kabuk + servisler) | `systemd-cgtop` / PSS | < 600 MB (3 GB RAM'li cihazda) | ölçülmedi |
| Derin uyku oranı (ekran kapalıyken) | `suspend_stats` / `s2idle` süresi (`MÇ1.17`) | > %95 derin uyku | ölçülmedi |
| Bekleme pil tüketimi (ekran kapalı) | UPower geçmişi (SIM/modem bağlı) | < %1 / saat | ölçülmedi |
| Gelen aramada uyanma | askıdan aramaya zil | < 2 sn | ölçülmedi |
| Günlük arka plan disk yazımı (flaş ömrü) | `iostat` / cgroup io (`S1.13`) | < 150 MB / gün | ölçülmedi |
| İmaj boyutu | sıkıştırılmış rootfs | < 2 GB | ölçülecek |
| OTA delta | ardışık sürümler | < 200 MB (tipik), indirme sürdürülebilir | yok |
| Güncelleme ve bootloop güvenliği | güç kesilmesi (`E12.02`) + 3 hata testi (`S3.04`) | %100 açılır (yeni, eski yuva ya da kurtarma) | yok |
| Servis güvenlik puanı | `systemd-analyze security` (`S1.09`) | ortalama < 3.0 (OK/SAFE) | ölçülmedi |
| Kritik güvenlik açığı düzeltme | CVE yayımından imaja (`Y1.22`) | < 7 gün | süreç yok |
| Çekirdek yaşı (ana hat) | yukarı akış Linux LTS'ye fark | en çok 1 ara sürüm | 6.12.117 (Mobian ile aynı) |
| Erişilebilirlik | otomatik denetim (`Q1.10`) | 0 etiketsiz öğe, ≥ 4.5:1 kontrast, ≥ 48 px hedef | ölçülmedi |
| Türkçe yerelleştirme kapsamı | çekirdek kabuk + sistem uygulamaları (`K5.04`) | %100 | ölçülecek |
| Bellek güvenliği ve bulanık sınama | ASan/UBSan + `libFuzzer` CI kapısı (`Q1.06`, `GL6.05`) | 0 bellek/UB hatası, tüm C++ ayrıştırıcılar kapsamda | 4 hedef + duman eklendi (`16a4d9b`) |
| SBOM ve GPL kaynak tamlığı | CI paket + kaynak eşleştirme (`Y1.14`, `Y1.16`) | %100 kaynak paketi eşleşmesi, 0 eksik kaynak | dış + Rust izi etkin |
| AFAD hücre yayını ve afet kipi | BFU/sessizde uyarı gecikmesi + afet bekleme (`E1.07`, `E29.02`) | < 5 sn tam ekran uyarı; ≥ 72 saat afet kipi bekleme | yok |
| Donanım destek ömrü | ana hat LTS çekirdek + güvenlik güncelleme takvimi (`E12.01`, `CK2.06`) | ≥ 5 yıl güvenlik güncellemesi | 6.12 LTS tabanı |
| Cihaz-içi YZ kaynak/ağ sınırı | `PrivateNetwork=yes` + cgroupv2 denetimi (`E31.01`) | 0 bayt dış ağ trafiği, pil < %25 otomatik duraklatma | varsayılan kapalı |

### DR3. Bağımlılık zinciri (kritik yollar)

```
1. Telefon olarak kullanılabilirlik (M1):
   A2.04 ilk açılış ─▶ MÇ1.04 modem ─▶ MS1.01 arama / MS1.02 SMS / MS1.03 veri ─▶ K2.04 gelen arama ekranı
                    ├▶ MÇ1.08 ses (UCM CK1.07 + ses odağı MS1.17) ─────────────┘
                    └▶ MS1.18 464XLAT/VoLTE + MÇ1.21 SSR kurtarma ─▶ günlük güvenilir arama/veri

2. Pil ve bekleme hedefi (< %1/saat):
   MÇ1.02 s2idle + MÇ1.17 wakeup_sources ─▶ S1.12 freezer + S1.14 Doze ─▶ K4.10 direct scanout
                                        └▶ E17.01 %80 şarj + S1.15 termal ─▶ Q1.03 & Q1.08 doğrulama

3. Güvenli ve bozulmayan sistem (M3 → M8):
   S1.03 araç kararı ─▶ S1.04 dm-verity kök ─▶ S1.05 şifreli veri (E5.06 fscrypt BFU/AFU)
                    └▶ S2.01–S2.04 A/B OTA + S3.04 bootloop guard ─▶ MS1.11 OTA servisi ─▶ E12.02 test
   G1.03 doğrulanmış açılış + G1.08 PAC/BTI + G1.09 ince izinler + MS1.20 anahtar/Passkey ─▶ G1.07 denetim

4. 1:1 hareketler, güçlü kilit ve yakınsama (M2 → M5):
   K2.01–K2.18 G1 kabuk ─▶ K3.01 son uygulamalar + K3.07 PiP/kenar geri
   K4.01 compositor (saf DRM/KMS + Mesa) ─▶ K4.02 protokoller ─▶ K4.03 pardusm-hareket-v1 ─▶ K4.04 1:1 hareketler
                                                              ├▶ K4.05 ext-session-lock ─▶ GL1.01 kilit geçişi
                                                              └▶ K4.07 harici ekran ─▶ E7.01 masaüstü kipi

5. Çoklu ana hat SoC ve mainline bringup (M4 → M6):
   CK1.03 cihaz.yaml + CK1.18 dtbs_check ─▶ A3.02 çoklu SoC çekirdek matrisi ─▶ A3.03 U-Boot/lk2nd UEFI
                                         ├▶ A3.04 libcamera SoftISP + MÇ1.18 venus/iris video
                                         └▶ A2.15 sdm845 3 model ─▶ A2.21 Fairphone 4/5 + A2.25 sm8250 + A2.29 sm7125

6. Türkiye, acil durum ve son kullanıcı geçişi:
   E9.03 Türk APN/VoLTE + MS1.18 464XLAT ─▶ E1.07 AFAD hücre yayını + E1.08 112 AML
   E3.01 + E22.01 Türkçe klavye + E22.03 nöral TTS ─▶ E9.01 kamu PWA + E8.01 Android geçişi
   E15.01/E15.02 pardusm-kur (Windows + WebUSB) ─▶ ilk kurulum (SY2) ─▶ günlük kullanım

7. Okul, akıllı tahta ve kurum (M7):
   T1.01 tahta düzeni + T1.02 amd64 UEFI ─▶ T1.03 dokunmatik çerçeve + T1.06 sınav kipi
                                        └▶ T1.11 ETAP/MEB kararı + E10.02 MDM + T1.12 QR kurulum ─▶ D1.05 pilot

8. Kamu / savunma yüksek güvence ve kurumsal dağıtım (E27, E32):
   G1.03 doğrulanmış açılış + E25.01 UKI/TPM2 ─▶ E27.03 uzaktan tasdik + E27.01 kamu profili
   E27.06 akıllı kart/e-İmza + E27.04 PQC + E27.05 hava boşluklu OTA ─▶ E27.02 uyum matrisi ─▶ E32.03 kurum pilotu

9. Afet ve şebekesiz dayanıklılık (E29):
   E1.07 AFAD hücre yayını + E5.06 BFU/AFU ─▶ E29.02 72 saat afet kipi + E19.01 çevrimdışı toplanma haritası
                                          └▶ E29.01 BLE/Wi-Fi Direct/LoRa Mesh SOS ─▶ SY6.14 afet uygulaması
```

### DR4. İlk 24 hafta (öneri; her hafta sonunda CI kanıtı)

#### Aşama 1: Hafta 1–12 (temel telefon, kabuk G1–G2, ilk A/B ve kurucu)

| Hafta | İş | Çıktı / kanıt |
|---|---|---|
| 1 | Kabuk 0.5 QEMU (`49630606052`) incelemesi; `phoc` katman geçişi (`5df0dc2`) ve `1e8bfc9` CI yeşil doğrulaması (`GL3.04`, `amd64-uefi`, `qemu-amd64`) | 05–10 ekranları yeşil, `[x]` K1.01–K1.07 |
| 1–2 | (C) OnePlus 6'ya kurulum: Mobian çekirdeği ve kendi çekirdeğimizle (`A2.04`, `A2.12`) | açılış fotoğrafı + `pardusm-tani` raporu |
| 2 | (C) Wi-Fi, ses, modem ve 464XLAT/APN tanısı (`A2.05`–`A2.07`) | `docs/CIHAZLAR.md` satırı doldurulur |
| 2–3 | Bildirim sunucusu (`K2.01`) + çekmece (`K2.02`) + panel sürükleme (`GL2.04`) | QEMU senaryosu: `notify-send` → kart → eylem |
| 3–4 | Hızlı ayarlar (`K2.03`) + ses odağı (`MS1.17`) + parlaklık/ses (`K2.08`, `K2.12`) | QEMU ekranı; NM/BlueZ/PipeWire D-Bus testleri |
| 4–5 | Gelen arama ekranı (`K2.04`), acil arama (`K2.05`), kilit güvenliği (`K2.15`) | (C) gerçek arama; öykünücüde sahte arama (`E24.03`) |
| 5–6 | Boşta karartma ve kilit (`K2.07`), derin uyku ölçümü (`MÇ1.02`), güç profilleri (`E17.03`) | saatlik bekleme pil ölçümü (C) |
| 6–7 | Son uygulamalar (`K3.01`) `screencopy` ile + kenar geri/PiP temeli (`K3.07`) | QEMU: 3 uygulama, kaydır, kapat, geri dön |
| 7–8 | `cihaz.yaml` şema ve üretici (`CK1.03`–`CK1.04`); `sdm845.conf` ve QEMU taşınması | şema + altın dosya testi, birebir aynı `boot.img` |
| 8–9 | İmaj aracı kararı (`S1.03`) ve QEMU'da salt okunur `dm-verity` kök prototipi (`S1.04`) | `DR5.8` karşılaştırma raporu |
| 9–10 | A/B OTA + bootloop koruması ilk sürüm (`S2.01`–`S2.04`, `S3.04`) QEMU'da | güç kesilmesi (`E12.02`) ve 3 hata geri dönüş testi |
| 10–11 | `pardusm-kur` ortak çekirdek + Windows kurucu ilk sürüm (`E15.01`, `DR5.14`) | Windows'ta gerçek sürücü ve doğrulama testi (C) |
| 11–12 | `pardusm-compositor` iskeleti (`K4.01`–`K4.02`) QEMU'da Pixman ile | kabuk `phoc` yerine kendi compositor'ümüzde açılır |

#### Aşama 2: Hafta 13–24 (1:1 hareketler, mağaza, güvenlik, ana hat genişleme/tahta)

| Hafta | İş | Çıktı / kanıt |
|---|---|---|
| 13–15 | `pardusm-hareket-v1` + 1:1 hareketler (`K4.03`–`K4.04`) + `ext-session-lock` (`K4.05`, `GL1.01`) | QEMU video (`GL6.01`) + 60 fps ölçümü |
| 15–17 | Birleşik Ayarlar (`U1.04`, `GL7.01`), Pardus Mağaza (`MS1.10`, `U1.06`), Türkçe klavye (`E3.01`, `E22.01`) | `SY5` ve `SY6.09` QEMU senaryoları |
| 17–19 | Güvenlik derinleştirmesi: `USBGuard` (`E5.07`), ince izinler (`G1.09`), anahtar/Passkey (`MS1.20`), `Q1.11` | `systemd-analyze security` < 3.0, bypass testleri yeşil |
| 19–21 | Çoklu ana hat genişleme: Halium iskelet temizliği (`A3.10`), çoklu SoC çekirdek matrisi (`A3.02`), `U-Boot`/`lk2nd` (`A3.03`), `libcamera` SoftISP (`A3.04`), 2. ana hat aile (`A2.21`/`A2.25`) | `sdm845` 3 model + 2. ana hat aile CI'da derlenir; SoftISP kamera ve `venus` video doğrulaması (C) |
| 21–23 | Akıllı tahta `amd64` UEFI imaj (`T1.02`), sınav/sınıf kipi (`T1.06`, `T1.09`), QR kurulum (`T1.12`) | 1920×1080 tam senaryo + sınıf pilotu hazırlığı |
| 23–24 | 7 gün kesintisiz dayanıklılık (`E12.03`), Android geçiş yardımcısı (`E8.01`), WebUSB (`E15.02`), başarım panosu (`E12.07`) | M2–M5 kapanış raporu ve halka açık önizleme değerlendirmesi |

### DR5. Ayrıntılı tasarımlar

#### DR5.1 Cihaz tanımı şeması (`CK1.03`) — `sdm845.conf` ile uyumlu örnek

```yaml
# cihazlar/oneplus-enchilada/cihaz.yaml
sema_surumu: 1
kimlik: oneplus-enchilada
ad: "OnePlus 6"
aile: sdm845
uyumlu: "oneplus,enchilada"   # /proc/device-tree/compatible birincil dizesi
destek: deneysel              # deneysel | gunluk | altin | emekli
eol: null                     # destek bitiş tarihi (YYYY-AA-GG) veya null

cekirdek:
  paket: linux-image-pardusm-sdm845
  ek: config/cekirdek/sdm845.ek
  dtb: qcom/sdm845-oneplus-enchilada.dtb

acilis:
  bicim: android-bootimg      # android-bootimg | lk2nd | uboot | uefi
  surum: 0                    # sdm845.conf ile uyumlu (v0: DTB çekirdeğin sonuna eklenir)
  dtb_ekle: true
  sayfa: 4096
  taban: 0x00000000
  cekirdek_ofset: 0x8000
  ramdisk_ofset: 0x1000000
  ikincil_ofset: 0x0
  etiket_ofset: 0x100
  cmdline: "root=LABEL=pardusm-root rw quiet splash console=ttyMSM0,115200"
  ab: true
  araclar: [qbootctl]

ekran:
  tip: oled                   # oled | lcd (AOD yalnızca oled'de önerilir)
  cozunurluk: [1080, 2280]
  olcek: 2.5
  yenileme_hz: [60]
  koseler: 28                 # px, yuvarlak köşe yarıçapı
  centik: {x: 420, y: 0, gen: 240, yuk: 80}

dokunmatik: {donus: 0, avuc_reddi: true, kenar_olu_bolge: 6}
gpu: {surucu: freedreno, vulkan: turnip}
ses: {ucm: "sdm845/OnePlus6", arama_yolu: "q6voice", aec_profil: "mobil-varsayilan"}
kamera: {boru_hatti: "libcamera-softisp", sensorler: [imx519, imx376k, imx371]}
video: {v4l2_cozucu: "qcom-venus", kodekler: [h264, hevc, vp8, vp9]}
modem: {bicim: qmi-qrtr, cift_sim: true, ims: arastirilacak, ssr: true}
sensorler: {ivme_donusumu: "1,0,0;0,-1,0;0,0,1", yakinlik: true, isik: true}
haptik: {tip: lra, profil: "sdm845-varsayilan"}
usb: {pd: true, otg: true, dp_alt: false, bilesik_gadget: [ncm, mtp]}
guc:
  pil_kapasite_mah: 3300
  sarj_sinir_ma: 3000
  sarj_kesme_sysfs: "/sys/class/power_supply/battery/input_suspend"
  termal_profil: "sdm845-oneplus6"
firmware: {kaynak: droid-juicer}
bilinen_sorunlar:
  - "Kamera: libcamera SoftISP geliştirmesi sürüyor"
  - "Parmak izi: ana hat sürücüsü yok"
  - "VoLTE ve 112: gerçek cihazda henüz doğrulanmadı"
```

Doğrulama: JSON Schema (CI), alanların tamamı için birim testi; `pardusm-cihaz-uret` (`CK1.04`) tarafından üretilen
dosyalar (`sdm845.conf` / `boot.img` parametreleri, `hwdb`, UCM, termal, compositor ekran ayarı) altın dosyalarla
karşılaştırılır ve mevcut `pardusm-bootimg` çıktısıyla bit-bit eşleşmesi doğrulanır.

#### DR5.2 OTA protokolü (`S2`, `MS1.11`)

- **Sunucu:** salt statik dosyalar (CDN/üniversite aynası dostu; yerel LAN aynası `S2.10` aynı biçimi kullanır).
  `kanal/<kararlı|deneme|gece>/<aile>/dizin.json` (ayrık imza: `minisign`/OpenPGP, çevrimdışı kök anahtar zinciri `Ç1.05`),
  içinde sürüm, en düşük kaynak sürüm, geri alma koruma sayacı (`rollback_index`), tam imaj ve delta adresleri,
  SHA256, boyut, sürüm notları, aşamalı dağıtım yüzdesi, acil geri çekme bayrağı (`geri_cekildi`).
- **İstemci (`pardusm-guncelle` servisi):** `systemd` zamanlayıcısıyla denetler; ölçülü ağda ve pil < %30'da
  indirmez (ayarlanabilir); indirmeyi sürdürülebilir yapar (HTTP `Range`); imzayı, geri alma sayacını ve SHA256'yı
  doğrular; etkin olmayan yuvaya yazar; "bir kez dene" işaretler; yeniden başlatmayı kullanıcıya bırakır
  (gece kipi isteğe bağlı).
- **Sağlık denetimi ve bootloop koruması:** açılıştan sonra 5 dk içinde kabuk hazır + ağ + (telefonsa) modem; geçerse
  yuva kalıcı, geçmezse veya art arda 3 açılış başarısız olursa (`S3.04`) önceki yuvaya otomatik dönüş ve kullanıcıya bildirim.
- **Aşamalı dağıtım:** cihaz kimliğinden yerel türetilmiş (sunucuya gönderilmeyen) sayı ile %1 → %10 → %50 → %100 (`Ç1.12`).
- **Gizlilik:** sunucuya yalnızca statik dosya isteği gider; cihaz kimliği, seri numarası, telemetri yok.
- **Test:** QEMU'da A/B, rastgele güç kesilmesi (`E12.02`), bozuk imza reddi, sürüm düşürme saldırısı reddi, geri çekme.

#### DR5.3 Pardus Mağaza (`MS1.10`, `U1.06`)

- Kaynaklar: Pardus Mobil Flatpak deposu (imzalı, kendi chroot/CI derlememiz) + isteğe bağlı Flathub
  (kullanıcı açar); sistem bileşenleri mağazada görünmez (OTA ile gelir).
- Her uygulama için: mobil uyum etiketi (360 px, dokunma ≥ 48 px; otomatik CI testi `E11.05`), izinler
  (portallar, ağ, dosya/fotoğraf kapsamı) kurulumdan önce sade Türkçe gösterilir, yaş/okul profili etiketi, kaynak kodu ve lisans bağlantısı.
- "Pardus onaylı" etiketi: kaynaktan derlenmiş, gözden geçirilmiş, izinleri gerekçeli, izleyici yok.
- Güvenlik iptal listesi (`G1.12`): imzalı dizinde zararlı olduğu kanıtlanan paketler şeffaf gerekçeyle işaretlenir ve kullanıcı uyarılır.
- Okul kipi: yönetici listesi dışındaki uygulamalar kurulamaz (`E10.02`, `T1.07`); yerel LAN önbelleğinden çevrimdışı kurulum.
- Güncellemeler arka planda, ölçülü ağda bekler; tek dokunuşla önceki sürüme geri alma (`flatpak update --commit`).

#### DR5.4 Bildirim sunucusu (`K2.01`) ve çekmece (`K2.02`)

- Belirtim: `org.freedesktop.Notifications` 1.2: eylemler, gövde biçimlendirmesi, simge/görsel,
  aciliyet, kalıcılık; ek: bildirim kanalları, sessiz öncelik, satır içi yanıt (`x-pardusm-inline-reply`),
  uygulama/konuşma gruplaması, "sonra hatırlat" ve 24 saatlik geçmiş (`K2.16`).
- Süreç: kabukta ayrı süreç (`--bildirim`), D-Bus adını alır; geçmiş şifreli veri bölümünde, temizlenebilir.
- Kilit ekranında: gizlilik ayarına göre (tam / yalnızca uygulama adı / hiç; `G1.05`).
- Rahatsız etme ve odaklanma (`K2.17`): zaman/takvim çizelgesi, istisnalar (yıldızlı kişiler, alarmlar, AFAD acil uyarıları `E1.07` her zaman geçer).
- Çekmece: üst durum çubuğundan (`GL2.04`) yaylı aşağı çekme; üstte hızlı ayarlar ve MPRIS medya kartı, altta bildirimler; kartı
  yana atarak kapatma (yay), uzun basınca uygulama/kanal bildirim ayarı.
- Test: QEMU'da `notify-send` ile aciliyet, eylem, satır içi yanıt, geçmiş ve kilit ekranı gizliliği senaryoları.

#### DR5.5 Hızlı ayarlar (`K2.03`)

- Her kutu bir D-Bus servisine bağlı: `NetworkManager` (Wi-Fi, mobil veri, sıcak nokta, VPN, uçak), `BlueZ`,
  `geoclue`/portal (konum), `feedbackd` (sessiz/titreşim), `iio-sensor-proxy` + compositor
  (döndürme kilidi, gece ışığı, karanlık tema), `logind`/`backlight` (parlaklık), `PipeWire` (ses ve çıkış seçici `SY4.19`), el feneri (LED sınıfı).
- Dokun = aç/kapa, uzun bas = ayrıntı alt sayfası (ör. Wi-Fi ağları, Bluetooth aygıtları, ses çıkışları kabuk içinde).
- Kilit ekranı politikası (`K2.15`): kilitliyken uçak kipi, mobil veri kapatma, sıcak nokta ve konum kapatma PIN gerektirir.
- Durum değişimleri D-Bus `PropertiesChanged` sinyalleriyle (yoklama yok); kutu sırası kullanıcıyla düzenlenebilir.

#### DR5.6 Son uygulamalar (`K3.01`)

- Kaynak: `wlr-foreign-toplevel` (liste) + `ext-image-copy-capture` / `wlr-screencopy` (kart görüntüsü;
  uygulama arka plana geçerken son kare saklanır; hassas yüzeyler `E5.09` bulanıklaştırılır).
- Ayrı süreç (`--son`), `overlay` katmanı; gezinme çubuğunda sürükle-bırak ile açılır
  (`hareket::Niyet::SonUygulamalar`).
- Kartlar yatay, yay fizikli kaydırma; yukarı atınca `close`; dokununca `activate`; bölünmüş ekran (`K3.06`) eylemi ve "Tümünü kapat".
- Kendi compositor'ümüzde (`K4.04`) kartlar canlı pencerelerin kendisi olur (`pardusm-hareket-v1` sahnesi).

#### DR5.7 Compositor (`K4`)

- `wlroots` 0.18 sahne grafiği (`wlr_scene`), tek çıktı öncelikli + harici ekran masaüstü kipi (`K4.07`); çıktı döndürme, yenileme hızı ve çentik/ölçek `cihaz.yaml` tanımından; `layer-shell` katmanları; `xdg-activation` ile odak hırsızlığına karşı koruma.
- Çizim ve pil: tam ekran video/oyun için doğrudan tarama (`direct scanout`), kısmi yeniden çizim (damage tracking), `linux-drm-syncobj-v1` (explicit sync) ve renk/gece ışığı/Daltonizm gölgelendiricileri (`K4.10`–`K4.11`).
- Güvenlik: kabuk süreçleri compositor tarafından başlatılır ve ayrıcalıklı protokoller (`pardusm-hareket-v1`,
  `ext-session-lock`, `foreign-toplevel` yönetimi) yalnızca onlara açılır (`WAYLAND_SOCKET` ile); Flatpak uygulamaları `wp-security-context-v1` ile damgalanır (`K4.12`).
- Hareket: kenar dokunuşu `pardusm_kenar_v1`'e (alt kenar + sol/sağ kenar geri `K3.07`); sahne durumu çift tamponlu.
- Çökme kurtarma: compositor çökerse `systemd` yeniden başlatır; kilit ekranı `ext-session-lock`
  sayesinde yeniden kilitli açılır; açık uygulamalar kaybedilir (Wayland sınırı; belgelenir).
- Test: QEMU'da Pixman ile, birim testleri (sahne yerleşimi), protokol uyumluluk ve `presentation-time` kare süresi testleri.

#### DR5.8 İmaj aracı karar ölçütleri (`S1.03`)

| Ölçüt | Ağırlık | Soru |
|---|---|---|
| Pardus 25'te paketli mi | yüksek | dış bağımlılık gerekir mi |
| A/B ve geri dönüş | yüksek | yuva yönetimi ve bootloop geri dönüşü yerleşik mi |
| Delta güncelleme | orta | indirme boyutu (< 200 MB hedefi) |
| İmza ve doğrulama | yüksek | `dm-verity` / imzalı paket / geri alma sayacı |
| Android `boot.img`, `lk2nd`, `U-Boot` ve `UEFI` | yüksek | Qualcomm, ARM64 ve `amd64` önyükleyicileriyle uyum |
| Salt okunur `dm-verity` + `systemd-sysext` | orta | geliştirici/kurum uzantı esnekliği |
| Kurtarma, uzantı (`sysext`) ve fabrika ayarı | orta | ayrı şifreli veri bölümü ve kolay sıfırlama |
| Bakım ve topluluk | orta | uzun vade Debian/Pardus uyumu |

Adaylar: `systemd-sysupdate` + `systemd-repart`, `RAUC`, `OSTree`. Karar bir karşılaştırma raporuyla
(QEMU'da her birinin A/B + güç kesilmesi denemesi) proje sahibine sunulur.

#### DR5.9 Ana hat SoC aileleri ve cihaz getirme (Mainline Bringup) mimarisi (`A`, `A3`)

Tek bir ana hat Linux çekirdeği, her SoC ailesindeki onlarca telefon ve tableti çalıştırır:

| Öncelik | SoC ailesi | Örnek cihazlar | GPU (Mesa) | Ses / Modem | Önyükleyici | Ana hat olgunluğu |
|---|---|---|---|---|---|---|
| 1 (Öncü) | Qualcomm `sdm845` | OnePlus 6/6T, Poco F1, Shift6mq | `freedreno` / `turnip` | `q6dsp` UCM2 / QRTR-QMI | `boot.img` → `U-Boot` | çok yüksek (günlük aday) |
| 2 | Qualcomm `sm7225` / `qcm6490` | Fairphone 4, Fairphone 5, Shiftphone 8 | `freedreno` / `turnip` | `q6dsp`/`AudioReach` / QRTR | `boot.img` / `U-Boot` | yüksek (5G, uzun ömür) |
| 3 | Qualcomm `sm8150` / `sm8250` | OnePlus 7/8, Poco F3 (`alioth`), Xiaomi Pad 5 (`nabu`) | `freedreno` / `turnip` | `q6dsp` UCM2 / QRTR | `boot.img` / `U-Boot` | yüksek (özellikle tablet) |
| 4 | Qualcomm `sm7125` / `msm8953` | Redmi Note 9S/Pro (`miatoll`), Redmi Note 4 (`mido`) | `freedreno` / `turnip` | `q6dsp` / QRTR-SMD | `boot.img` / `lk2nd` | orta-yüksek (TR'de çok yaygın) |
| 5 | Rockchip `rk3399s` / `rk3566` / `rk3588`, `imx8mq` | PinePhone Pro, PineTab 2, Librem 5 | `panfrost` / `etnaviv` | I2S / USB-AT/QMI | `U-Boot` | yüksek (tam özgür donanım) |
| 6 | x86_64 (`amd64`) | Okul akıllı tahtaları (ETAP), x86 tabletler | `intel` / `amdgpu` | HDA / SOF | `UEFI` (`systemd-boot`) | tam (standart Pardus çekirdeği) |

> **Kapsam dışı SoC notu:** MediaTek telefon SoC'leri (Helio / Dimensity) ve kilidi açılamayan
> önyükleyicili cihazlar, eksik yukarı akış sürücüleri ve kapalı önyükleme zinciri nedeniyle
> ana hat telefon hedefinin dışındadır (bkz. `0.3`). Yeni Android 12+ (`boot` v3/v4, GKI 2.0)
> Qualcomm cihazlarında Android `vendor_boot` / `vendor_dlkm` modül yığını kullanılmaz; ana hat
> çekirdek `U-Boot`/`lk2nd` veya doğrudan kendi initramfs'imizle masaüstü Linux düzeninde açılır.

**8 aşamalı Mainline Bringup (cihaz getirme) hattı (`A3.01`):**
1. **Aygıt ağacı ve ilk açılış:** stok DT/panel verisinden `.dts` üretimi, `dtbs_check` doğrulaması, seri konsol (UART) / `ramoops` / USB ağı (`172.16.42.1`) ile çekirdek açılışı.
2. **Ekran ve dokunmatik:** MIPI-DSI panel sürücüsü, `backlight`, dokunmatik eksen/avuç reddi (`CK1.05`–`CK1.06`) ve Mesa 60 fps compositor.
3. **Pil, şarj ve termal:** `fuel gauge`, `%80` şarj kesme sysfs yolu, termal bölge haritası (`CK1.10`, `CK1.15`).
4. **Firmware, Wi-Fi ve Bluetooth:** `droid-juicer` kuralları (`A3.07`) + `ath10k`/`ath11k` + `hci_qca`.
5. **Ses ve modem:** `ALSA UCM2` + `q6voice`/WirePlumber arama yönlendirmesi + `rmtfs`/QRTR/`ModemManager` + 464XLAT + Türk APN'leri (`A3.05`).
6. **Derin uyku:** `s2idle` + `RPMh` + `wakeup_sources` ayarı (`< %1 / saat`, `> %95` uyku: `A3.06`).
7. **Kamera ve donanım video:** `CAMSS` + `libcamera` `SoftISP` (`A3.04`) ve `qcom-venus`/`iris` `V4L2` (`E16.08`).
8. **Paketleme ve yukarı akış:** `cihaz.yaml` (`DR5.1`) + altın testler + CI imaj matrisi (`A3.02`) + yamaların Linux/postmarketOS/Mobian'a gönderilmesi (`A3.08`).

#### DR5.10 Güvenlik, anahtar yönetimi ve BFU/AFU mimarisi (`G1`, `E5`, `MS1.20`)

- **Açılış zinciri:** önyükleyici (cihazın izin verdiği ölçüde kendi AVB2 anahtarlarımızla: `G1.03`) → imzalı çekirdek/initramfs → `dm-verity` salt okunur `/usr` (`S1.04`) → ayrı LUKS2 + `fscrypt` v2 veri bölümü (`S1.05`, `E5.06`).
- **BFU (İlk Kilit Açılışından Önce) vs AFU (Açılıştan Sonra):**
  - *BFU:* sistem açılır; kilit ekranı (`--kilit`), modem (112 acil arama + gelen arama numarasız/kısıtlı + AFAD hücre yayını `E1.07`) ve alarmlar çalışır; kullanıcının mesajları, fotoğrafları, Wi-Fi parolaları ve uygulamaları `fscrypt` ile şifreli kalarak okunamaz; USB yalnızca şarj (`E5.07`).
  - *AFU:* kullanıcı PIN/parolasını girince anahtar çekirdek anahtarlığına yüklenir; bildirimler, eşitleme, parmak izi (`E18.03`) ve onaylı USB kipleri etkinleşir. Hareketsizlik süresi (ör. 48 saat) dolunca cihaz otomatik yeniden başlayıp BFU durumuna döner (`G1.11`).
- **Kimlik ve şifreler:** `org.freedesktop.secrets` + FIDO2/WebAuthn Passkeys (`MS1.20`) + ince portal izinleri (`G1.09`) + zorunlu derleyici sertleştirmesi (`G1.08`).
- **Test:** QEMU'da BFU/AFU geçişi, yanlış PIN kalıcı bekleme (`GL1.06`), kilitliyken USB/hızlı ayar reddi ve `Q1.11` güvenlik paketi.

#### DR5.11 Güç, termal ve bekleme (Doze) mimarisi (`MÇ1.02`, `S1.14`, `S1.15`, `E17`)

- **`< %1 / saat` bekleme hedefine ulaşma tasarımı:**
  1. Ekran kapanınca `wlr-output-power` DPMS + 30 sn sonra görünmeyen uygulamalar cgroupv2 `freezer` ile dondurulur (`S1.12`); yalnızca etkin arama, müzik, navigasyon ve kayıtlı UnifiedPush/aktarım istisnaları kalır.
  2. Ekran 10 dk kapalı kalınca `S1.14` derin bekleme (Doze) devreye girer: arka plan zamanlayıcıları (`systemd` `AccuracySec=`) saatlik bakım pencerelerinde birleştirilir, gereksiz ağ yoklamaları kesilir.
  3. Çekirdek `s2idle` derin uykusuna geçer (`> %95` süre); yalnızca modem gelen arama/SMS/AFAD, güç düğmesi, RTC alarmı ve şarj takma uyanma kaynağı olarak izinli kalır (`MÇ1.17`).
- **Termal yönetim (`S1.15`, `CK1.15`):** 4 kademeli politika (Normal < 38 °C cilt → Hafif kısma 38–42 °C: 60 Hz + şarj yavaşlatma → Ağır kısma 42–46 °C: CPU/GPU/parlaklık sınırı + video kaydı uyarısı → Acil > 48 °C: şarj kesme ve güvenli kapatma).
- **Pil ömrü:** `%80` şarj sınırı ve gece akıllı şarj (`E17.01`); `E17.04` ile en çok uyandıran süreçler kullanıcıya şeffaf gösterilir.

#### DR5.12 Ses ve medya boru hattı mimarisi (`MÇ1.08`, `MS1.17`, `E16.08`, `E21`)

- **Tek ses sunucusu:** PipeWire + WirePlumber (`ALSA UCM2` `CK1.07` ve `q6dsp`/`AudioReach` üzerinde tek saf ses yığını; PulseAudio köprüsü yok).
- **Mobil ses odağı öncelik sırası:** Acil uyarı (AFAD, sessizi aşar) > Gelen/süren telefon araması > Alarm > Yol tarifi/erişilebilirlik TTS (medyayı %25'e kısar / ducking) > Medya > Bildirim.
- **Bağımsız akış sesleri:** Zil, Medya, Arama, Alarm, Bildirim ayrı düzeylerde saklanır; kablolu/Bluetooth kulaklık çıkınca medya otomatik duraklatılır; yüksek ses uyarısı (AB/TR standardı) verilir.
- **Arama sesi:** `q6voice`/UCM profil değişimi + PipeWire WebRTC AEC/AGC/NS (`E1.09`) + Bluetooth HFP geniş bant (`mSBC`/`LC3`: `E21.05`).
- **Donanım video:** `V4L2` (`venus`/`iris` `E16.08`) → `dma-buf` → compositor doğrudan tarama (`K4.10`): 1080p/4K oynatmada minimum CPU/GPU ısınması.

#### DR5.13 Ağ, telefon ve Türkiye operatör/acil durum mimarisi (`MS1.01`–`MS1.04`, `MS1.18`, `E1`, `E9`)

- **IPv6-only mobil veri uyumu:** Modern 4G/5G operatör APN'lerinde IPv4 adresi verilmediğinde `NetworkManager` + `clatd` (464XLAT) otomatik devreye girer (`MS1.18`); böylece tüm IPv4 uygulamalar ve VPN'ler kesintisiz çalışır.
- **Radyo güvenliği:** Varsayılan olarak 2G'yi kapatma seçeneği (IMSI-catcher / şifresiz GSM saldırılarına karşı; acil aramada gerektiğinde otomatik geçici izin), DNS-over-TLS (`E5.04`), VPN kill-switch (`G1.10`) ve captive portal yalıtımı (`MS1.19`).
- **Türkiye operatör profilleri (`E9.03`):** Turkcell, Vodafone TR ve Türk Telekom için doğrulanmış APN, MMS, IPv6/IPv4v6, VoLTE/IMS ve Wi-Fi `TR` düzenleme alanı (`E9.07`).
- **Acil durum (`E1.07`, `E1.08`, `E18.01`):** Hücre yayını (Cell Broadcast) kanalları (4370/4371/4383 vb. afet kanalları) BFU kilitli ve rahatsız etme kipinde bile tam ekran + yüksek ses + flaşla çalışır; 112 aramasında AML konum paketi ve 5× güç tuşu Acil SOS operatör/mevzuat doğrulamasıyla (`Y1.19`) açılır; gerçek 112 asla test amaçlı aranmaz (`CIHAZLAR.md`).

#### DR5.14 Birleşik kurulum, kurtarma ve geri dönüş mimarisi (`pardusm-kur`: `E15`, `S3`)

- **Tek denetlenmiş çekirdek (Rust):** `pardusm-kur-cekirdek` kütüphanesi fastboot/USB/SD-yazma protokolünü, model algılamayı (`fastboot getvar product` + `cihaz.yaml`), GPG/minisign + SHA256 doğrulamasını, A/B yuva mantığını ve `flash-phone.sh`'nin tüm 18 güvenlik denetimini tek yerde uygular (`GL8.05`).
- **Arayüzler:** Windows grafik kurucu + WinUSB sürücü yardımcısı (`E15.01`), Pardus/Linux grafik kurucu ve macOS CLI (`E15.03`), kurulumsuz WebUSB tarayıcı sayfası (`E15.02`, aynı manifest + imza doğrulamasıyla).
- **Yazma öncesi zorunlu kilit denetimleri:** (1) pil ≥ %50, (2) önyükleyici kilidi açık, (3) cihaz kodu ↔ imaj tam eşleşmesi, (4) imza/SHA256 bütünlüğü, (5) veri silineceğine dair açık kullanıcı onayı.
- **Kurtarma (`S3.01`, `S3.03`, `S3.04`):** `pardusm-kur --kurtar` geçici kurtarma imajını belleğe önyükler (`fastboot boot`), veriyi yedekler veya Android stok imajına (`E15.06`) güvenli dönüş sağlar.

#### DR5.15 Çoklu profil, okul (ETAP/MDM) ve yakınsama mimarisi (`MS1.25`, `E10`, `T`, `E7`)

- **Profiller:** Kişisel (varsayılan) · İş profili (ayrı şifreli alan, tek dokunuşla duraklatma, iş rozeti, kurumsal VPN/sertifika yalnızca bu profilde) · Çocuk profili (ebeveyn PIN'i, süre sınırı, izinli mağaza) · Misafir (oturum bitince silinir).
- **Okul ve ETAP (`T1.06`–`T1.13`):** Hoş Geldin'de QR ile sıfır-dokunuş kayıt (`SY2.10`) → MEB Fatih/okul Wi-Fi + yerel LAN OTA/Flatpak aynası (`S2.10`) + imzalı MDM profili (`E10.02`); sınav kipinde ağ beyaz listesi, USB engeli ve oturum sonu otomatik temizleme.
- **Yakınsama (`E7.01`):** Telefon harici ekrana (USB-C DP Alt Mode) bağlandığında `pardusm-compositor` ikinci çıktıda masaüstü görev çubuğunu ve pencere yöneticisini açar; telefon ekranı isteğe bağlı dokunmatik yüzey ve ekran klavyesi olarak çalışır; aynı uygulamalar veri kaybı olmadan pencere kipine geçer.

#### DR5.16 OEM / BSP arayüz ve sürüm sözleşmesi (`CK2`, `0.5`)

Üretici veya bağımsız cihaz bakımcısı **yalnızca 1–2. katmanı** teslim eder; 3–6. katman tek genel
rootfs olarak değişmeden kurulur:

| Katman / Bileşen | Sağlayan | Zorunlu arayüz / içerik | Yasak / sınır |
|---|---|---|---|
| `cihaz.yaml` (`DR5.1`) | OEM / bakımcı | Şema v1 doğrulamalı ekran, dokunmatik, UCM2, kamera, termal, şarj, bilinen sorunlar | 3–6. katman paket adı/davranışı ezilemez |
| Ana hat çekirdek + `.dtb` | OEM / bakımcı | LTS 6.x+, `dtbs_check` temiz, `PSI`/`MGLRU`/`dm-verity`/`nftables`/cgroupv2 açık | Kapalı blob / eski Android KMI köprüsü yok (`H1.04`) |
| Firmware politikası | OEM / bakımcı | `droid-juicer` tanımı veya özgür `linux-firmware` listesi + SHA256 | İmajda yeniden dağıtımı yasak kapalı firmware yok |
| Açılış / kurtarma | OEM / bakımcı | `U-Boot`/`lk2nd`/UEFI BLS veya `boot.img` parametreleri; A/B bayrağı ve kurtarma kipi | Üretimde açık `kexec` / varsayılan açık SSH yok |
| Ek yapılandırma / uzantı | OEM (gerekirse) | Yalnızca imzalı `systemd-sysext` / `confext` (`S2.11`) | Rootfs ikilisi yamalanamaz; OTA ayrımı bozulmaz |

- **Uyum kapısı:** Yeni her OEM/BSP teslimi `CK2.01` taramasını, `Q1.11` güvenlik tabanını ve `S3.05`
  donanım tanılama kontrolünü geçmeden "Pardus Mobil uyumlu" (`E13.01`) etiketi almaz.

#### DR5.17 `x86_64` hızlı doğrulama ve çapraz mimari geliştirme kulvarı (`A4`, `A2.27`)

- **Amaç:** Telefon donanımı (`(C)`) beklemeden 3–6. katmanların tamamını (kabuk, compositor, bildirim,
  hızlı ayarlar, OTA, `dm-verity`, `UKI`/TPM2, mağaza, akıllı tahta) hızlı geliştirme döngüsüyle doğrulamak.
- **İki `x86_64` hedefi:**
  1. `qemu-amd64`: KVM hızlandırmalı geliştirici ve CI duman/ekran testi (`qemu-ekran.sh`, `qemu-tahta.sh`).
  2. `amd64-uefi`: GPT + 512 MB ESP + `systemd-boot` + `OVMF` CI açılış denetimi (`qemu-uefi-test.sh`),
     gerçek x86 tablet, 2'si-1 arada ve okul akıllı tahtalarına kurulabilir referans imaj.
- **Eşitlik kuralı:** `x86_64`'te geçen her özellik `uygulamalar/` ve `paketler/` düzeyinde tek kaynaktır;
  `arm64` chroot derlemesi (`Denetim` `uygulamalar-arm64`) ve `sdm845` imajı aynı CI hattında doğrulanır.

#### DR5.18 Kamu / savunma yüksek güvence profili, uzaktan tasdik ve PQC mimarisi (`E27`)

- **Katmanlı profil yaklaşımı:** Standart bireysel kullanıcı imajı ile kurumsal/kamu imajı **aynı ikilileri** taşır; fark yalnızca imzalı `systemd-confext` (`S2.11`) ve MDM politika profilidir (`pardusm-profil-kamu`).
- **Sıkı güvenlik tabanı:** `W^X` zorlaması (tarayıcıda JIT kapalı), `init_on_free=1`, varsayılan kapalı BT/NFC/Wi-Fi Direct, zorunlu Always-On WireGuard/IPsec VPN + kill-switch, zorunlu DoT, sıkı `USBGuard` cihaz beyaz listesi, `journald` FSS mühürlü denetim günlüğü (`E30.02`).
- **Uzaktan tasdik (`E27.03`):** Önyükleme sırasında `UKI` + `dm-verity` kök özeti + politika özeti donanım PCR'larına (`TPM 2.0` / `OP-TEE` `fTPM`) ölçülür; kurumsal VPN veya e-posta bağlantısında cihaz bu kriptografik tasdik kanıtını (DICE/TPM quote) sunmadan ağa kabul edilmez.
- **Kriptografik çeviklik ve PQC (`E27.04`):** OTA dizin imzaları hibrit `Ed25519 + ML-DSA` doğrulamasını destekleyecek biçimde sürümlü zarf (`sig_v2`) kullanır; TLS 1.3 ve VPN tünellerinde hibrit `X25519 + ML-KEM-768` anahtar değişimine geçiş izlenir.
- **Mevzuat eşlemesi (`E27.02`):** Common Criteria MDFPP, CB DDO BİGR, ISO 27001, KVKK ve AB CRA maddeleri her sürümde otomatik denetim raporuyla (`Q1.11`, `pardusm-tani --health`) ilişkilendirilir.

#### DR5.19 Afet / şebekesiz haberleşme (Off-Grid Mesh) ve acil dayanıklılık mimarisi (`E29`)

- **Çok katmanlı acil iletişim:** GSM/4G şebekesi varsa standart 112 + AML (`E1.08`) ve AFAD hücre yayını (`E1.07`, BFU kilitliyken bile tam ekran); şebeke çökerse otomatik olarak **Şebekesiz Afet Kipi (`E29.01`)** devreye alınabilir.
- **Açık şebekesiz protokoller:** Telefonlar arası kısa/orta menzil için Wi-Fi Direct ve BLE Mesh rölesi; uzun menzil (kilometreler) için USB-C veya Bluetooth üzerinden harici açık kaynak **LoRa (Meshtastic / Reticulum)** alıcı-verici desteği. Tüm paketler imzalı, konum isteğe bağlı, yayın fırtınasını önleyen TTL/hız sınırlı.
- **≥ 72 saat Afet Kipi (`E29.02`):** Tek dokunuşla modem veri/BT/arka plan senkronizasyonu kapatılır, ekran OLED siyah-beyaz + düşük parlaklık + 60 Hz'e çekilir, yalnızca acil araçlar (SMS/arama, Mesh SOS, çevrimdışı toplanma haritası, yüksek sesli düdük, mors feneri, tıbbi bilgi kartı) açık kalır.

#### DR5.20 Gizlilik öncelikli cihaz-içi yapay zekâ (`pardusm-yz-servisi`) mimarisi (`E31`)

- **Sıfır bulut ve açık rıza kuralı:** Sistem varsayılan olarak hiçbir YZ modeli kurulu veya etkin gelmez (`opt-in`). Kullanıcı Pardus Mağaza'dan yalnızca istediği açık ağırlıklı Türkçe dil/konuşma paketini (`E31.02`: Piper TTS, Whisper/Vosk STT, OCR, özetleyici) indirir.
- **Tam sistem yalıtımı:** `pardusm-yz-servisi` `systemd` altında `PrivateNetwork=yes`, `ProtectSystem=strict`, `ProtectHome=read-only` (yalnızca açık portal/D-Bus üzerinden iletilen tekil metin/ses arabelleği) ve `MemoryMax=` / `CPUQuota=` sınırlarıyla çalışır.
- **Donanım ve pil farkındalığı:** Pil < %25 veya termal kademe ≥ 2 (`DR5.11`) olduğunda ağır çıkarım görevleri otomatik duraklatılır; destekleyen SoC'lerde ana hat Vulkan compute veya NPU sürücüleri (`E31.03`) kullanılır.

## Zaman çizelgesi ve kilometre taşları

Süreler **tek çekirdek geliştirici + yapay zekâ desteği** ile **kurumsal çekirdek ekip (6–8 mühendis)** için gerçekçi karşılaştırmalı aralıklardır (ayrıntılı ekip/bütçe ve iş paketi kırılımı: [`PROJE-TASLAGI.md`](PROJE-TASLAGI.md)).

| Taş | İçerik | Ön koşul | Çıkış ölçütü | Tek geliştirici | Kurumsal ekip (6–8 kişi) |
|---|---|---|---|---|---|
| M0 | Kabuk 0.6 + QEMU doğrulaması (`GL3.04`, bildirim, son uygulamalar, fuzzing); kendi `sdm845` ana hat çekirdeği derlemesi | — | 05–10 ekranları yeşil; `K1.01`–`K1.07` `[x]` | günler | günler |
| M0.5 | `x86_64` hızlı doğrulama kulvarı (`A4`): `qemu-amd64` (CI `49773691546` yeşil) + `amd64-uefi` (`OVMF`/`systemd-boot`/GPT) CI yeşil, geliştirici VM akışı | M0 | `A2.27` + `A4.01`–`A4.05` yeşil | 3–7 gün | 3–5 gün |
| M1 | **OnePlus 6'da ilk açılış** (`A2.04`) ve temel telefon işlevleri (`A2.05`–`A2.07`, `A2.12`) | (C) cihaz | arama + SMS + mobil veri + Wi-Fi + ses (C) | 2–6 hafta | 2–3 hafta |
| M2 | Kabuk G1–G2 (bildirim, hızlı ayarlar, gelen arama, 112/tıbbi kart, karartma, son uygulamalar, ses odağı) | M0 | `SY4.06`–`SY4.10` QEMU + 1 hafta günlük test | 1–2 ay | 3–5 hafta |
| M3 | İmaj tabanlı sistem, `dm-verity`, A/B OTA, bootloop koruması ve kurtarma (`S1`–`S3`) | (K) `S1.03` | 100× güç kesilmesi (`E12.02`) + 3× bootloop testi %100 | 2–3 ay | 4–6 hafta |
| M4 | **Ana hat genişleme 1:** `sdm845` 3 model (`A2.15`), `cihaz.yaml`, `U-Boot`/`lk2nd`, `libcamera` SoftISP, `venus` video, 2. ana hat SoC (`sm7225`/`sm8250`) | M1, (C) | 2 SoC ailesinde günlük kullanım + SoftISP kamera + donanım video | 2–4 ay | 6–8 hafta |
| M5 | Kendi compositor'ümüz (`K4`, saf DRM/KMS + Mesa) + 1:1 hareketler + `ext-session-lock` + direct scanout | M2 | 60 fps, < %1 kaçan kare, < 50 ms gecikme (`DR2`) | 3–6 ay | 2–3 ay |
| M6 | **Mainline Bringup fabrikası & Kamu/Afet paketi:** çoklu SoC çekirdek matrisi (`A3.02`), cihaz laboratuvarı (`Q1.02`), `E27` yüksek güvence profili, `E29` afet kipi, 5+ SoC ailesi | M4 | 5+ ana hat SoC ailesi laboratuvarda açılır; kamu/akademik pilotlar başlar (`E32.03`) | 3–6 ay | 2–3 ay |
| M7 | *(İkincil)* Büyük ekran / tabletli sınıf / kiosk kipi (`T`, ETAP yerine geçmeden ortak bileşen: `T1.11`) | M2 | isteğe bağlı okul pilotu veya ETAP bileşen paylaşımı raporu | talep oldukça | 4–6 hafta (paralel) |
| M8 | **1.0 Sürümü (GA):** bağımsız güvenlik denetimi (`G1.07`), yayımlanmış depo, Windows/WebUSB kurucu, `E32.05` onay kapısı, 10+ "günlük/altın" ana hat cihaz | hepsi | `DR2` tüm hedefleri yeşil; 7 gün kesintisiz test (`E12.03`); pilot raporları | 12–18 ay | 9–12 ay |

**Kritik yol:** M1 (OnePlus 6'da ilk açılış ve temel telefon işlevleri). Kabuk ve sistem
tabanı ne kadar iyi olursa olsun, gerçek bir telefonda arama ve mobil veri doğrulanmadan
"herkes kullanabilir" denemez. Öneri: M1'e öncelik.

## Riskler

| Risk | Olasılık | Etki | Önlem |
|---|---|---|---|
| OnePlus 6'da beklenmedik donanım sorunu | orta | yüksek | Mobian/postmarketOS topluluğu; Poco F1 / OnePlus 6T yedek (`A2.15`); USB ağıyla uzaktan tanı |
| Yeni telefonlarda ana hat kamera/ISP ve parmak izi sürücüsü eksikliği | yüksek | orta | `libcamera` `SoftISP` + GPU debayering (`A3.04`); parmak izi/kamera durumu cihaz kartında (`D1.07`) baştan dürüstçe yazılır |
| Üreticilerin yeni telefonlarda önyükleyici kilidi açmayı zorlaştırması | yüksek | yüksek | Açık/kilidi açılabilir donanım odağı (Fairphone 4/5, Pine64, Shiftphone, Pixel/OnePlus/Xiaomi ikinci el, x86 tahtalar: `E13.02`–`E13.03`) |
| 2G/3G kapanışı ve VoLTE/IMS operatör beyaz listesi | yüksek | yüksek | `MS1.04`/`A3.05` erken araştırma; cihaz kartında (`D1.07`) açık VoLTE/112 durumu; VoWiFi incelemesi |
| IPv6-only mobil ağlarda uygulamaların çalışmaması | yüksek | orta | `MS1.18` `clatd` (464XLAT) varsayılan kurulumu ve `Q1.09` ağ test senaryosu |
| Bekleme pil tüketiminin `< %1/saat` hedefine ulaşamaması | yüksek | yüksek | `DR5.11` derin uyku (`s2idle`/`RPMh`), `wakeup_sources` takibi, cgroup dondurma ve Doze (`S1.14`) |
| Ana hat çekirdek yama borcunun yeni LTS sürümlerinde birikmesi | orta | orta | Her yamayı yukarı akışa (`lore.kernel.org`) gönderme ilkesi (`MÇ1.22`, `A3.08`, `E20.01`) |
| Wayland / `wlroots` / Qt yukarı akış ABI kırılmaları | orta | orta | Pardus 25 sürüm sabitleme, `Ç1.10` ABI denetimi ve yukarı akışa yama gönderimi (`E20.02`) |
| İmza anahtarı kaybı veya tedarik zinciri ihlali | düşük | kritik | HSM/YubiKey çevrimdışı kök anahtar (`Ç1.05`, `DEPO-ANAHTARI.md`), SLSA ve tekrarlanabilir derleme (`Ç1.04`, `Ç1.11`) |
| Yasal / BTK IMEI / 112 AML / TCK arama kaydı uyumu | orta | yüksek | `Y1.19` hukuki inceleme; arama kaydı yok; 112 yalnızca operatör işbirliğiyle test edilir |
| Ad/marka sorunu | orta | yüksek | `Y1.01` kararı erken; karar verilene dek "resmî ürün değildir" uyarısı |
| Tek geliştirici yükü (otobüs faktörü) | yüksek | yüksek | açık süreç (`Y1.26`), `DEVAM-REHBERI.md`, küçük ve test edilmiş adımlar, üniversite/topluluk katılımı (`E14`) |
| Banka/kamu uygulamalarının çalışmaması (Play Integrity) | kesin | orta | baştan dürüst beyan; yalıtılmış PWA paketi (`E9.01`, `U1.09`) |
| OEM / BSP çatallanması ve rootfs'in cihazlara göre bozulması | orta | yüksek | `CK2.01` sürümlü BSP sözleşmesi (`DR5.16`), rootfs değiştirme yasağı, `systemd-sysext`/`confext` (`S2.11`) |
| Çekirdek-userland arasında gereksiz kapsayıcı/katman karmaşası | düşük | yüksek | `0.5` mimari kararı: `PID 1 = systemd` korunur; kapsayıcı yalnızca `Flatpak` (`MS1.10`) ve geliştirici ortamı (`S2.08`) |
| Uygulama ekosistemi boşluğu (geliştirici çekememe) | yüksek | yüksek | `E28.01` çoklu UI çerçevesi (Qt6/GTK4/Flutter/PWA), `E9.01` kamu PWA paketi, `E28.05` üniversite/TEKNOFEST programı ve isteğe bağlı yalıtılmış Waydroid (`E28.03`) |
| Kurumsal/kamu pilotunda sertifikasyon ve tedarik zinciri beklentisi | orta | yüksek | `E27.02` TSE/Common Criteria/BİGR uyum matrisi, `Ç1.11` SLSA+SBOM, `E27.05` hava boşluklu kurum hattı ve `E32.05` 1.0 onay kapısı |
| Afet anında şebeke kesintisi ve pil tükenmesi | orta | kritik | `E29.01` şebekesiz BLE/Wi-Fi Direct/LoRa Mesh SOS, `E29.02` ≥ 72 saat Afet Kipi ve BFU'da çalışan AFAD hücre yayını (`E1.07`) |

## Bekleyen kararlar (proje sahibi ve yöneticiler)

Planda `(K)` ile işaretli tüm açık karar maddeleri burada toplanır *(kapatılan kararlar: `H1.04` — 2026-12-15, Halium kapsam dışı bırakıldı, yalnızca ana hat Linux seçildi; `T1.11` — 2026-12-15, ETAP yerine geçilmeyecek, `T` ikincil hedef/ortak bileşen olarak düşürüldü)*:

1. **`Y1.01`** Proje adı ve marka (TÜBİTAK ULAKBİM ile resmî işbirliği mi, bağımsız ad + "Pardus tabanlı" mı).
2. **`S1.03`** İmaj ve A/B güncelleme aracı (`systemd-sysupdate` + `systemd-repart` vs `RAUC` vs `OSTree`; `DR5.8` karşılaştırma raporuyla).
3. **`S2.09`** `apt` / Flatpak deposu ve OTA güncelleme sunucusu yayın yeri (öneri: GitHub Pages + üniversite/ULAKNET aynası).
4. **`U1.11`** Varsayılan kamera uygulaması seçimi (`Megapixels` / `Snapshot` / özgün mobil kamera — `libcamera` `SoftISP` üstünde).
5. **`E11.04`** Kabuk eklenti politikası (öneri: güvenlik için üçüncü taraf kabuk eklentisi yok).
6. **`E32.01`–`E32.03`** Kurumsal sponsorluk, pilot kulvarı seçimi (Geliştirici / Kamu Yüksek Güvence / Eğitim Tablet), donanım test laboratuvarı ve çekirdek ekip bütçesi (ayrıntılar: [`PROJE-TASLAGI.md`](PROJE-TASLAGI.md)).
7. **Gerçek cihaza yazma zamanları** (`A2.04`–`A2.16`, yeni ana hat aileleri; her biri ayrı onay ve `docs/CIHAZLAR.md` süreciyle).
