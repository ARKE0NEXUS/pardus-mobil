# Pardus Mobil ana planı

**Madde sayısı (2026-12-15): 477 ana madde: 31 yapıldı, 13 doğrulanıyor, 433 yapılacak.** Cihaz aileleri,
Halium paketleri ve Halium cihazları için tanımlı alt madde şablonlarıyla toplam ≈ 950 iş kalemi (ekran envanteri SY ve Ayarlar alt sayfalarıyla).

Sürüm: 2026-12-15. Bu belge projenin bütün iş kollarını tek yerde toplar: neyi, hangi
sırayla, hangi ölçütle yapacağımızı. Ayrıntılı tasarımlar ayrı belgelerdedir
(`KABUK-TASARIM.md`, `KADEME4-HALIUM.md`, `ORTA-VADE.md`, `SIFRELEME.md`, `CIHAZLAR.md`);
bu plan onları birbirine bağlar ve eksiklerini kapatır.

Madde kimlikleri kalıcıdır (`H2.14`, `K3.07` …): commit iletilerinde, sorunlarda ve
`YOL_HARITASI.md`'de bunlarla anılır. Her maddenin işareti:

- `[x]` yapıldı ve doğrulandı (CI, QEMU ya da gerçek cihaz; kanıt yanında)
- `[~]` yazıldı, doğrulama sürüyor
- `[ ]` yapılmadı
- **(K)** proje sahibinin kararı gerekiyor · **(C)** gerçek cihaz gerekiyor ·
  **(S)** derleme sunucusu gerekiyor (GitHub'ın ücretsiz sunucuları yetmez)

---

## 0. Çerçeve

### 0.1 Ne yapıyoruz

Debian 13 / Pardus 25 tabanlı, telefon ve dokunmatik cihazlar için özgür bir işletim
sistemi: kendi kabuğu (C++ / Qt Widgets, QML yok), imaj tabanlı ve güvenli güncellenen
sistem, Türkçe öncelikli. Önce Linux meraklıları ve öğrenciler; banka uygulamaları ve
Google servisleri hedef değil (Play Integrity aşılamaz).

### 0.2 İki katlı donanım stratejisi

| | A katmanı: ana hat çekirdek ("altın cihazlar") | B katmanı: kendi Halium hattımız ("geniş uyum") |
|---|---|---|
| Çekirdek | ana hat Linux + topluluk yamaları (sdm845-mainline vb.) | cihazın kendi Android çekirdeği, Halium yapılandırmasıyla |
| Sürücüler | özgür (freedreno, ath10k, q6 ses …) | üreticinin kapalı sürücüleri, `libhybris` köprüsüyle |
| Cihaz sayısı | az (onlarca) | çok (Treble'lı yüzlerce model, aile aile) |
| Kalite / güvenlik | en yüksek; çekirdek güncel | çekirdek eski (4.x/5.x), üretici güncellemesine bağlı |
| Örnek | OnePlus 6/6T, Poco F1, Fairphone 4/5, PinePhone Pro, Librem 5 | Xiaomi Redmi Note 9S/Pro, Pixel 3a/4a, Samsung A serisi (kilit açılabilenler) |
| Pardus Mobil'de | Kademe 3, ilk cihaz OnePlus 6 | Kademe 4; bu belgedeki "H" bölümü |

İkisi aynı kök dosya sistemini, aynı kabuğu ve aynı uygulamaları paylaşır; fark yalnızca
"donanım uyum katmanı"ndadır (çekirdek, açılış imajı, sürücü köprüleri). Bu ayrım
belgenin her yerinde korunur: üst katmanlar hangi katmanda çalıştıklarını bilmez.

### 0.3 "Halium'u sıfırdan" ne demek (ve ne demek değil)

- **Demek değil:** `libhybris`, Android sistem kabı ya da bionic köprülerini baştan yazmak.
  Bunlar 10 yıllık, açık kaynak, birden çok dağıtımın (Ubuntu Touch, Droidian, Sailfish)
  ortak işidir; yeniden yazmak yıllar alır ve hiçbir şey kazandırmaz.
- **Demek:** Halium yığınının **her parçasını kaynağından, kendi araçlarımızla, kendi
  depomuzda** üretmek; bugünkü tek bağımlılığımızı (Droidian'ın derlenmiş paketleri ve
  eksik/bozuk kaynak paketleri; bkz. `eksik-kaynaklar.txt`) kaldırmak; bu bir tercih değil
  zorunluluk: CI 49542987770'de Droidian'ın **13 kaynak paketi** (`libhybris`, `libgbinder`,
  `libglibutil`, `libgbinder-radio`, `ofono`, `ofono-binder-plugin`, `bluebinder`, `gst-droid`,
  `nemo-gst-interfaces`, `sensorfw-qt6`, `audiosystem-passthrough`, `libwspcodec`,
  `parse-android-dynparts`) sağlaması tutmadığı ya da dizinde olmadığı için alınamadı; GPL
  gereği kaynağını veremediğimiz ikiliyi dağıtamayız; **tek genel sistem
  imajı + cihaz başına yalnızca çekirdek** modeline geçmek ve yeni cihaz eklemeyi bir
  tanım dosyasına indirmek ("bir günde port").
- **Bizim katkımız (özgün kısım):** Pardus araç zinciriyle tekrarlanabilir derleme; cihaz
  tanımından otomatik çekirdek/boot.img/uyum paketi; kendi compositor'ümüze **hwcomposer
  arka ucu** (Halium cihazlarında GPU ile çizim); PipeWire için Android ses köprüsü;
  QEMU + gerçek cihaz test laboratuvarı; Türkçe kurulum aracı.

### 0.4 İlkeler

1. Kanıt olmadan "çalışıyor" denmez: her `[x]` yanında CI numarası ya da cihaz sınaması.
2. Gerçek telefona yazmak, kimlik bilgisi ve yayımlama kararları proje sahibindedir.
3. Her paket kaynağından, internetsiz, Pardus 25 chroot'unda derlenir; kaynağı yayımlanır (GPL).
4. Compositor ile kabuk ayrı süreçler; kabuk istemcileri standart protokollerle konuşur.
5. Türkçe öncelikli; yerelleştirme, erişilebilirlik ve gizlilik baştan tasarıma girer.
6. Donanım uyum katmanı (A ya da B) üst katmanlara sızdırılmaz.

---

## Katmanlı mimari (özet)

Ayrıntı: [`MIMARI.md`](MIMARI.md). Altı katman, alttan üste: **1. Cihaz katmanı (CK)** her
cihaza ayrı · **2. Mobil çekirdek (MÇ)** ana hat ya da Halium · **3. Pardus Mobil Temel (S)**
Debian 13 / Pardus 25, imaj tabanlı · **4. Mobil servisler (MS)** telefon, SMS, Wi-Fi,
Bluetooth, kamera, mağaza, OTA · **5. Kabuk (K)** · **6. Uygulamalar (U)**. Cihaz farkı
yalnızca 1-2. katmanlardadır; 3-6. katmanlar her cihazda aynı ikililerdir. systemd (açılış ve
servisler) ile Wayland (ekran) birbirinin yerine geçmez; ikisi de kalır.

---

## CK. Cihaz katmanı (her cihaza ayrı)

- [x] CK1.01 Cihaz paketi düzeni: `paketler/pardusm-cihaz-<aile>` (qemu, sdm845, halium-miatoll).
- [x] CK1.02 sdm845 model tablosu (`sdm845.conf`) ve `pardusm-bootimg` (model başına boot.img).
- [ ] CK1.03 Tek cihaz tanımı biçimi `cihazlar/<kod>/cihaz.yaml` (MIMARI.md 1. bölümdeki alanlar)
  ve şema doğrulayıcı (CI adımı).
- [ ] CK1.04 Tanımdan üretici: boot.img parametreleri, hwdb kuralları (dokunmatik/sensör eksen
  dönüşümü), WirePlumber/UCM ayarları, compositor ekran ayarı (ölçek, köşe maskesi), modem ayarı.
- [ ] CK1.05 Ekran: panel çözünürlüğü, ölçek, yuvarlak köşe ve çentik maskesi kabuğa iletilir
  (durum çubuğu çentiğe göre yerleşir).
- [ ] CK1.06 Dokunmatik: eksen/dönüş kalibrasyonu, avuç reddi, kenar ölü bölge (gezinme çubuğu için).
- [ ] CK1.07 Ses: cihaz başına ALSA UCM profili; arama sırasında kulaklık/hoparlör/ahize geçişi.
- [ ] CK1.08 Kamera: libcamera IPA ayar dosyaları; ön/arka sensör tanımı.
- [ ] CK1.09 Modem: QMI/QRTR ayarları, IMS/VoLTE durumu, cihaz özel tuhaflıklar.
- [ ] CK1.10 Güç: şarj akımı ve sıcaklık sınırları, askıya alma tuhaflıkları, uyanma kaynakları.
- [ ] CK1.11 Firmware politikası: yalnızca telefonun kendi bölümlerinden (droid-juicer); imajda yok.
- [ ] CK1.12 Bilinen sorunlar listesi tanımdan Merkez'e ve belgelere (kullanıcıya dürüst liste).
- [ ] CK1.13 Cihaz katmanı testleri: tanım → üretilen dosyaların birim testleri; QEMU tanımı da aynı biçimde.

## MÇ. Mobil çekirdek alt sistemleri

Her alt sistem iki yolda ayrı doğrulanır: **A** (ana hat, önce OnePlus 6) ve **B** (Halium,
önce `miatoll`). Madde başına ölçüt: sürücü yükleniyor · üst katman arayüzü görüyor · (C)
gerçek işlev çalışıyor · güç tüketimi ölçüldü.
- [x] MÇ1.01 Kendi ana hat çekirdeğimiz kaynaktan derlendi (A2.03, CI 49606637932); PSI ve MGLRU açık.
- [ ] MÇ1.02 Güç yönetimi: cpuidle, cpufreq/EAS, devfreq, termal bölgeler; `s2idle` askıya alma ve
  uyanma (modem, güç düğmesi, şarj); hedef: ekran kapalıyken saatte < %1 pil.
- [ ] MÇ1.03 Pil ve şarj: yüzde, sıcaklık, şarj durumu UPower'da doğru; aşırı ısınmada şarj kesme.
- [ ] MÇ1.04 Modem ve mobil veri: QRTR/QMI, rmnet; ModemManager'da SIM, sinyal, veri bağlantısı.
- [ ] MÇ1.05 Ekran: DRM/KMS, panel açma/kapama (DPMS), parlaklık (backlight), yenileme hızı.
- [ ] MÇ1.06 GPU: Mesa freedreno/turnip (A), libhybris EGL (B); compositor'de GL çizim.
- [ ] MÇ1.07 Dokunmatik: çoklu dokunma, gecikme ölçümü (< 50 ms hedef).
- [ ] MÇ1.08 Ses ve mikrofon: hoparlör, kulaklık, ahize, mikrofonlar, arama sesi (A: q6dsp; B: AudioHAL).
- [ ] MÇ1.09 Kamera: V4L2/CAMSS + libcamera (A, sınırlı), gst-droid (B).
- [ ] MÇ1.10 Sensörler: ivme, ışık, yakınlık (aramada ekran kapatma), pusula.
- [ ] MÇ1.11 Wi-Fi ve Bluetooth: ath10k/hci_qca firmware ile; Bluetooth ses (A2DP, HFP).
- [ ] MÇ1.12 Konum: QMI LOC / GNSS HAL → geoclue.
- [ ] MÇ1.13 Titreşim, LED, bildirim ışığı: feedbackd.
- [ ] MÇ1.14 USB: gadget (USB ağı var), USB-C rolleri, harici ekran (DisplayPort alt kipi, araştırma).
- [ ] MÇ1.15 Güvenlik: lockdown, Landlock, AppArmor profilleri, KSPP sertleştirme eki (cihazda doğrulanarak).
- [ ] MÇ1.16 Çekirdek güncelleme otomasyonu: yeni yukarı akış sürümünde CI derler, QEMU'da duman testi,
  cihaz laboratuvarında açılış testi, sonra depoya.

## MS. Mobil servisler

- [ ] MS1.01 Telefon: gelen/giden arama, bekletme, konferans, DTMF, arama kaydı yok (yasal); kilitliyken
  gelen arama ekranı (K2.04) ve acil arama (K2.05).
- [ ] MS1.02 SMS/MMS: gönder/al, teslim raporu, MMS (operatör ayarı); bildirimde yanıtla.
- [ ] MS1.03 Mobil veri: APN veritabanı (Türk operatörleri: Turkcell, Vodafone, Türk Telekom; doğrulanmış
  değerlerle), dolaşım uyarısı, veri sayacı ve sınırı.
- [ ] MS1.04 VoLTE/IMS: cihaz ve operatöre göre durum araştırması; 2G/3G kapatılırken arama için kritik.
- [ ] MS1.05 Wi-Fi: bağlanma, gizli ağ, kurumsal (eduroam: üniversiteler), sıcak nokta (paylaşım).
- [ ] MS1.06 Bluetooth: eşleştirme, kulaklık/hoparlör (PipeWire), dosya gönderme (OBEX), araç kiti (HFP).
- [ ] MS1.07 Kamera servisi: fotoğraf/video, QR okuma (Wi-Fi ve e-Devlet kodları), kilit ekranından hızlı açılış.
- [ ] MS1.08 Konum servisi: geoclue + portal izinleri; konum kullanımında durum çubuğu göstergesi.
- [ ] MS1.09 Bildirim servisi (K2.01) ve rahatsız etme kipi; uygulama başına bildirim izinleri.
- [ ] MS1.10 **Pardus Mağaza:** Flatpak + imzalı Pardus Mobil uygulama deposu; kategori, arama, puan
  yerine "Pardus onaylı" etiketi, yaş/okul profilleri, otomatik güncelleme, mobil uyumluluk etiketi.
- [ ] MS1.11 **OTA servisi:** istemci (S2) + sunucu: imzalı dizin, kanallar (kararlı/deneme/gece), aşamalı
  dağıtım (yüzde yüzde), geri çekme, ölçülü ağda bekleme, pil eşiği, sürüm notları.
- [ ] MS1.12 Yedekleme ve geri yükleme: şifreli; USB, bilgisayar ya da kendi sunucusu; yeni telefona taşıma.
- [ ] MS1.13 Cihaz güvenliği servisi: PIN politikası, USB veri kilidi (kilitliyken), uzaktan silme (isteğe bağlı).
- [ ] MS1.14 Saat ve zaman dilimi (NITZ + NTP), alarm uyandırma (askıya alınmışken RTC ile).
- [ ] MS1.15 Hesap ve eşitleme: CalDAV/CardDAV (GNOME Çevrimiçi Hesaplar); kişilerin SIM'den içe aktarımı.
- [ ] MS1.16 Erişilebilirlik servisleri: ekran okuyucu, büyüteç, altyazı (K5 ile).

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

### Y2. Lisans ve uyum
- [x] Y1.10 Proje lisansı GPL-3.0-or-later (`LICENSE`).
- [x] Y1.11 Dış paketlerin kaynak paketleri depoya alınıyor, imajlar `kaynak-paketler.txt` taşıyor.
- [x] Y1.12 Rust ikililerinde statik crate lisans izi (`Static-Built-Using`, copyright).
- [ ] Y1.13 C++ kabuk için `debian/copyright` ayrıntısı: üçüncü taraf protokol XML'leri (HPND).
- [ ] Y1.14 Halium hattı için GPL: her cihaz çekirdeğinin tam kaynağı ve yapılandırması
  yayımlanır; Android sistem imajı için kaynak manifesti (`repo manifest -r`) arşivlenir.
- [ ] Y1.15 Üretici bloblarının (firmware, vendor) dağıtılmaması: yalnızca kullanıcının kendi
  cihazından alınır (droid-juicer yaklaşımı); imajlara konmaz.
- [ ] Y1.16 SBOM (SPDX) her imaj için; CI'da üretilip artefakt olarak saklanır.
- [ ] Y1.17 Katkı şartları (DCO imzası) ve `CONTRIBUTING.md` güncellemesi.
- [ ] Y1.18 KVKK: telemetri yok; çökme raporu isteğe bağlı ve yerel; gizlilik bildirimi.

### Y3. Süreç
- [ ] Y1.20 Karar günlüğü (`docs/KARARLAR.md`): tarih, karar, gerekçe, kimin kararı.
- [ ] Y1.21 Sürüm adlandırma ve takvim (ör. yılda iki ana sürüm, Pardus sürümleriyle hizalı).
- [ ] Y1.22 Güvenlik açığı bildirimi süreci (`SECURITY.md` var; yanıt süresi, CVE takibi).
- [ ] Y1.23 Kod inceleme kuralları; `ana` dalına doğrudan itme yerine PR (ekip büyüyünce).
- [ ] Y1.24 Topluluk kanalları ve davranış kuralları (iletişim adresleri yalnızca proje sahibinin kararıyla).

---

## A. A katmanı: ana hat çekirdekli cihazlar

### A1. sdm845 ailesi (OnePlus 6/6T, Poco F1)
- [x] A2.01 sdm845 imajı derleniyor (rootfs + model başına boot.img + SHA256SUMS).
- [x] A2.02 Kurulum belgesi ve `telefona-yaz.sh` (kilit, model, A/B, onay denetimli; 18 test).
- [x] A2.03 (CI 49606637932: 6.12.117-pardusm-sdm845, 539 sn, OnePlus 6 aygıt ağacı pakette; telefonda denenmedi) Kendi çekirdeğimiz kaynaktan (Mobian kaynak paketi + Pardus 25 gcc + ek
  yapılandırma: MGLRU, PSI, BBR): `scripts/cekirdek-derle.sh`, Çekirdek iş akışı.
- [ ] **A2.04 (C)** OnePlus 6'da ilk açılış: ekran, dokunmatik, USB ağı, kabuk.
- [ ] A2.05 (C) Wi-Fi (ath10k + firmware droid-juicer ile), Bluetooth.
- [ ] A2.06 (C) Modem: rmtfs, qrtr, ModemManager; arama, SMS, mobil veri.
- [ ] A2.07 (C) Ses: q6asm/ALSA UCM; arama sesi (ses yönlendirme).
- [ ] A2.08 (C) Kamera (libcamera, sdm845 desteği sınırlı): durum ölçülür, belgelenir.
- [ ] A2.09 (C) Sensörler (iio-sensor-proxy): ivme, ışık, yakınlık; ekran döndürme.
- [ ] A2.10 (C) Pil ve şarj (qcom fuel gauge), titreşim, LED, parmak izi (desteksiz: belgelenir).
- [ ] A2.11 (C) Güç: askıya alma, uyanma, arama gelince uyanma (modem wake), pil süresi ölçümü.
- [ ] A2.12 (C) Kendi çekirdeğimizle açılış; açılırsa imajda seçilebilir çekirdek (`PARDUSM_CEKIRDEK=pardusm`).
- [ ] A2.13 Çekirdek güncelleme takvimi: Mobian yeni sürüm yayımlayınca CI otomatik derler.
- [ ] A2.14 Çekirdek yapılandırması için kendi sertleştirme eki (KSPP önerileri; cihazda doğrulanarak).

### A2. Yeni ana hat aileleri (öncelik sırasıyla)
Her aile için aynı alt maddeler (`A2.2x.a` … `A2.2x.j`): çekirdek kaynağı ve sürüm
seçimi · `pardusm-cihaz-<aile>` paketi · boot düzeni (boot.img / U-Boot / UEFI) · firmware
politikası · kurulum belgesi · QEMU'da olmayan donanım için test listesi · CI imajı ·
(C) ilk açılış · (C) telefon işlevleri · `CIHAZLAR.md` satırı.
- [ ] A2.21 Fairphone 4 (sm7225) ve Fairphone 5 (qcm6490): ana hat desteği güçlü, onarılabilir.
- [ ] A2.22 PINE64 PinePhone Pro (rk3399s) ve PinePhone (A64): özgür donanım, U-Boot.
- [ ] A2.23 Purism Librem 5 (imx8mq): tam özgür sürücü yığını.
- [ ] A2.24 Xiaomi msm8953 ailesi (Redmi Note 4/5 vb.): ucuz, ikinci el bol.
- [ ] A2.25 Qualcomm sm8150/sm8250 (OnePlus 7/8 vb.): ana hat ilerledikçe.
- [ ] A2.26 Tabletler: Lenovo / Samsung Snapdragon tabletleri; okul tabletleri araştırması.
- [ ] A2.27 x86 tablet ve dokunmatik dizüstüler (UEFI): aynı imajın amd64 sürümü (bkz. T bölümü).
- [ ] A2.28 Aile ekleme şablonu: `cihazlar/<aile>/`, `paketler/pardusm-cihaz-<aile>/`, kontrol listesi.

---

## H. B katmanı: kendi Halium hattımız (çok cihaz)

Amaç: Android 9+ (Treble) ile çıkmış ve önyükleyici kilidi açılabilen telefonların
çoğunda, **tek genel kök dosya sistemi + tek genel Android sistem kabı + cihaz başına
yalnızca çekirdek ve küçük ayar paketi** ile Pardus Mobil'i açmak. Droidian ve Ubuntu
Touch aynı yolun farklı uygulamalarıdır; biz bütün parçaları kaynaktan kendimiz üretiriz.

### H0. Mimari (hedef)

```
┌──────────────────────── Pardus Mobil kök dosya sistemi (genel, tek imaj) ────────────────────┐
│ kabuk (Qt Widgets) · uygulamalar · systemd · NetworkManager · ModemManager/ofono · PipeWire   │
│ ─────────────────────────────── donanım uyum katmanı (B) ─────────────────────────────────── │
│ pardusm-compositor (wlroots + hwcomposer arka ucu) · libhybris (EGL/GLES, gralloc, hwc)       │
│ ofono-binder / ofono2mm · ses köprüsü · sensör köprüsü · kamera köprüsü · titreşim/LED/GPS     │
│ lxc-android (Android sistem kabı: genel Halium imajı, vendor = telefonun kendi bölümü)        │
├──────────────────────────────── cihaza özel (tek paket) ─────────────────────────────────────┤
│ Halium yapılandırmalı Android çekirdeği · boot.img/dtbo/vbmeta · küçük ayar paketi (quirk)     │
└───────────────────────────────────────────────────────────────────────────────────────────────┘
```

### H1. Temel karar ve hazırlık
- [x] H1.01 Ön çalışma: Droidian trixie yığını, kapanış hesabı (`scripts/halium-kapanis.py`).
- [x] H1.02 Droidian anahtar parmak izi bağımsız kaynaklardan doğrulandı (2027-01-06'da sona eriyor).
- [x] H1.03 Halium önyükleme düzeni kaynaktan doğrulandı (boot.img, initramfs, userdata/rootfs.img).
- [ ] **H1.04 (K)** Halium yolunun dondurulmuş durumdan çıkarılması kararı (2026-12-15'te
  donduruldu; bu plan yeniden açmayı öneriyor; önce A katmanında OnePlus 6 açılmalı mı?).
- [ ] H1.05 Halium sürümü seçimi: Halium 12/13 (LineageOS 19.1/20 tabanı) önce; 9-11 yalnızca
  eski cihazlar için. Gerekçe: GSI tabanlı genel sistem kabı 12+ ile olgun.
- [ ] **H1.06 (K)(S)** Derleme sunucusu: Android kaynağı ~150 GB disk, 32+ GB RAM, çok
  Not (2026-12-15): önerilen 6 çekirdek / 6 GB RAM / 110 GB disk paylaşımlı web sunucusu bu iş için
  yetersiz (Android derlemesi ~16-32 GB RAM, ~300 GB disk ister) ve üzerinde çalışan siteyi riske
  atar; açık depoya bağlı kendi derleyici güvenlik riskidir. Öneri: yalnızca derleme günlerinde
  saatlik bulut sunucusu; bugünkü işler GitHub Actions arm64'ta kalır.
  çekirdek ister; GitHub'ın ücretsiz sunucuları yetmez. Seçenekler: kendi sunucu, üniversite /
  kurum altyapısı, GitHub büyük sunucuları (ücretli). Sunucu hazır olana dek H3 ertelenir,
  Droidian'ın imzalı ikilileriyle (bugünkü düzen) ilerlenir.
- [ ] H1.07 Kaynak aynası: LineageOS / Halium / libhybris depolarının yerel aynası
  (kaynak kaybına karşı; GPL yükümlülüğü için de).
- [ ] H1.08 Halium topluluğuyla iletişim: Droidian, Ubuntu Touch (UBports) ve Halium
  geliştiricileriyle işbirliği; yamalarımızın yukarı akışa gönderilmesi.

### H2. Kendi Halium paketlerimiz (kaynaktan, Pardus araç zinciri)
Her paket için aynı alt maddeler: kaynak deposu ve sürüm sabitleme · Debian paketlemesi
(`debian/`) · Pardus 25 chroot'unda internetsiz derleme · birim/duman testi · imza · depoya
alma · lisans izi.
- [ ] H2.01 `libhybris` (bionic ↔ glibc köprüsü; EGL/GLESv2, gralloc, hwcomposer, OpenCL).
- [ ] H2.02 `libgbinder`, `libglibutil` (binder IPC istemcisi).
- [ ] H2.03 `lxc-android` ve `android-service`: Android sistem kabını systemd altında başlatma.
- [ ] H2.04 `halium-wrappers` / `android-tools` (adb, fastboot uyumluluk araçları).
- [ ] H2.05 `initramfs-tools-halium` eşdeğeri: kendi initramfs kancamız (userdata/rootfs.img,
  LVM, şifreli veri bölümü desteği; `unl0kr` ile).
- [ ] H2.06 `ofono` + `ofono-binder-plugin` + `ofono2mm` (ModemManager arayüzü taklidi).
- [ ] H2.07 Ses: `pulseaudio-modules-droid` (kısa vade) → **PipeWire için Android ses köprüsü**
  (uzun vade, özgün katkı; H5).
- [ ] H2.08 Sensör: `sensorfw` + hybris eklentisi + `iio-sensor-proxy` köprüsü.
- [ ] H2.09 Kamera: `gst-droid` (droidcamsrc) ve kamera uygulaması uyarlaması.
- [ ] H2.10 Titreşim / LED / ekran ışığı: `feedbackd` hybris arka ucu.
- [ ] H2.11 GPS: `geoclue` hybris sağlayıcısı.
- [ ] H2.12 Bluetooth: Android HAL üstünden ya da çekirdek sürücüsüyle (cihaza göre).
- [ ] H2.13 Parmak izi: Droidian `droidian-fpd` benzeri hizmet + PAM modülü (kilit ekranımız için).
- [ ] H2.14 NFC (düşük öncelik), FM radyo (düşük öncelik).
- [ ] H2.15 `adaptation-hybris-apiNN` eşdeğerleri: API 28-34 için ortak ayar paketleri
  (`pardusm-halium-api<NN>`).
- [ ] H2.16 Bütün H2 paketlerinin Droidian sürümleriyle karşılaştırmalı test listesi.
- [ ] H2.17 Droidian'ın `eksik-kaynaklar.txt`'teki paketlerinin kaynakları: ya yukarı akış
  kaynağından yeniden paketleme ya da çıkarma.
- [ ] H2.18 Bilinen engel: `miatoll` imajında `flatpak` paketinin kurulum sonrası betiği çıkış 2 ile
  kalıyor (CI 49542987770); neden bulunup giderilecek (Halium imajının ilk derlenmesi buna bağlı).

### H3. Genel Android sistem kabı (Halium GSI)
- [ ] H3.01 (S) LineageOS + Halium manifestiyle kaynak indirme (`repo sync`), sürüm sabitleme.
- [ ] H3.02 (S) Halium 13 genel sistem imajı (arm64, A/B ve A-only) derlemesi.
- [ ] H3.03 Gereksiz Android bileşenlerinin çıkarılması (yalnızca HAL hizmetleri kalır): boyut
  ve açılış süresi hedefi.
- [ ] H3.04 Sistem imajının Pardus Mobil kök dosya sisteminde salt okunur konumu ve sürümü.
- [ ] H3.05 Tekrarlanabilir derleme ve SHA256; kaynak manifesti yayımı (GPL/Apache).
- [ ] H3.06 Güvenlik yamaları: Android aylık güvenlik bülteniyle LineageOS yamalarının izlenmesi.
- [ ] H3.07 Eski cihazlar için Halium 9-11 sistem kabı (yalnızca talep olursa).

### H4. Cihaz çekirdekleri ve "bir günde port"
- [ ] H4.01 Cihaz tanım biçimi (`cihazlar/halium/<kod-adı>.yaml`): üretici, model, SoC, Android
  API, çekirdek deposu + dalı, defconfig, Halium yapılandırma eki, DTB/DTBO, boot.img
  parametreleri (taban adres, sayfa boyu, cmdline, header sürümü), bölüm düzeni (A/B, dinamik
  `super`), vbmeta, ekran ölçeği, bilinen sorunlar.
- [ ] H4.02 `scripts/halium-cekirdek.sh`: tanımdan çekirdeği indir, Halium yapılandırmasını
  uygula, `check-kernel-config` ile denetle, derle, boot.img/dtbo üret.
- [ ] H4.03 Halium çekirdek yapılandırma denetleyicisi (namespace'ler, cgroup, binder, ashmem,
  `CONFIG_ANDROID_*`, systemd gereksinimleri) CI adımı.
- [ ] H4.04 CI: her cihaz tanımı için çekirdek derleme işi (paralel matris); sonuç
  `linux-bootimage-<kod-adı>` paketi.
- [ ] H4.05 `pardusm-cihaz-halium-<kod-adı>` üretici: tanımdan cihaz paketini otomatik üretir.
- [ ] H4.06 Cihaz uyumluluk denetleyicisi (`pardusm-uyum-denetle`): telefonda Android
  açıkken çalıştırılır (adb), Treble, API, bölüm düzeni, kilit durumu, vendor sürümünü raporlar.
- [ ] H4.07 Port belgesi ("bir günde port"): adım adım, Türkçe ve İngilizce.
- [ ] H4.08 Topluluk portlarının kabul ölçütleri ve "destek düzeyi" etiketleri.

### H5. Özgün katkılar (Halium dünyasına)
- [ ] H5.01 **pardusm-compositor için hwcomposer arka ucu** (libhybris hwc2 + gralloc ile
  wlroots çıktısı): Halium cihazlarında kabuk GPU ile çizilir. (Droidian'ın wlroots
  yamalarıyla karşılaştırılır; yukarı akışa öneri.)
- [ ] H5.02 PipeWire Android ses köprüsü (AudioFlinger/HAL üstünden SPA eklentisi): Halium
  cihazlarında PulseAudio gereksinimini kaldırır; Pardus Mobil'in standart ses yığını korunur.
- [ ] H5.03 Kamera: libcamera için hybris boru hattı denemesi (uzun vade, araştırma).
- [ ] H5.04 Tek komutla kurulum aracı (`pardusm-kur`, bkz. U bölümü) Halium cihazlarını da
  tanır: kilit denetimi, vendor sürümü uyarısı, boot/dtbo/vbmeta/userdata yazımı.

### H6. Hedef cihaz aileleri (dalga dalga)
Her cihaz için alt maddeler: uyumluluk raporu · çekirdek derlemesi · cihaz paketi ·
(C) açılış · (C) ekran + dokunmatik · (C) GPU (hwcomposer) · (C) Wi-Fi · (C) modem/arama/SMS ·
(C) ses · (C) kamera · (C) sensörler · (C) pil/askıya alma · destek düzeyi · `CIHAZLAR.md`.
- [ ] H6.01 Dalga 1 (doğrulama): Xiaomi `miatoll` (Redmi Note 9S/9 Pro/Poco M2 Pro),
  Google Pixel 3a `sargo` (yedek). Ölçüt: arama + SMS + mobil veri + ses + kabuk.
- [ ] H6.02 Dalga 2 (Türkiye'de yaygın, kilidi açılabilir): Xiaomi Redmi Note 10/11/12
  aileleri, Poco X3 NFC (`surya`), Redmi 9 (MediaTek: daha zor, araştırma), OnePlus Nord.
- [ ] H6.03 Dalga 3 (Pixel ve Sony): Pixel 4a/5 (`sunfish`, `redfin`), Sony Xperia 10 II/III
  (Sony açık cihaz programı).
- [ ] H6.04 Dalga 4: Samsung (yalnızca Exynos/Snapdragon modellerinde kilidi açılabilenler;
  ABD modelleri hariç), Motorola, Realme.
- [ ] H6.05 MediaTek araştırması: önyükleyici ve vendor farklılıkları; ayrı değerlendirme.
- [ ] H6.06 Cihaz başına bakım sorumlusu (topluluk) ve bakımsız cihazların emekliye ayrılması.

### H7. Halium'da güvenlik ve sınırlar
- [ ] H7.01 Çekirdek yaşı politikası: güvenlik desteği bitmiş çekirdekler "deneysel" kalır.
- [ ] H7.02 Android sistem kabının yalıtımı (LXC, seccomp, cgroup sınırları, ağ ad alanı).
- [ ] H7.03 Vendor bölümüne yazılmaz (salt okunur); fabrika ayarına dönüş belgesi.
- [ ] H7.04 Dürüst destek tablosu: "her Android" değil; kilidi açılamayanlar ve MediaTek'in
  durumu açıkça yazılır.

---

## S. Sistem tabanı: imaj tabanlı, güvenli güncellenen sistem

### S1. İmaj yapısı
- [x] S1.01 mmdebstrap ile Pardus 25 kök dosya sistemi; cihaz başına imaj (`build.sh`).
- [x] S1.02 LUKS disk şifreleme (deneysel; unl0kr; QEMU'da parola değiştirme sınandı).
- [ ] **S1.03 (K)** İmaj aracı seçimi: mkosi, `systemd-repart` + `systemd-sysupdate`, RAUC,
  OSTree karşılaştırması (Pardus 25 deposunda var/yok denetimiyle). Ölçütler: A/B, imza,
  delta güncelleme, Halium ve U-Boot cihazlarıyla uyum, kurtarma.
- [ ] S1.04 Salt okunur kök (`/usr` imzalı, dm-verity), yazılabilir `/etc` katmanı ve `/var`.
- [ ] S1.05 Ayrı şifreli veri bölümü (`/home`, `/var/lib`): fabrika ayarı = veri bölümünü silmek.
- [ ] S1.06 Bölüm düzeni: telefonda A/B yuvalar (OnePlus 6 gibi), A-only cihazlarda yedek imaj.
- [ ] S1.07 İlk açılış: bölüm büyütme (var: `pardusm-genislet`), anahtar üretimi, makine kimliği.
- [ ] S1.08 Bellek: zram + `systemd-oomd` (PSI; kendi çekirdeğimizde açık) + uygulama başına cgroup
  sınırı (`app-*.scope`); düşük RAM'de donma yerine öndeki uygulamayı koruyarak arka planı kapatma.
- [ ] S1.09 Servis yalıtımı: bütün Pardus Mobil servislerinde `ProtectSystem=strict`, `PrivateTmp`,
  `NoNewPrivileges`, `SystemCallFilter`; `systemd-analyze security` puanı CI'da izlenir.
- [ ] S1.10 `systemd-repart` ile ilk açılışta bölüm kurulumu (veri bölümü, şifreleme anahtarı).
- [ ] S1.11 Açılış süresi bütçesi (`systemd-analyze`): hedef < 15 sn kilit ekranına; QEMU'da ölçülür.
- [ ] S1.12 Uygulamaların arka planda askıya alınması (cgroup freezer): görünmeyen uygulama pil yemez.

### S2. Güncelleme
- [ ] S2.01 İmzalı güncelleme paketi (tüm sistem) ve delta (zchunk / casync / RAUC delta).
- [ ] S2.02 A/B ile güvenli geçiş: yeni yuvaya yaz → "bir kez dene" → sağlık denetimi → kalıcı.
- [ ] S2.03 Sağlık denetimi: kabuk ayağa kalktı, ağ, modem, `pardusm-tani` kritik maddeleri.
- [ ] S2.04 Geri dönüş: açılmayan güncellemede önceki yuvaya otomatik dönüş.
- [ ] S2.05 Güncelleme kanalları: kararlı / deneme / gece; Pardus güvenlik güncellemeleriyle hizalı.
- [ ] S2.06 Arayüz: Merkez'de güncelleme sayfası; ölçülü ağda (mobil veri) indirmeme; pil eşiği.
- [ ] S2.07 Uygulamalar ayrı: Flatpak (Flathub + kendi deposu) ve sistem güncellemesinden bağımsız.
- [ ] S2.08 Root'lu Pardus kapsayıcısı (`distrobox`/`systemd-nspawn`): isteyen geliştirici için apt.
- [ ] **S2.09 (K)** apt deposunun ve güncelleme sunucusunun yayın yeri (öneri: GitHub Pages /
  sürüm dosyaları; büyük imajlar için ayna).

### S3. Kurtarma
- [ ] S3.01 Kurtarma ortamı (initramfs tabanlı, dokunmatik): veri yedeği, fabrika ayarı, USB ağı.
- [ ] S3.02 Uzaktan tanı: USB ağı + SSH (var: `pardusm-usb-ag`), kurtarmada da.
- [ ] S3.03 Fastboot ile kurtarma belgesi ve `pardusm-kur --kurtar`.

---

## K. Kabuk (C++ / Qt Widgets, QML yok)

Ayrıntı: `docs/KABUK-TASARIM.md`.

### K1. Yapılanlar (0.5.0)
- [~] K1.01 (CI derleme + clang-tidy + Pardus arm64 paketi yeşil: Denetim 49606884745) Ana ekran: Türkçe arama, kinetik ızgara, yaylı giriş ve açılış geçişi, Pardus Mobil
  vektör simgeleri, süperelips kutular, kendi `.desktop` okuyucusu, açık uygulamayı öne getirme.
- [~] K1.02 (CI 49605173048: çubuk hazır, fırlatma kararı QEMU'da üretilmedi; tanı GL3.04) Gezinme çubuğu: alt kenardan fırlatma = ana ekran, yana = uygulama değiştir.
- [x] K1.03 (CI 49605173048: açılışta kilitli, yanlış PIN açmadı, doğru PIN açtı) Kilit ekranı: PIN/PAM, harfli parola, logind Lock, katlanan bekleme, çökmede kilitli dönüş.
- [~] K1.04 Durum çubuğu: saat, ağ, pil. Güç düğmesi: kısa = kilit, uzun = kapat.
- [~] K1.05 Uyarlanır düzen: telefon / tablet / akıllı tahta.
- [~] K1.06 Telefonda Phosh ↔ kabuk geçişi; `PARDUSM_KABUK=1` imaj seçeneği.
- [x] K1.07 Qt'siz çekirdek kütüphane, 35 birim testi; CI'da -Werror + clang-tidy temiz.

### K2. Telefon için zorunlular (G1)
- [ ] K2.01 Bildirim sunucusu (`org.freedesktop.Notifications`): bildirim kartları, gruplama,
  eylemler, kilit ekranında gizlilik seçeneği, rahatsız etme kipi.
- [ ] K2.02 Bildirim çekmecesi: üst kenardan aşağı çekme (yaylı), hızlı ayarlar ızgarası.
- [ ] K2.03 Hızlı ayarlar: Wi-Fi, mobil veri, Bluetooth, uçak kipi, el feneri, döndürme kilidi,
  karanlık tema, rahatsız etme, konum, parlaklık sürgüsü, ses sürgüsü.
- [ ] K2.04 Gelen arama ekranı (kilitliyken de): gnome-calls ile; kabuk düzeyinde tam ekran bildirim.
- [ ] K2.05 Kilitliyken acil arama (112) ve tıbbi bilgi kartı.
- [ ] K2.06 SIM PIN / PUK sorusu (ModemManager üzerinden).
- [ ] K2.07 Boşta karartma ve kilitleme (ext-idle-notify / wlr-idle; ekran kapatma: wlr-output-power).
- [ ] K2.08 Ekran parlaklığı (backlight, logind SetBrightness) ve otomatik parlaklık (ışık sensörü).
- [ ] K2.09 Ekran döndürme (iio-sensor-proxy → wlr-output-management).
- [ ] K2.10 polkit kimlik doğrulama aracısı (yetki isteyen uygulamalar için PIN penceresi).
- [ ] K2.11 Ekran klavyesi denetimi: squeekboard'u metin alanına odakta açma/kapama; Türkçe Q ve F düzenleri.
- [ ] K2.12 Ses denetimi: düğmelerle ses (PipeWire), ses göstergesi; titreşim/sessiz kipi.
- [ ] K2.13 Pil düşük uyarıları, şarj animasyonu, güç tasarrufu kipi.
- [ ] K2.14 Ekran görüntüsü (güç + ses kısma): screencopy ile.

### K3. Gezinme ve çoklu görev (G2)
- [ ] K3.01 Son uygulamalar ekranı: canlı kartlar (screencopy / ext-image-copy-capture), yatay
  kaydırma, yukarı atarak kapatma, "tümünü kapat" (prototipteki gibi).
- [ ] K3.02 Ana ekranda alt kenardan yukarı = son uygulamalar; yana = son uygulamaya dön.
- [ ] K3.03 Uygulama değiştirme sırasında kart geçişi (yaylı).
- [ ] K3.04 Ana ekran klasörleri, sabitlenmiş uygulamalar, uygulama sıralamasını kişiselleştirme.
- [ ] K3.05 Uygulama çekmecesi ve arama sonuçlarında ayarlar/kişiler/dosyalar (arama sağlayıcıları).
- [ ] K3.06 Bölünmüş ekran (tablet/akıllı tahta), yüzen pencere (tablet).

### K4. Kendi compositor'ümüz (G3)
- [ ] K4.01 `uygulamalar/pardusm-compositor` (C++17 + wlroots 0.18): DRM/libinput/libseat.
- [ ] K4.02 Protokoller: xdg-shell, layer-shell, ext-session-lock, foreign-toplevel (ext + wlr),
  screencopy / ext-image-copy-capture, input-method v2, text-input v3, virtual-keyboard,
  idle-notify, output-power, output-management, presentation-time, viewporter, fractional-scale,
  xdg-activation, cursor-shape, data-control (pano).
- [ ] K4.03 `pardusm-hareket-v1` özel protokolü: kenar hareketleri ve çift tamponlu sahne.
- [ ] K4.04 Prototipteki 1:1 hareketler: uygulama penceresi parmakla küçülür, yayla oturur.
- [ ] K4.05 Kilit: ext-session-lock (compositor çökse bile kilitli kalır); kilit ekranımız ona taşınır.
- [ ] K4.06 Halium için hwcomposer arka ucu (H5.01).
- [ ] K4.07 Çoklu ekran ve harici ekran (USB-C) — tablet/akıllı tahta ve telefonda masaüstü kipi.
- [ ] K4.08 Performans hedefleri: 60 fps hareket, <16 ms kare; ölçüm aracı (presentation-time).
- [ ] K4.09 QEMU'da Pixman ile sınama; gerçek cihazda GL.

### K5. Erişilebilirlik ve yerelleştirme
- [ ] K5.01 Ekran okuyucu (Orca) uyumu: Qt erişilebilirlik ağacı, odak sırası, etiketler.
- [ ] K5.02 Büyük yazı, yüksek karşıtlık, hareketleri azaltma (yay yerine anlık geçiş).
- [ ] K5.03 Tek elle kullanım kipi; dokunma alanları en az 48 px.
- [ ] K5.04 Bütün metinler çeviri sistemine (Qt Linguist `.ts`); Türkçe ve İngilizce, sonra diğerleri.
- [ ] K5.05 Sağdan sola diller için ayna düzen denetimi.

### K6. Kabuk kalitesi
- [ ] K6.01 Arayüz testleri: Qt Test ile widget testleri (offscreen platform), ekran görüntüsü karşılaştırma.
- [ ] K6.02 QEMU'da senaryo testleri (var: kilit, ana ekran, uygulama açma, hareket, akıllı tahta);
  bildirim, hızlı ayarlar, son uygulamalar eklenecek.
- [ ] K6.03 Bellek ve CPU bütçesi: süreç başına ölçüm, sızıntı denetimi (ASan/LSan CI işi).
- [ ] K6.04 Tema sistemi: açık/koyu, vurgu rengi; Pardus temalarıyla uyum.

---

## U. Uygulamalar

- [x] U1.01 Pardus Mobil Merkezi (Rust + GTK4): sistem, güvenlik, şifreleme, tanı.
- [x] U1.02 Hoş Geldin (Rust + GTK4): ilk ayarlar, zorunlu parola değişimi, şifreleme adımı.
- [x] U1.03 Varsayılan uygulamalar (GNOME mobil uyumlu seti, Geary).
- [ ] U1.04 Ayarlar: Merkez ile GNOME Ayarlar'ın mobil karşılığının birleştirilmesi (Wi-Fi,
  mobil ağ, ekran, ses, bildirimler, gizlilik, hesaplar, güncelleme, hakkında).
- [ ] U1.05 Telefon ve mesajlar: gnome-calls/chatty uyarlamaları; Türkiye operatör ayarları (APN).
- [ ] U1.06 Uygulama mağazası: GNOME Yazılım mobil uyarlaması ya da kendi mağazamız (Flatpak +
  Pardus uygulamaları; yaş/okul profilleri).
- [ ] U1.07 Pardus uygulamalarının (Pardus Yazılım Merkezi, Pardus Hata Bildirici vb.) mobil uyarlaması.
- [ ] U1.08 Android uygulamaları (isteğe bağlı): Waydroid; Halium cihazlarında donanım hızlandırma.
  Banka uygulamaları hedef değil (dürüst not).
- [ ] U1.09 e-Devlet, MEB EBA, Pardus Eğitim içeriklerine web uygulaması kısayolları.
- [ ] U1.10 Yedekleme ve geri yükleme uygulaması (veri bölümü, şifreli).
- [ ] U1.11 Kamera uygulaması seçimi (Megapixels/Snapshot; Halium'da gst-droid).

---

## T. Akıllı tahta ve dokunmatik cihazlar

Aynı kabuk büyük dokunmatik ekranlarda kendini uyarlar (K1.05). Bu bölüm onu okul
tahtaları ve tabletler için tam ürüne dönüştürür. (Pardus ETAP ile işbirliği proje
sahibinin kararıdır.)
- [~] T1.01 1920x1080 yatay akıllı tahta düzeni QEMU'da (`scripts/qemu-tahta.sh`).
- [ ] T1.02 amd64 imaj: x86 akıllı tahta bilgisayarları (UEFI), aynı kök dosya sistemi.
- [ ] T1.03 (C) Tahta dokunmatik çerçeveleri (IR/kapasitif): çoklu dokunma, kalibrasyon aracı,
  avuç içi reddi; donanım envanteri (modül üreticileri ve sürücüleri).
- [ ] T1.04 Kalem girişi (tablet ve tahta): basınç, silgi; çizim uygulaması.
- [ ] T1.05 Çok kullanıcı ve hızlı kullanıcı değiştirme (öğretmen/öğrenci); misafir oturumu.
- [ ] T1.06 Kiosk/sınav kipi: yalnızca izinli uygulamalar, internet kısıtı, oturum sonunda sıfırlama.
- [ ] T1.07 Uzaktan yönetim: toplu ayar, güncelleme penceresi, uygulama dağıtımı (okul ağı).
- [ ] T1.08 Ekran klavyesi büyük ekran düzeni (iki el, bölünmüş).
- [ ] T1.09 Sınıf araçları: ekran dondurma, beyaz tahta kipi, ekran yansıtma (Miracast/WebRTC).
- [ ] T1.10 Tablet ailesi (A2.26) ile ortak paketler.

---

## Ç. Altyapı, derleme ve dağıtım

- [x] Ç1.01 GitHub Actions: Denetim (shellcheck, paket testleri, Rust ve C++ derlemeleri),
  İmaj (qemu/sdm845/halium), Çekirdek iş akışları; arm64 yerel sunucuda.
- [x] Ç1.02 Uygulamalar Pardus 25 chroot'unda internetsiz derleniyor (Rust ve C++).
- [ ] Ç1.03 (S) Kendi derleme sunucusu: Android sistem kabı, çok cihazlı çekirdek matrisi,
  büyük imajlar; GitHub iş akışlarıyla bağlantılı (self-hosted runner).
- [ ] Ç1.04 Tekrarlanabilir derlemeler: `SOURCE_DATE_EPOCH`, sabit sürümler, iki bağımsız
  derlemenin karşılaştırılması.
- [ ] Ç1.05 İmza anahtarları: donanım anahtarında (HSM/YubiKey), rotasyon planı (var: `DEPO-ANAHTARI.md`).
- [ ] Ç1.06 Depo yayımı (S2.09 kararından sonra): imzalı apt deposu, imaj dosyaları, SHA256SUMS imzası.
- [ ] Ç1.07 Ayna ağı (üniversiteler) ve CDN.
- [ ] Ç1.08 Haftalık imajlar ve sürüm notları otomasyonu.
- [ ] Ç1.09 CVE takibi: Debian güvenlik bültenleri + Android güvenlik bülteni + çekirdek; uyarı sistemi.

## Q. Test ve kalite

- [x] Q1.01 QEMU otomatik sınama: açılış, Phosh, Türkçe, parola akışı, disk şifreleme, uygulama
  pencereleri (wlrctl + ekran ölçütü), kabuk senaryoları.
- [ ] Q1.02 Cihaz laboratuvarı: gerçek telefonlar USB ve röle ile CI'a bağlı (fastboot ile
  otomatik yazma, seri konsol, ekran kaydı); önce OnePlus 6, sonra Halium dalga 1.
- [ ] Q1.03 Donanım test senaryoları: arama (iki SIM arası), SMS, mobil veri hızı, Wi-Fi
  dolaşım, askıya alma/uyanma döngüsü (1000 kez), pil tüketimi (saatlik), sıcaklık.
- [ ] Q1.04 Performans ölçümü: açılış süresi, kabuğun ilk karesi, uygulama açılış süresi, bellek.
- [ ] Q1.05 Güncelleme testleri: her sürümden bir sonrakine, geri dönüş senaryosu dahil.
- [ ] Q1.06 Bulanık sınama (fuzzing): `.desktop` okuyucu, SVG yol çözücü (libFuzzer CI işi).
- [ ] Q1.07 Kullanılabilirlik testleri: öğrenciler ve öğretmenlerle oturumlar; bulguların kaydı.

## G. Güvenlik ve gizlilik

- [x] G1.01 Güvenlik duvarı (nftables) ve otomatik güvenlik güncellemeleri.
- [x] G1.02 Zorunlu parola değişimi; varsayılan parolayla günlük kullanım engelli.
- [ ] G1.03 Doğrulanmış açılış (verified boot): A katmanında kendi anahtarlarımızla imzalı
  boot.img (cihazın izin verdiği ölçüde); dm-verity kök.
- [ ] G1.04 Uygulama yalıtımı: Flatpak portalları; kamera/mikrofon/konum izin göstergeleri kabukta.
- [ ] G1.05 Kilit ekranında bildirim içeriğini gizleme; USB veri erişimini kilitliyken kapatma.
- [ ] G1.06 Kayıp cihaz: uzaktan silme (isteğe bağlı, kendi sunucusu olmadan: SMS komutu araştırması).
- [ ] G1.07 Bağımsız güvenlik denetimi (sürüm 1.0 öncesi).

## D. Belgeler ve topluluk

- [x] D1.01 Kullanıcı kılavuzu ve SSS (`docs/KULLANICI.md`), cihaz test süreci (`CIHAZLAR.md`).
- [ ] D1.02 Web sitesi (ad kararından sonra): indirme, cihaz listesi, kurulum sihirbazı.
- [ ] D1.03 Port rehberi (A ve B katmanı ayrı), geliştirici rehberi (kabuk, paketleme).
- [ ] D1.04 Tanıtım videoları: gerçek QEMU ve gerçek cihaz kayıtları (yalnızca gerçekleşeni anlatır).
- [ ] D1.05 Okul pilotu (T bölümüyle): bir okulda sınıf içi deneme ve geri bildirim.

---

## E. Genişletme: eksik kalan iş kolları

Gözden geçirmede bulunan boşluklar. Her madde ilgili katmana bağlıdır (parantez içinde).

### E1. Telefon ve mesajlaşmanın ayrıntıları (MS)
- [ ] E1.01 Çift SIM: SIM seçimi (arama/veri/SMS için ayrı), SIM adları ve renkleri.
- [ ] E1.02 eSIM: cihaz ve modem desteği araştırması (lpac / ModemManager eSIM), profil yönetimi.
- [ ] E1.03 USSD kodları (bakiye, paket sorgulama) ve operatör menüleri.
- [ ] E1.04 Arama yönlendirme, arama bekletme, numara gizleme (ModemManager/ofono SS arayüzü).
- [ ] E1.05 Sesli mesaj (voicemail) numarası ve bildirimi.
- [ ] E1.06 Numara engelleme ve istenmeyen arama/SMS süzgeci (yerel liste, isteğe bağlı topluluk listesi).
- [ ] E1.07 **Hücre yayını (Cell Broadcast) acil durum uyarıları:** AFAD/operatör uyarıları; deprem
  ve afet uyarısı tam ekran, sessiz kipi aşan sesle (Türkiye için kritik; operatör desteği araştırılır).
- [ ] E1.08 **112 konum bildirimi (AML):** acil aramada konumun SMS/veri ile otomatik iletilmesi;
  Türkiye'deki 112 altyapısı ve yasal çerçeve araştırması.
- [ ] E1.09 Arama sesinde yankı ve gürültü giderme (PipeWire WebRTC AEC), HD ses (AMR-WB).
- [ ] E1.10 SMS yedeği ve dışa aktarımı; Android'den SMS içe aktarma.
- [ ] E1.11 Matrix (chatty) ve isteğe bağlı XMPP; RCS yok (açık uygulaması yok; dürüst not).
- [ ] E1.12 WhatsApp/Telegram durumu: Telegram'ın Linux istemcisi (mobil uyum ölçülür), WhatsApp
  yalnızca web; Waydroid seçeneği (U1.08). Kullanıcı belgesinde dürüst tablo.

### E2. Bildirim ve arka plan (MS, K)
- [ ] E2.01 **Google'sız anlık bildirim (push):** UnifiedPush dağıtıcısı (ntfy uyumlu; kendi sunucusu
  ya da isteğe bağlı topluluk sunucusu); destekleyen uygulamalar (Matrix, Mastodon, e-posta).
- [ ] E2.02 Arka plan politikası: görünmeyen uygulamanın askıya alınması (S1.12) ile bildirim
  alabilmesi arasındaki denge; uygulama başına "arka planda çalışabilir" izni.
- [ ] E2.03 Zamanlanmış uyanma: alarm, takvim hatırlatıcısı, e-posta eşitleme (systemd zamanlayıcıları + RTC).

### E3. Klavye, giriş ve ses (K)
- [ ] E3.01 Türkçe sözcük tahmini ve otomatik düzeltme (squeekboard + presage / hunspell-tr sözlüğü).
- [ ] E3.02 Türkçe F ve Q klavye düzenleri, emoji paneli, imleç kaydırma (boşluk çubuğunda).
- [ ] E3.03 Çevrimdışı Türkçe konuşmadan yazıya (açık model, cihazda; başarım ve boyut ölçülür) — araştırma.
- [ ] E3.04 El yazısı girişi (tablet ve akıllı tahta, kalemle) — araştırma.
- [ ] E3.05 Donanım klavyesi ve fare ile kullanım (masaüstü kipi, E7).

### E4. Ekran ve deneyim (K, CK)
- [ ] E4.01 Gece ışığı (mavi ışık azaltma), saat ya da gün batımına göre.
- [ ] E4.02 Karanlık tema her yerde (GTK, Qt, Flatpak portalı), uygulama başına zorlama.
- [ ] E4.03 Yazı boyutu ve ekran ölçeği ayarı (kabuk + uygulamalar birlikte).
- [ ] E4.04 Değişken yenileme hızı (destekleyen panellerde 90/120 Hz), pil kipinde 60 Hz.
- [ ] E4.05 Her zaman açık ekran (AOD) — OLED panellerde, pil etkisi ölçülerek.
- [ ] E4.06 Duvar kâğıdı seçimi ve Pardus duvar kâğıtları; kilit ekranı duvar kâğıdı.
- [ ] E4.07 Tek elle kullanım kipi (ekranı aşağı indirme).
- [ ] E4.08 Ses ve titreşim profilleri (normal / titreşim / sessiz), zil sesleri (özgür Türk ezgileri).

### E5. Güvenlik ve gizlilik derinleştirme (G)
- [ ] E5.01 Gizlilik paneli: hangi uygulama ne zaman kamera/mikrofon/konum kullandı.
- [ ] E5.02 Wi-Fi MAC rastgeleleştirme (ağ başına), Bluetooth görünürlüğü zaman aşımı.
- [ ] E5.03 VPN: WireGuard ve OpenVPN (NetworkManager), her zaman açık VPN.
- [ ] E5.04 Şifreli DNS (DNS-over-TLS, systemd-resolved) ve isteğe bağlı izleyici engelleme listesi.
- [ ] E5.05 Uygulama başına ağ izni (nftables + cgroup) — araştırma.
- [ ] E5.06 Kullanıcı verisinin dosya düzeyinde şifrelenmesi (fscrypt) ile "kilitliyken bile alarm
  çalar, ama veri kapalı" ayrımı (Android'in doğrudan açılış kipine karşılık) — araştırma.
- [ ] E5.07 Kilitliyken USB'de yalnızca şarj (USB veri kapalı), adb benzeri erişim yok.
- [ ] E5.08 Güvenli silme ve fabrika ayarı (şifreleme anahtarını yok etme).
- [ ] E5.09 Ekran görüntüsü ve ekran paylaşımında gizli alanlar (parola alanları) korunur.
- [ ] E5.10 Tedarik zinciri: yeniden üretilebilir derleme raporları, imzalı commit'ler, SBOM (Y2.16).

### E6. Pardus ekosistemiyle bütünleşme (MS, U)
- [ ] E6.01 **Telefon ↔ Pardus masaüstü:** KDE Connect / GSConnect uyumlu servis: bildirim eşitleme,
  dosya gönderme, pano paylaşımı, telefondan SMS yazma, uzaktan kumanda.
- [ ] E6.02 Pardus uygulamalarının (Pardus Yazılım Merkezi, Pardus Hata Bildirici, Pardus Kalem vb.)
  mobil uyumluluk taraması ve uyarlaması.
- [ ] E6.03 Pardus deposu ile ortak paket bakımı: mobil düzeltmelerin Pardus'a geri gönderilmesi.
- [ ] E6.04 ETAP (akıllı tahta) ile ortak bileşenler: kabuğun tahta kipi, sınıf yönetimi (T bölümü).

### E7. Masaüstü kipi ve çok ekran (K4)
- [ ] E7.01 Harici ekran (USB-C DisplayPort) takılınca masaüstü kipi: görev çubuğu, pencereler,
  klavye ve fare; aynı uygulamalar (yakınsama).
- [ ] E7.02 Tablette ve tahtada pencere kipi (bölünmüş ekran, yüzen pencere: K3.06).

### E8. Android'den geçiş ve veri (U, MS)
- [ ] E8.01 **Geçiş yardımcısı:** Android telefondan kişiler (VCF), takvim (ICS), fotoğraf ve
  belgeler (MTP/USB), SMS (yedek dosyası) aktarımı; Türkçe adım adım sihirbaz.
- [ ] E8.02 Hoş Geldin'e "Eski telefonumdan aktar" adımı.
- [ ] E8.03 Bulut: Nextcloud ve WebDAV (GNOME Çevrimiçi Hesaplar), isteğe bağlı kendi sunucu.

### E9. Türkiye'ye özgü (U, MS)
- [ ] E9.01 e-Devlet, MHRS, EBA, e-Nabız, HES vb. için mobil uyumlu web uygulaması kısayolları
  (PWA; uygulama gibi açılır).
- [ ] E9.02 T.C. kimlik kartı NFC okuma ve e-imza (akıllı kart) desteği — araştırma (yasal çerçeve dahil).
- [ ] E9.03 Türk operatörleri için doğrulanmış APN, MMS ve IMS ayarları (MS1.03).
- [ ] E9.04 Namaz vakitleri, resmî tatiller ve Türkçe takvim bilgileri (takvim abonelikleri).
- [ ] E9.05 Türkçe erişilebilirlik: Türkçe ekran okuyucu sesi (espeak-ng / özgür Türkçe ses).
- [ ] E9.06 Kayıtlı IMEI (BTK) gerekliliği ve yurt dışından getirilen cihazlar için kullanıcı bilgisi.
- [ ] E9.07 Wi-Fi düzenleme alanı TR (kanal ve güç sınırları).

### E10. Eğitim ve kurumlar (T)
- [ ] E10.01 Çocuk profili: yaşa göre uygulama izinleri, ekran süresi, içerik süzgeci (ebeveyn PIN'i).
- [ ] E10.02 Okul cihaz yönetimi (MDM): toplu kayıt, uygulama dağıtımı, uzaktan kilit/silme, raporlar.
- [ ] E10.03 Sınav kipi (T1.06) ve sınıf kipi (öğretmen ekranı yansıtma, öğrenci ekranını dondurma).
- [ ] E10.04 Kurumsal: sertifika yükleme, kurumsal Wi-Fi ve VPN profilleri.

### E11. Geliştirici deneyimi (D, Ç)
- [ ] E11.01 **Pardus Mobil SDK:** uygulama şablonları (Qt Widgets, GTK4/libadwaita, Rust), mobil
  uyumluluk kontrol listesi, simge ve paketleme (Flatpak manifesti) rehberi.
- [ ] E11.02 **Öykünücü:** QEMU imajımız tek komutla (`pardusm-oykunucu`), geliştiricinin
  bilgisayarında telefon gibi açılır (dokunmatik, ekran boyutları, akıllı tahta boyutu).
- [ ] E11.03 Telefonla geliştirme aracı (`pardusm-cli`): USB ağı üzerinden uygulama yükleme, günlük
  okuma, ekran görüntüsü, kabuk komutları.
- [ ] E11.04 Kabuk için eklenti yok politikası (güvenlik) ya da imzalı eklenti arayüzü — karar.
- [ ] E11.05 Uygulama yazarlarına "Pardus Mobil uyumlu" rozeti ve otomatik uyumluluk testi (CI).

### E12. Kalite, sürüm ve destek (Q, Ç)
- [ ] E12.01 Sürüm politikası: kararlı sürüm başına destek süresi; cihaz başına destek bitiş tarihi (EOL).
- [ ] E12.02 Güncelleme sırasında güç kesilmesi testi (yüzlerce kez; A/B güvenliği kanıtı).
- [ ] E12.03 Uzun süre testi: 7 gün kesintisiz kullanım (bellek sızıntısı, pil, kararlılık).
- [ ] E12.04 Çökme raporlama: yerel `systemd-coredump` + isteğe bağlı, kullanıcının onayladığı rapor gönderimi.
- [ ] E12.05 Tanı paketi: Merkez'den tek dokunuşla günlük ve donanım raporu (kişisel veri ayıklanmış).
- [ ] E12.06 Hata takip ve özellik isteği süreci (GitHub sorunları şablonları, Türkçe).
- [ ] E12.07 Başarım panosu: açılış süresi, bellek, pil tüketimi her sürümde ölçülür ve yayımlanır.

### E13. Donanım programı (A, H, Q)
- [ ] E13.01 "Pardus Mobil uyumlu" cihaz sertifikası: test süreci (CIHAZLAR.md) + laboratuvar sonucu.
- [ ] E13.02 Önerilen cihaz listesi (ikinci el fiyat ve bulunabilirlikle; Türkiye pazarı).
- [ ] E13.03 Yerli üretici ile görüşme (uzun vade): kilidi açık, ana hat destekli cihaz — araştırma.
- [ ] E13.04 Bağış/ödünç cihaz havuzu (geliştiriciler için).

### E14. Sürdürülebilirlik ve topluluk (Y, D)
- [ ] E14.01 Finansman seçenekleri: kamu Ar-Ge destekleri, üniversite projeleri, bağış — araştırma.
- [ ] E14.02 Çeviri platformu (Weblate) ve gönüllü çevirmenler.
- [ ] E14.03 Katkı merdiveni: ilk katkı için kolay sorunlar, rehberlik, bakımcılık.
- [ ] E14.04 Etkinlikler: üniversite atölyeleri, yarışmalar, "port günü".
- [ ] E14.05 Yıllık şeffaflık raporu: ne yapıldı, ne yapılamadı, güvenlik olayları.

### E15. Kurulum ve bilgisayarla bağlantı (U, Ç)
- [ ] E15.01 **Windows kurulum programı** ("Pardus Mobil Kurucu"): fastboot sürücüsü, model tanıma,
  imaj indirme ve SHA256/imza denetimi, onaylı yazma; `telefona-yaz.sh` ile aynı güvenlik denetimleri.
- [ ] E15.02 **Tarayıcıdan kurulum (WebUSB fastboot):** kurulum sayfası telefonu tarayıcıdan yazar
  (kurulum gerektirmez); yalnızca imzalı imajlar.
- [ ] E15.03 Pardus/Linux kurulum aracı (grafik), macOS için betik.
- [ ] E15.04 **MTP:** telefon USB ile bilgisayara bağlanınca dosyalar görünür (umtp-responder; USB
  ağıyla birlikte bileşik aygıt); kilitliyken kapalı (E5.07).
- [ ] E15.05 USB OTG: bellek, klavye, fare, kulaklık; SD kart (biçimlendirme, taşıma).
- [ ] E15.06 Fabrika imajına dönüş (Android'e geri dönme rehberi ve aracı).

### E16. Sistem bütünlüğü ve ortak arayüzler (MS, K)
- [ ] E16.01 **Paylaş menüsü:** portal tabanlı (xdg-desktop-portal), uygulamalar arası metin/dosya/bağlantı paylaşımı.
- [ ] E16.02 Mobil uyumlu dosya seçici (portal arka ucu) ve izinli erişim.
- [ ] E16.03 Varsayılan uygulamalar (tarayıcı, e-posta, telefon, SMS) ve bağlantı işleyicileri (tel:, sms:, mailto:, geo:).
- [ ] E16.04 Pano yöneticisi (kilitliyken kapalı, hassas içerik zaman aşımı).
- [ ] E16.05 Yazdırma (CUPS, IPP Everywhere; sürücüsüz yazıcılar).
- [ ] E16.06 Ekran kaydı ve ekran paylaşımı (PipeWire screencast portalı); kablosuz ekran (Miracast) araştırması.
- [ ] E16.07 Medya denetimleri (MPRIS): kilit ekranında ve bildirim çekmecesinde çalan müzik/video.
- [ ] E16.08 Donanımla video çözme ve kodlama (V4L2 stateful/stateless, venus/iris; A katmanı) ve
  oynatıcılarda kullanımı; pil etkisi ölçülür.
- [ ] E16.09 Uygulama başına **pil, veri ve depolama kullanımı** (cgroup ve ağ hesaplaması) — Merkez'de.
- [ ] E16.10 Depolama yönetimi: önbellek temizleme, büyük dosyalar, düşük alan uyarısı.

### E17. Güç ve pil sağlığı (MÇ, MS)
- [ ] E17.01 Şarj sınırı (ör. %80) ve akıllı şarj (gece yavaş), pil sağlığı raporu (döngü, kapasite).
- [ ] E17.02 Hızlı şarj (USB-PD/QC) cihaz desteğine göre; şarj sırasında sıcaklık koruması.
- [ ] E17.03 Pil tasarrufu kipi: arka plan kısıtı, 60 Hz, düşük CPU sınırı, karanlık tema.
- [ ] E17.04 Uyanık tutan süreçlerin görünürlüğü (systemd inhibitörleri) ve uyarı.

### E18. Acil durum ve güvenlik özellikleri (MS, K)
- [ ] E18.01 **Acil SOS:** güç düğmesine 5 kez basınca 112 araması ve seçilen kişilere konumlu SMS.
- [ ] E18.02 Kilitliyken kapatmayı PIN'e bağlama seçeneği (hırsızlıkta telefonun kapatılmasını zorlaştırır).
- [ ] E18.03 Parmak izi (ana hat: fprintd + cihaz sürücüsü; Halium: H2.13) ile kilit açma ve polkit.
- [ ] E18.04 Unutulan PIN: veri korunarak kurtarma yok (şifreleme gereği); dürüst belge ve fabrika ayarı yolu.
- [ ] E18.05 Misafir kullanıcı (telefonu başkasına verirken).

### E19. Uygulama alanları (U)
- [ ] E19.01 Çevrimdışı harita ve sesli yol tarifi (OpenStreetMap; Türkçe ses).
- [ ] E19.02 Adım sayar ve sağlık verisi (sensör ve yerel saklama) — araştırma.
- [ ] E19.03 Akıllı saat ve bileklik eşlemesi (Gadgetbridge benzeri) — araştırma.
- [ ] E19.04 Oyun kumandaları ve oyunlar (Flatpak); başarım profilleri.
- [ ] E19.05 Temassız ödeme yok (NFC ödeme yalnızca Google/banka altyapısıyla): dürüst not.
- [ ] E19.06 DRM'li yayın hizmetleri (Widevine) yok ya da sınırlı: dürüst not ve web seçenekleri.

### E20. Yukarı akışa katkı (Y, A, H)
- [ ] E20.01 Aygıt ağacı ve sürücü düzeltmelerinin ana hat Linux'a ve sdm845-mainline'a gönderilmesi.
- [ ] E20.02 Kabuk ve compositor düzeltmelerinin wlroots, layer-shell-qt, Qt Wayland'e gönderilmesi.
- [ ] E20.03 Debian/Pardus paket düzeltmelerinin yukarı gönderilmesi (mobil uyum yamaları).
- [ ] E20.04 Halium/libhybris yamalarının yukarı akışa gönderilmesi.

## GL. Yapılmış parçaların geliştirilmesi

Bugün çalışan (ya da yazılmış) parçalar için sıradaki iyileştirmeler.

### GL1. Kilit ekranı (`--kilit`)
- [ ] GL1.01 ext-session-lock'a geçiş (kendi compositor'ümüzle; compositor çökse de kilitli).
- [ ] GL1.02 Bildirim özetleri (gizlilik ayarına göre) ve medya denetimleri (E16.07).
- [ ] GL1.03 Kilit ekranından kamera ve el feneri kısayolu; acil arama düğmesi (K2.05).
- [ ] GL1.04 Yukarı kaydırarak tuş takımına geçiş (prototip hareketi) ve saat/tuş takımı yay geçişi.
- [ ] GL1.05 PIN uzunluğu bilinirse otomatik onay (ayarla), karıştırılmış tuş takımı seçeneği.
- [ ] GL1.06 Bekleme süresi açılışlar arasında kalıcı (yeniden başlatmayla sıfırlanmasın).

### GL2. Durum çubuğu (`--panel`)
- [ ] GL2.01 Sinyal gücü ve operatör adı (ModemManager), Wi-Fi gücü, VPN ve uçak kipi göstergeleri.
- [ ] GL2.02 D-Bus özellik değişimi sinyallerine abone olma (yoklama yerine; pil tasarrufu).
- [ ] GL2.03 Çentik ve yuvarlak köşeye göre yerleşim (CK1.05); gizlilik göstergeleri (E5.01).
- [ ] GL2.04 Aşağı çekince bildirim çekmecesi (K2.02).

### GL3. Gezinme çubuğu (`--gezinme`)
- [ ] GL3.01 Hareket sırasında dokunsal geri bildirim (feedbackd).
- [ ] GL3.02 Gizlenebilir çubuk (tam ekran uygulamalarda yalnızca kenar hareketi).
- [ ] GL3.03 Sürükle-bırak = son uygulamalar (K3.01 gelince), kenar hareketi protokolüne geçiş (K4.03).
- [ ] GL3.04 QEMU'da fırlatma hareketi karar üretmedi (CI 49605173048): basma/bırakma ayrıntılı günlüğü
  eklendi; QMP olaylarının çubuğa ulaşıp ulaşmadığı ve hız ölçümü incelenecek.

### GL4. Ana ekran
- [ ] GL4.01 Bileşenler (widget): saat, hava durumu, takvim, müzik; kendi düzeninde.
- [ ] GL4.02 Klasörler, sürükleyerek yeniden sıralama, uygulama gizleme, sabitlenmiş uygulamalar.
- [ ] GL4.03 Okunmamış sayısı rozetleri (uygulama bildirim sayıları).
- [ ] GL4.04 Uygulama kısayolları (uzun basınca: "Yeni mesaj", "Son arama").
- [ ] GL4.05 Arama sağlayıcıları: kişiler, ayarlar, dosyalar, hesap makinesi işlemleri (K3.05).
- [ ] GL4.06 Simge çizimlerinin genişletilmesi (Ayarlar, Mağaza, Yazılım, Terminal, Belge, Fotoğraf …).
- [ ] GL4.07 Tema: açık/koyu, vurgu rengi, duvar kâğıdından renk.
- [ ] GL4.08 Başarım: simge önbelleğinin diske yazılması (açılış hızı), tembel yükleme.

### GL5. Çekirdek ve açılış
- [ ] GL5.01 Kendi çekirdeğimizin imajda seçilebilir olması (A2.12) ve cihazda açılış testi.
- [ ] GL5.02 Yeni yukarı akış sürümünde otomatik derleme ve sürüm karşılaştırma raporu (MÇ1.16).
- [ ] GL5.03 Sertleştirme ekinin cihazda doğrulanarak genişletilmesi (A2.14).
- [ ] GL5.04 Açılış logosu / önyükleme ekranı (plymouth) ve açılış süresi ölçümü.

### GL6. Test ve CI
- [ ] GL6.01 QEMU sınamalarının video kaydı (QMP ekran görüntüsü dizisinden; hareketler izlenebilir).
- [ ] GL6.02 Kabuk için Qt Test widget testleri (offscreen) CI'da.
- [ ] GL6.03 ccache ve paket önbelleği (CI süresini kısaltmak).
- [ ] GL6.04 Her çalışmanın ekranlarını depoya özet sayfası olarak yayımlama (ad/yayın kararından sonra).
- [ ] GL6.05 Sanitizer (ASan/UBSan) ve libFuzzer işleri (Q1.06).

## SY. Ekran ve sayfa envanteri (işletim sistemindeki her ekran)

Her ekranın kimliği, sahibi (süreç ya da uygulama) ve durumu. Ekranlar Türkçe adlarıyla;
her biri DR1 tamamlanma tanımına göre (QEMU ekran görüntüsü + Türkçe metin + erişilebilirlik).

### SY1. Açılış ve kurtarma
- [ ] SY1.01 Önyükleme logosu (plymouth; cihaz katmanına göre çözünürlük).
- [x] SY1.02 Disk şifresi ekranı (unl0kr; şifreli kök; CI 49532150529).
- [ ] SY1.03 Güncelleme uygulanıyor / geri dönüldü bildirimi (OTA, S2).
- [ ] SY1.04 Kurtarma ortamı: ana menü, veri yedeği, fabrika ayarı (onaylı), USB ağı bilgisi, günlükler.
- [ ] SY1.05 "Pil çok düşük, şarja takın" ve kapalıyken şarj animasyonu.

### SY2. İlk kurulum sihirbazı (Hoş Geldin)
- [x] SY2.01 Karşılama ve dil (Hoş Geldin, Rust; QEMU 03 ekranı).
- [x] SY2.02 Zorunlu PIN/parola değişimi (CI 49532150529).
- [x] SY2.03 Disk şifrelemesi adımı (yalnızca şifreli kökte).
- [ ] SY2.04 Wi-Fi ve mobil veri (SIM PIN dahil) adımı.
- [ ] SY2.05 Tarih, saat ve bölge (otomatik / elle).
- [ ] SY2.06 Gizlilik tercihleri (konum, çökme raporu: varsayılan kapalı).
- [ ] SY2.07 Eski telefondan aktarma (E8.02).
- [ ] SY2.08 Kabuk seçimi (Phosh / Pardus Mobil kabuğu) ve hareket öğreticisi (etkileşimli).
- [ ] SY2.09 Erişilebilirlik hızlı açma (yazı boyu, ekran okuyucu) sihirbazın başında.

### SY3. Kilit ekranı (`--kilit`)
- [x] SY3.01 Kilit ve PIN tuş takımı (CI 49605173048: yanlış PIN açmaz, doğru açar; 05 ekranı).
- [~] SY3.02 Harfli parola kipi (ekran klavyesiyle).
- [~] SY3.03 Çok yanlışta bekleme ekranı.
- [ ] SY3.04 Kilitli bildirim özeti, medya denetimi (GL1.02), kamera/fener kısayolu (GL1.03).
- [ ] SY3.05 Acil arama tuş takımı ve tıbbi bilgi kartı (K2.05).
- [ ] SY3.06 Gelen arama (kilitliyken) (K2.04).
- [ ] SY3.07 Acil durum uyarısı tam ekran (AFAD, E1.07).
- [ ] SY3.08 SIM PIN / PUK ekranı (K2.06).

### SY4. Kabuk ekranları
- [x] SY4.01 Ana ekran: saat, tarih, arama, ızgara (CI 49605173048, 06 ekranı; uygulama açma 07).
- [~] SY4.02 Arama sonuçları ve "uygulama yok" durumu.
- [~] SY4.03 Uygulama açılış geçişi ve "açılamadı" bildirimi.
- [~] SY4.04 Durum çubuğu (saat, ağ, pil; CI 49605173048 "hazır").
- [~] SY4.05 Gezinme çubuğu (hareket kararı QEMU'da henüz doğrulanamadı: GL3.04).
- [ ] SY4.06 Bildirim çekmecesi ve bildirim kartları (K2.01-K2.02).
- [ ] SY4.07 Hızlı ayarlar ızgarası ve ayrıntı açılır sayfaları (Wi-Fi listesi, Bluetooth aygıtları) (K2.03).
- [ ] SY4.08 Son uygulamalar (K3.01).
- [ ] SY4.09 Güç menüsü (uzun basma seçeneği: kapat, yeniden başlat, kurtarma, acil durum) (E18.01).
- [ ] SY4.10 Ses / parlaklık göstergesi (düğmelere basınca) (K2.12).
- [ ] SY4.11 Ekran görüntüsü önizlemesi ve paylaş (K2.14, E16.01).
- [ ] SY4.12 polkit yetki penceresi (K2.10).
- [ ] SY4.13 Paylaş menüsü (E16.01) ve dosya seçici (E16.02).
- [ ] SY4.14 Ana ekran bileşenleri, klasör görünümü, uzun basma menüsü (GL4).
- [ ] SY4.15 Ekran klavyesi düzenleri ve emoji paneli (E3).
- [ ] SY4.16 Pil düşük / aşırı ısınma / depolama dolu uyarıları.
- [ ] SY4.17 Masaüstü kipi görev çubuğu (E7.01).

### SY5. Ayarlar (tek uygulama; Merkez ile birleşik: U1.04)
Her sayfa için alt maddeler: tasarım · D-Bus bağlantısı · QEMU senaryosu · Türkçe metin.
- [ ] SY5.01 Ağ ve internet: Wi-Fi (liste, gizli ağ, kurumsal/eduroam, QR ile katılma), mobil ağ
  (SIM'ler, APN, dolaşım, ağ türü), sıcak nokta, VPN (WireGuard/OpenVPN), uçak kipi, veri kullanımı.
- [ ] SY5.02 Bağlı cihazlar: Bluetooth (eşleştirme, ses profilleri), USB (şarj/MTP/USB ağı), yazıcılar,
  Pardus bilgisayar bağlantısı (E6.01), NFC.
- [ ] SY5.03 Ekran: parlaklık (otomatik), karanlık tema, gece ışığı, yazı boyutu, ölçek, yenileme
  hızı, döndürme, ekran zaman aşımı, AOD, duvar kâğıdı.
- [ ] SY5.04 Ses ve titreşim: ses düzeyleri, zil/bildirim sesleri, profiller, dokunma titreşimi.
- [ ] SY5.05 Bildirimler: uygulama başına izin, kilit ekranı gizliliği, rahatsız etme çizelgesi.
- [ ] SY5.06 Uygulamalar: liste, izinler (portallar), varsayılan uygulamalar, depolama, pil, arka plan izni.
- [ ] SY5.07 Pil: yüzde, kullanım (uygulama başına), şarj sınırı, tasarruf kipi, pil sağlığı.
- [ ] SY5.08 Depolama: kullanım, temizleme, SD kart.
- [ ] SY5.09 Gizlilik: gizlilik paneli (E5.01), konum, kamera/mikrofon izinleri, pano, çökme raporu.
- [ ] SY5.10 Güvenlik: kilit (PIN/parola/parmak izi), güvenlik duvarı (Merkez'deki), şifreleme durumu,
  USB veri kilidi, kilitliyken kapatma, acil SOS, güncelleme durumu.
- [ ] SY5.11 Hesaplar: çevrimiçi hesaplar (CalDAV/CardDAV, Nextcloud), e-posta.
- [ ] SY5.12 Erişilebilirlik: ekran okuyucu, büyüteç, renk filtreleri, hareketleri azaltma, tek elle.
- [ ] SY5.13 Dijital denge ve çocuk profili (E10.01).
- [ ] SY5.14 Sistem: dil ve bölge, klavye, tarih ve saat, kullanıcılar (misafir), yedekleme, geliştirici
  seçenekleri (SSH, USB ağı, günlükler), kabuk seçimi, fabrika ayarı.
- [ ] SY5.15 Sistem güncellemesi: kanal, indirme, sürüm notları, geri dönüş bilgisi (MS1.11).
- [ ] SY5.16 Telefon hakkında: model, cihaz katmanı (A/B), çekirdek, sürüm, IMEI, yasal bilgiler,
  kaynak kodu (GPL) bağlantısı, bilinen sorunlar (CK1.12), tanı raporu (E12.05).

### SY6. Temel uygulamaların ekranları
- [ ] SY6.01 Telefon: tuş takımı, son aramalar, kişiler, arama sırasında (sessiz, hoparlör, bekletme,
  tuş takımı, konferans), sesli mesaj. (gnome-calls uyarlaması; Çağrılar QEMU'da açılıyor: 07 ekranı)
- [ ] SY6.02 Mesajlar: konuşma listesi, konuşma, MMS ek, engellenenler.
- [ ] SY6.03 Kişiler: liste, kişi kartı, içe/dışa aktarma (VCF, SIM).
- [ ] SY6.04 Kamera: fotoğraf, video, QR, ayarlar; Galeri: albümler, görüntüleyici, düzenleme.
- [ ] SY6.05 Dosyalar: konumlar, SD/USB, paylaş.
- [ ] SY6.06 Saat: alarm, dünya saati, kronometre, zamanlayıcı (askıdan uyandırma E2.03).
- [ ] SY6.07 Takvim, Harita (çevrimdışı E19.01), Hava, Hesap makinesi, Not/Metin, Müzik, Video, Belge.
- [ ] SY6.08 Web tarayıcı (mobil kipi, PWA kısayolları E9.01).
- [ ] SY6.09 Pardus Mağaza: keşfet, kategori, arama, uygulama sayfası (izinler, rozetler), güncellemeler,
  kurulu uygulamalar, okul kipi (MS1.10, DR5.3).
- [ ] SY6.10 Pardus Mobil Merkezi: sistem, güvenlik, şifreleme, tanı (Rust; QEMU 04 ekranı) → Ayarlar ile birleşme.
- [ ] SY6.11 Geçiş yardımcısı (E8.01), Yedekleme (MS1.12).

### SY7. Akıllı tahta / tablet ekranları
- [~] SY7.01 Yatay ana ekran ve kilit ekranı (qemu-tahta.sh, 09-10 ekranları).
- [ ] SY7.02 Öğretmen paneli: ekran dondurma, beyaz tahta, yansıtma (T1.09).
- [ ] SY7.03 Sınav kipi giriş/çıkış ekranı (T1.06), misafir/öğrenci oturumu (T1.05).
- [ ] SY7.04 Dokunmatik kalibrasyon aracı (T1.03).

### SY8. Bilgisayar tarafı ekranlar
- [ ] SY8.01 Windows kurulum programı: cihaz bulma, model, imaj seçimi, doğrulama, onay, yazma, sonuç (E15.01).
- [ ] SY8.02 Tarayıcıdan kurulum sayfası (E15.02).
- [ ] SY8.03 Pardus masaüstünde telefon bağlantısı (E6.01).
- [ ] SY8.04 Öykünücü penceresi (E11.02).

## DR. Derinleştirme: tamamlanma tanımı, ölçütler, bağımlılıklar, ayrıntılı tasarımlar

### DR1. Tamamlanma tanımı (bir madde ne zaman `[x]` olur)

Bütün maddeler için: kod depoda · CI yeşil (Denetim + ilgili İmaj/Çekirdek iş akışı) ·
otomatik test ya da QEMU senaryosu eklendi · belgelendi (kullanıcıya dokunuyorsa
`KULLANICI.md`) · kanıt (CI numarası / ekran / cihaz) maddenin yanına yazıldı.
Katmana göre ek koşullar:

| Katman | Ek koşul |
|---|---|
| CK cihaz | tanım dosyası şema denetiminden geçti; cihazda (C) `CIHAZLAR.md` satırı dolduruldu |
| MÇ çekirdek | ilgili alt sistem cihazda doğrulandı; güç tüketimi ölçüldü; yapılandırma farkı belgelendi |
| S temel | QEMU'da güç kesilmesi / geri dönüş senaryosu geçti; `systemd-analyze security` puanı düşmedi |
| MS servis | D-Bus arayüzü belgelendi; servis yalıtımı (S1.09) uygulandı; QEMU'da duman testi |
| K kabuk | Qt'siz mantık birim testli; QEMU'da ekran görüntülü senaryo; erişilebilirlik adı ve odak sırası; Türkçe ve İngilizce metin |
| U uygulama | mobil uyum (360 px genişlik), karanlık tema, Türkçe çeviri, Flatpak ya da Pardus paketi |
| H Halium | kaynaktan derlendi (Y2.14 GPL); dalga 1 cihazında (C) doğrulandı |

### DR2. Ölçülebilir hedefler

Her sürümde ölçülür, `E12.07` panosunda yayımlanır. "Hedef" sürüm 1.0 içindir.

| Ölçü | Nasıl ölçülür | Hedef | Bugün |
|---|---|---|---|
| Açılış süresi (güç → kilit ekranı) | `systemd-analyze` + kilit "hazır" satırı | < 15 sn (cihaz), < 90 sn (QEMU, KVM'siz) | ölçülmedi |
| Kilit açma (PIN onayı → ana ekran) | günlük zaman damgaları | < 400 ms (PAM bekletmesi hariç) | ölçülmedi |
| Dokunma gecikmesi | yüksek hızlı kamera / presentation-time | < 50 ms | ölçülmedi |
| Hareket akıcılığı | presentation-time, kaçan kare | 60 fps, kaçan kare < %1 | ölçülmedi |
| Uygulama açılışı (dokunma → ilk kare) | günlük + toplevel olayı | < 1,5 sn (GTK4 uygulamaları) | ölçülmedi |
| Boşta bellek (kabuk + servisler) | `systemd-cgtop` / PSS | < 600 MB (3 GB RAM'li cihazda) | ölçülmedi |
| Bekleme pil tüketimi (ekran kapalı) | UPower geçmişi | < %1 / saat (modem bağlı) | ölçülmedi |
| Gelen aramada uyanma | askıdan aramaya zil | < 2 sn | ölçülmedi |
| İmaj boyutu | sıkıştırılmış rootfs | < 2 GB | ölçülecek |
| OTA delta | ardışık sürümler | < 200 MB (tipik), indirme sürdürülebilir | yok |
| Güncelleme güvenliği | güç kesilmesi testi (E12.02) | %100 açılır (yeni ya da eski yuva) | yok |
| Kritik güvenlik açığı düzeltme | CVE yayımından imaja | < 7 gün | süreç yok |
| Çekirdek yaşı (A katmanı) | yukarı akış LTS'ye fark | en çok 1 ara sürüm | 6.12.117 (Mobian ile aynı) |
| Erişilebilirlik | otomatik denetim (etiketsiz öğe) | 0 etiketsiz etkileşimli öğe | ölçülmedi |

### DR3. Bağımlılık zinciri (kritik yollar)

```
Telefon olarak kullanılabilirlik (M1):
  A2.04 ilk açılış ─▶ MÇ1.04 modem ─▶ MS1.01 arama / MS1.02 SMS / MS1.03 veri ─▶ K2.04 gelen arama ekranı
                   └▶ MÇ1.08 ses (arama yönlendirmesi CK1.07) ─────────────────┘
                   └▶ MÇ1.02 güç (askı/uyanma) ─▶ DR2 bekleme ve uyanma hedefleri

Güvenli sistem (M3):
  S1.03 araç kararı ─▶ S1.04 salt okunur kök ─▶ S1.05 şifreli veri ─▶ S2.01-S2.04 A/B OTA ─▶ MS1.11 OTA servisi
                                                                                         └▶ E12.02 güç kesilmesi testi

1:1 hareketler ve güçlü kilit (M5):
  K4.01 compositor ─▶ K4.02 protokoller ─▶ K4.03 pardusm-hareket-v1 ─▶ K4.04 1:1 hareketler
                                       └▶ K4.05 ext-session-lock ─▶ GL1.01 kilit ekranı geçişi
                                       └▶ K4.06 hwcomposer arka ucu ─▶ H5.01

Çok cihaz (M4, M6):
  H1.04 karar + H1.06 sunucu ─▶ H2 kaynaktan paketler (H2.18 flatpak engeli önce) ─▶ H3 genel sistem kabı
                              ─▶ CK1.03 cihaz tanımı ─▶ H4.01-H4.05 otomatik çekirdek/paket ─▶ H6 dalgalar
```

### DR4. İlk 12 hafta (öneri; her hafta sonunda CI kanıtı)

| Hafta | İş | Çıktı / kanıt |
|---|---|---|
| 1 | Kabuk 0.5 QEMU sonuçları; başarısız adımların düzeltilmesi | 05-10 ekranları, `[x]` K1.01-K1.06 |
| 1 | (C) OnePlus 6'ya kurulum: Mobian çekirdeğiyle ve kendi çekirdeğimizle | A2.04 açılış fotoğrafı/günlüğü |
| 2 | (C) Wi-Fi, ses, modem tanısı (`pardusm-tani --rapor`) | `CIHAZLAR.md` satırı |
| 2-3 | Bildirim sunucusu (K2.01) + çekmece (K2.02) | QEMU senaryosu: `notify-send` → kart → eylem |
| 3-4 | Hızlı ayarlar (K2.03) + parlaklık/ses (K2.08, K2.12) | QEMU ekranı; NM/BlueZ D-Bus testleri |
| 4-5 | Gelen arama ekranı (K2.04) + acil arama (K2.05) | (C) gerçek arama; QEMU'da sahte arama |
| 5-6 | Boşta karartma ve kilit (K2.07), güç profilleri (E17.03) | pil ölçümü (C) |
| 6-7 | Son uygulamalar (K3.01) screencopy ile | QEMU: 3 uygulama, kaydır, kapat |
| 7-8 | Cihaz tanımı şeması ve üretici (CK1.03-CK1.04), sdm845 tanıma taşınması | şema testi, aynı boot.img |
| 8-9 | İmaj aracı kararı (S1.03) ve QEMU'da salt okunur kök denemesi | karşılaştırma raporu |
| 9-10 | A/B OTA ilk sürüm (S2.01-S2.04) QEMU'da | güç kesilmesi testi (E12.02) |
| 10-11 | Windows kurulum programı ilk sürüm (E15.01) | Windows'ta deneme (C) |
| 11-12 | Compositor iskeleti (K4.01) QEMU'da Pixman ile | kabuk phoc yerine kendi compositor'ümüzde |

### DR5. Ayrıntılı tasarımlar

#### DR5.1 Cihaz tanımı şeması (CK1.03) — örnek

```yaml
# cihazlar/oneplus-enchilada/cihaz.yaml
kimlik: oneplus-enchilada
ad: "OnePlus 6"
aile: sdm845
katman: A                     # A: ana hat, B: Halium
destek: deneysel              # deneysel | gunluk | emekli
cekirdek:
  paket: linux-image-pardusm-sdm845
  ek: config/cekirdek/sdm845.ek
  dtb: qcom/sdm845-oneplus-enchilada.dtb
acilis:
  bicim: android-bootimg      # android-bootimg | uboot | uefi
  surum: 2
  sayfa: 4096
  taban: 0x00000000
  cmdline: "console=ttyMSM0,115200 quiet splash"
  ab: true
  araclar: [qbootctl]
ekran:
  cozunurluk: [1080, 2280]
  olcek: 2.5
  koseler: 28                 # px, yuvarlak köşe yarıçapı
  centik: {x: 420, y: 0, gen: 240, yuk: 80}
dokunmatik: {donus: 0, avuc_reddi: true, kenar_olu_bolge: 6}
ses: {ucm: "sdm845/OnePlus6", arama_yolu: "q6voice"}
modem: {bicim: qmi-qrtr, ims: arastirilacak}
sensorler: {ivme_donusumu: "1,0,0;0,-1,0;0,0,1"}
guc: {sarj_sinir_ma: 3000, termal: varsayilan}
firmware: {kaynak: droid-juicer}
bilinen_sorunlar:
  - "Kamera: libcamera desteği sınırlı"
  - "Parmak izi: sürücü yok"
```

Doğrulama: JSON Schema (CI), alanların tamamı için birim testi; üretilen dosyalar
(boot.img parametreleri, hwdb, UCM bağlantısı, compositor ayarı) altın dosyalarla karşılaştırılır.

#### DR5.2 OTA protokolü (S2, MS1.11)

- **Sunucu:** salt statik dosyalar (CDN/ayna dostu). `kanal/<kararlı|deneme|gece>/<aile>/dizin.json`
  (imzalı: minisign/OpenPGP ayrık imza), içinde sürüm, en düşük kaynak sürüm, tam imaj ve delta
  adresleri, SHA256, boyut, sürüm notları, aşamalı dağıtım yüzdesi, geri çekme bayrağı.
- **İstemci (`pardusm-guncelle` servisi):** zamanlayıcıyla denetler; ölçülü ağda ve pil < %30'da
  indirmez (ayarlanabilir); indirmeyi sürdürülebilir yapar (HTTP Range); imzayı ve SHA256'yı
  doğrular; etkin olmayan yuvaya yazar; "bir kez dene" işaretler; yeniden başlatmayı kullanıcıya bırakır
  (gece kipi isteğe bağlı).
- **Sağlık denetimi:** açılıştan sonra 5 dk içinde kabuk hazır + ağ + (telefonsa) modem; geçerse
  yuva kalıcı, geçmezse önceki yuvaya otomatik dönüş ve kullanıcıya bildirim.
- **Aşamalı dağıtım:** cihaz kimliğinden türetilmiş (anonim) sayı ile %1 → %10 → %50 → %100.
- **Gizlilik:** sunucuya yalnızca dosya isteği gider; kimlik, telemetri yok.
- **Test:** QEMU'da A/B, güç kesilmesi (E12.02), bozuk imza reddi, geri çekme.

#### DR5.3 Pardus Mağaza (MS1.10)

- Kaynaklar: Pardus Mobil Flatpak deposu (imzalı, kendi derlememiz) + isteğe bağlı Flathub
  (kullanıcı açar); sistem bileşenleri mağazada görünmez (OTA ile gelir).
- Her uygulama için: mobil uyum etiketi (360 px, dokunma; otomatik test E11.05), izinler
  (portallar) kurulumdan önce Türkçe gösterilir, yaş/okul profili etiketi, kaynak kodu bağlantısı.
- "Pardus onaylı" etiketi: kaynaktan derlenmiş, gözden geçirilmiş, izinleri gerekçeli.
- Okul kipi: yönetici listesi dışındaki uygulamalar kurulamaz (E10.02).
- Güncellemeler arka planda, ölçülü ağda bekler; geri alma (Flatpak önceki sürüm).

#### DR5.4 Bildirim sunucusu (K2.01) ve çekmece (K2.02)

- Belirtim: freedesktop Notifications 1.2: eylemler, gövde biçimlendirmesi, simge/görsel,
  aciliyet, kalıcılık; ek: satır içi yanıt (`x-pardusm-inline-reply`), gruplama (uygulama
  ve konuşma), "sonra hatırlat".
- Süreç: kabukta ayrı süreç (`--bildirim`), D-Bus adını alır; geçmiş şifreli veri bölümünde.
- Kilit ekranında: gizlilik ayarına göre (tam / yalnızca uygulama adı / hiç).
- Rahatsız etme: zaman çizelgesi, istisnalar (yıldızlı kişiler, alarmlar, acil uyarılar E1.07
  her zaman geçer).
- Çekmece: üst kenardan yaylı aşağı çekme; üstte hızlı ayarlar, altta bildirimler; kartı
  yana atarak kapatma (yay), uzun basınca uygulama bildirim ayarı.
- Test: QEMU'da `notify-send` ile aciliyet, eylem, kilit ekranı gizliliği senaryoları.

#### DR5.5 Hızlı ayarlar (K2.03)

- Her kutu bir D-Bus servisine bağlı: NetworkManager (Wi-Fi, mobil veri, uçak), BlueZ,
  geoclue/portal (konum), feedbackd (sessiz/titreşim), iio-sensor-proxy + compositor
  (döndürme kilidi), logind/backlight (parlaklık), PipeWire (ses), feneri (LED sınıfı).
- Dokun = aç/kapa, uzun bas = ayrıntı sayfası (ör. Wi-Fi ağları listesi kabuk içinde).
- Durum değişimleri D-Bus sinyalleriyle (yoklama yok); kutu düzeni kullanıcıyla düzenlenebilir.

#### DR5.6 Son uygulamalar (K3.01)

- Kaynak: wlr-foreign-toplevel (liste) + ext-image-copy-capture / wlr-screencopy (kart görüntüsü;
  uygulama arka plana geçerken son kare saklanır).
- Ayrı süreç (`--son`), overlay katmanı; gezinme çubuğunda sürükle-bırak ile açılır
  (`hareket::Niyet::SonUygulamalar`).
- Kartlar yatay, yay fizikli kaydırma; yukarı atınca `close`; dokununca `activate`; "Tümünü kapat".
- Kendi compositor'ümüzde (K4.04) kartlar canlı pencerelerin kendisi olur (pardusm-hareket-v1 sahnesi).

#### DR5.7 Compositor (K4)

- wlroots 0.18 sahne grafiği (`wlr_scene`), tek çıktı öncelikli; çıktı döndürme ve ölçek
  CK tanımından; layer-shell katmanları; xdg-activation ile odak hırsızlığına karşı koruma.
- Kabuk süreçleri compositor tarafından başlatılır ve ayrıcalıklı protokoller (`pardusm-hareket-v1`,
  ext-session-lock, foreign-toplevel yönetimi) yalnızca onlara açılır (`WAYLAND_SOCKET` ile).
- Hareket: kenar dokunuşu `pardusm_kenar_v1`'e; sahne durumu çift tamponlu.
- Çökme kurtarma: compositor çökerse systemd yeniden başlatır; kilit ekranı ext-session-lock
  sayesinde yeniden kilitli açılır; açık uygulamalar kaybedilir (Wayland sınırı; belgelenir).
- Test: QEMU'da Pixman ile, birim testleri (sahne yerleşimi), protokol uyumluluk testleri.

#### DR5.8 İmaj aracı karar ölçütleri (S1.03)

| Ölçüt | Ağırlık | Soru |
|---|---|---|
| Pardus 25'te paketli mi | yüksek | dış bağımlılık gerekir mi |
| A/B ve geri dönüş | yüksek | yuva yönetimi yerleşik mi |
| Delta güncelleme | orta | indirme boyutu |
| İmza ve doğrulama | yüksek | dm-verity / imzalı paket |
| Android boot.img ve U-Boot cihazları | yüksek | önyükleyiciyle uyum |
| Halium (rootfs.img düzeni) | orta | B katmanında kullanılabilir mi |
| Kurtarma ve fabrika ayarı | orta | veri bölümü ayrımı |
| Bakım ve topluluk | orta | uzun vade |

Adaylar: `systemd-sysupdate` + `systemd-repart`, RAUC, OSTree. Karar bir karşılaştırma raporuyla
(QEMU'da her birinin denemesi) proje sahibine sunulur.

#### DR5.9 Halium sürüm eşlemesi (H1.05)

| Android vendor sürümü (cihazın) | API | Halium | Genel sistem kabı | Not |
|---|---|---|---|---|
| 9 | 28 | 9 | ayrı (eski) | yalnızca talep olursa |
| 10 | 29 | 10 | ayrı | `miatoll` (dalga 1) |
| 11 | 30 | 11 | ayrı | |
| 12 / 12L | 31 / 32 | 12 | GSI tabanlı | öncelik |
| 13 | 33 | 13 | GSI tabanlı | öncelik |
| 14 | 34 | (topluluk) | araştırma | Droidian API 34 paketleri var |

Cihazın vendor bölümü sürümü (H4.06 uyumluluk denetleyicisi) hangi kabın kullanılacağını belirler.

## Zaman çizelgesi ve kilometre taşları

Süreler bir kişilik çekirdek ekip + yapay zekâ desteği varsayımıyla, gerçekçi aralıklardır.

| Taş | İçerik | Ön koşul | Tahmini |
|---|---|---|---|
| M0 | Kabuk 0.5 QEMU'da tam doğrulama; kendi sdm845 çekirdeği derlemesi | — | günler |
| M1 | **OnePlus 6'da ilk açılış** (A2.04) ve temel telefon işlevleri (A2.05-A2.07) | (C) cihaz | 2-6 hafta |
| M2 | Kabuk G1 (bildirim, hızlı ayarlar, gelen arama, karartma) | M0 | 1-2 ay |
| M3 | İmaj tabanlı sistem ve A/B güncelleme (S1-S2) | (K) S1.03 | 2-3 ay |
| M4 | Halium yeniden açılış: kendi H2 paketlerimiz + dalga 1 (`miatoll`) | (K) H1.04, (C) | 2-4 ay |
| M5 | Kendi compositor'ümüz (K4) + 1:1 hareketler; Halium hwcomposer | M2 | 3-6 ay |
| M6 | (S) Kendi Halium sistem kabı + "bir günde port" + dalga 2 | M4, (S) | 3-6 ay |
| M7 | Akıllı tahta ürünü (T) ve okul pilotu | M2, (K) | 3-6 ay |
| M8 | 1.0: güvenlik denetimi, yayımlanmış depo, 10+ cihaz "günlük kullanım" | hepsi | 12-18 ay |

**Kritik yol:** M1 (gerçek cihazda ilk açılış). Kabuk ve Halium ne kadar iyi olursa olsun,
bir telefonda arama yapılamadan "herkes kullanabilir" denemez. Öneri: M1'e öncelik.

## Riskler

| Risk | Olasılık | Etki | Önlem |
|---|---|---|---|
| OnePlus 6'da beklenmedik donanım sorunu | orta | yüksek | Mobian topluluğu; Poco F1 yedek; USB ağıyla uzaktan tanı |
| Halium bakım yükü (cihaz başına çekirdek) | yüksek | yüksek | otomasyon (H4), topluluk bakımcıları, emeklilik politikası |
| Derleme sunucusu bulunamaması | orta | orta | Droidian ikilileriyle devam (imza doğrulamalı), Android kabını erteleme |
| Ad/marka sorunu | orta | yüksek | Y1.01 kararı erken |
| Tek geliştirici yükü | yüksek | yüksek | açık süreç, belgeler, küçük ve test edilmiş adımlar |
| Banka/kamu uygulamalarının çalışmaması | kesin | orta | baştan dürüst beyan; web uygulamaları |

## Bekleyen kararlar (proje sahibi)

1. Y1.01 Proje adı ve marka (ULAKBİM ile işbirliği mi, bağımsız ad mı).
2. H1.04 Halium yolunun yeniden açılması ve zamanı (bu plan: M1'den sonra).
3. H1.06 / Ç1.03 Derleme sunucusu.
4. S1.03 İmaj ve güncelleme aracı.
5. S2.09 Depo ve güncelleme yayın yeri.
6. T bölümü için ETAP / okul işbirliği.
7. Gerçek cihaza yazma zamanları (her biri ayrı onay).
