# Pardus Mobil mimarisi

Sürüm: 2026-12-15. Bu belge sistemin katmanlarını, her katmanın görevini ve sınırını anlatır.
Yapılacak işler madde kimlikleriyle [`ANA-PLAN.md`](ANA-PLAN.md)'dedir (her katmanın yanında
bölüm harfi). Kabuğun ayrıntısı: [`KABUK-TASARIM.md`](KABUK-TASARIM.md).

## Katmanlar

```
┌──────────────────────────────────────────────────────────────────────────────────────────┐
│ 6. UYGULAMALAR (U)        Telefon · Mesajlar · Kamera · Ayarlar · Pardus Mağaza · Flatpak │
├──────────────────────────────────────────────────────────────────────────────────────────┤
│ 5. KABUK VE DENEYİM (K)   kilit · durum çubuğu · bildirimler · hızlı ayarlar · ana ekran  │
│                           gezinme · son uygulamalar   (C++ / Qt Widgets, ayrı süreçler)   │
│                           pardusm-compositor (Wayland, wlroots)                           │
├──────────────────────────────────────────────────────────────────────────────────────────┤
│ 4. MOBİL SERVİSLER (MS)   Telefon/SMS · Mobil veri · Wi-Fi · Bluetooth · Kamera · Konum    │
│                           Bildirim · Pardus Mağaza · OTA · Yedekleme · Cihaz güvenliği    │
├──────────────────────────────────────────────────────────────────────────────────────────┤
│ 3. PARDUS MOBİL TEMEL (S) Debian 13 / Pardus 25 · systemd · imaj tabanlı salt okunur kök  │
│                           A/B · dm-verity · şifreli veri · PipeWire · NetworkManager ...  │
├──────────────────────────────────────────────────────────────────────────────────────────┤
│ 2. MOBİL ÇEKİRDEK (MÇ)    Ana hat (mainline) Linux 6.x+: güç · modem · DRM/KMS · Mesa GPU  │
│                           ses (q6dsp) · kamera (libcamera SoftISP) · sensör · güvenlik     │
├──────────────────────────────────────────────────────────────────────────────────────────┤
│ 1. CİHAZ KATMANI (CK)     her cihaza ayrı: aygıt ağacı · panel · dokunmatik · ses UCM      │
│                           kamera ayarı · modem ayarı · firmware politikası · açılış        │
└──────────────────────────────────────────────────────────────────────────────────────────┘
```

**Kural:** her katman yalnızca bir altındakine dayanır ve standart arayüzlerle konuşur
(çekirdek ABI'si, D-Bus, Wayland protokolleri, freedesktop belirtimleri). Cihaz farkı
yalnızca 1. ve 2. katmandadır; 3-6. katmanlar her cihazda **aynı ikililerdir**. Bu yüzden
bir uygulama ya da kabuk değişikliği bütün cihazlara tek seferde gider.

### Sık karıştırılanlar

| | Görevi | Android karşılığı | Pardus Mobil'de |
|---|---|---|---|
| systemd | açılış (init), servis yönetimi, oturum (logind), günlük (journald), zamanlayıcılar | `init` + `servicemanager` | kalır; yeni özellikleri kullanılır (aşağıda) |
| Wayland | ekran protokolü: pencereler, girdi, çizim | SurfaceFlinger + InputFlinger | kalır; compositor `pardusm-compositor` |
| D-Bus | servisler arası mesajlaşma | Binder | kalır |
| PipeWire | ses ve görüntü akışları | AudioFlinger + CameraService | kalır |

systemd ile Wayland birbirinin yerine geçmez; ikisi farklı katmanlardadır ve birlikte çalışır.

---

## 1. Cihaz katmanı (CK) — her cihaza ayrı

Her cihaz (ya da yakın modellerden oluşan aile) **tek bir cihaz paketi** ve **tek bir cihaz
tanımı** ile gelir: `paketler/pardusm-cihaz-<kod>` ve `cihazlar/<kod>/cihaz.yaml`.

Cihaz tanımı (hedef biçim; bugün `cihaz.conf` + `sdm845.conf` model tablosu):

| Alan | Örnek (OnePlus 6) | Kullanan |
|---|---|---|
| kimlik | `oneplus-enchilada`, aile `sdm845` (ana hat) | her yer |
| çekirdek | paket `linux-image-*-pardusm-sdm845`, ek `config/cekirdek/sdm845.ek` | MÇ, açılış |
| aygıt ağacı | `qcom/sdm845-oneplus-enchilada.dtb` | açılış |
| açılış | boot.img v0 (DTB ekli, `sdm845.conf`), sayfa 4096, taban/ofsetler, cmdline, A/B, `qbootctl` | `pardusm-bootimg`, `telefona-yaz.sh` |
| ekran | panel türü (OLED/LCD), çözünürlük, ölçek (2.5), yenileme hızı, yuvarlak köşe ve çentik maskesi | compositor, kabuk |
| dokunmatik | sürücü, eksen dönüşümü, avuç reddi, kenar ölü bölge | compositor |
| ses ve video | ALSA UCM profili, arama yönlendirmesi, AEC kazançları, V4L2 donanım video çözücü | PipeWire/WirePlumber, oynatıcılar |
| kamera | libcamera boru hattı, sensör ayarları (IPA/3A), ön/arka | kamera servisi |
| modem | QRTR/QMI, rmnet, 464XLAT, IMS/VoLTE durumu, SSR kurtarma, APN ayarları | ModemManager |
| güç ve termal | şarj akımı/sysfs %80 kesme yolu, termal bölge haritası, askıya alma tuhaflıkları | MÇ, güç/termal servisi |
| firmware | kaynağı (telefonun kendi bölümleri: droid-juicer), asla imajda değil | ilk açılış |
| sensörler | ivme ekseni dönüşümü, yakınlık eşiği, ışık ölçeği | iio-sensor-proxy |
| bilinen sorunlar | kamera yok, parmak izi yok … (kullanıcıya dürüst liste) | Merkez, belgeler |

Cihaz katmanının ürettiği her şey (`boot.img`/U-Boot/UEFI parametreleri, UCM2, `hwdb` kuralları,
termal ve quirk dosyaları) bu tanımdan **otomatik** üretilir; elle tutulan dosya en aza iner.

## 2. Mobil çekirdek (MÇ) — yalnızca ana hat (mainline) Linux

Pardus Mobil yalnızca **ana hat Linux 6.x+ LTS** çekirdeği ve özgür sürücü yığınıyla çalışır
(karar `H1.04`, 2026-12-15; Halium kapsam dışıdır). Tek bir SoC ailesi çekirdeği + aygıt ağacı
(`.dtb`) onlarca telefon ve tableti destekler. Kendi derlememiz: `scripts/cekirdek-derle.sh`
(Pardus 25 araç zinciri, kaynak doğrulamalı, `dtbs_check` temiz).

Alt sistemler ve üst katman arayüzleri:

| Alt sistem | Ana hat Linux sürücü yığını | Üst katmana arayüz |
|---|---|---|
| Güç yönetimi | `RPMh`/PSCI, `cpuidle`, `cpufreq`/EAS, `devfreq`, `interconnect`, termal, `s2idle` | `logind`, `power-profiles-daemon`, `upower` |
| Pil ve şarj | `qcom` fuel gauge / charger sürücüleri, sysfs `%80` şarj kesme | `UPower` |
| Modem ve mobil veri | `QRTR`, `QMI`, `rmnet`, `IPA`, `rmtfs`, `tqftpserv` | `ModemManager` + `clatd` (464XLAT) |
| Ekran | DRM/KMS, MIPI-DSI panel sürücüleri, `backlight`, VRR | Wayland (`pardusm-compositor`) |
| GPU | Tam özgür Mesa: `freedreno`/`turnip`, `panfrost`/`panthor`, `etnaviv`, `intel`/`amdgpu` | OpenGL ES 3.2, Vulkan 1.3 (`dma-buf`) |
| Dokunmatik | `input`, `i2c-hid`, ana hat dokunmatik sürücüleri | `libinput` → compositor |
| Ses ve mikrofon | `ASoC`, `q6dsp`/`q6voice`/`AudioReach`, `ALSA UCM2` | `PipeWire` + `WirePlumber` |
| Kamera | `V4L2`, `CAMSS`/`CCI`, ana hat sensör sürücüleri + `libcamera` `SoftISP` | `PipeWire` / `libcamera` |
| Video hızlandırma | `V4L2` stateful/stateless (`qcom-venus`/`qcom-iris`/`hantro`) | `GStreamer` / `FFmpeg` / `dma-buf` |
| Sensörler | `IIO` (`qcom-ssc` / I2C) | `iio-sensor-proxy` |
| Wi-Fi / Bluetooth | `ath10k`/`ath11k`/`wcn36xx`, `hci_qca` (`droid-juicer`/`linux-firmware`) | `NetworkManager`, `BlueZ` |
| Konum | `QMI LOC` / çekirdek `gnss` alt sistemi | `geoclue` |
| Titreşim / LED | `input-ff`, `leds` | `feedbackd` |
| Bellek ve depolama | `zram`, `MGLRU`, `PSI`, F2FS/ext4, `fscrypt` v2 | `systemd-oomd`, BFU/AFU |
| Güvenlik | `lockdown`, `Landlock`, `AppArmor`, `dm-verity`, ARM64 `PAC`/`BTI`, `KSPP` | sistem politikaları |

## 3. Pardus Mobil Temel (S) — Debian 13 / Pardus 25 tabanı

Bugün: mmdebstrap ile Pardus 25 kök dosya sistemi, imzalı Pardus Mobil deposu, LUKS
(deneysel), güvenlik duvarı, otomatik güvenlik güncellemeleri. Hedef:

| Bileşen | Hedef | Neden daha iyi |
|---|---|---|
| Kök dosya sistemi | salt okunur, imzalı (dm-verity), A/B | bozulmaz; güncelleme yarıda kalsa telefon açılır |
| Veri | ayrı şifreli bölüm (LUKS2, argon2id), fabrika ayarı = silme | kayıp/çalıntıda veri korunur |
| Açılış ve kurtarma | `systemd-repart`, sağlık denetimi, otomatik geri dönüş, 3 hata bootloop koruması ve kurtarma | güncelleme veya arızada telefon kilitlenmez |
| Güncelleme | `systemd-sysupdate` ya da RAUC (karar `S1.03`), delta, imzalı, yerel LAN/USB OTA | küçük indirme, ölçülü ağda bekleme, okul ağı uyumu |
| Güç ve termal | `s2idle` derin uyku, Doze zamanlayıcı birleştirme, cgroup freezer, kademeli `thermald` | `< %1/saat` bekleme pili, aşırı ısınma koruması |
| Bellek ve depolama | `zram` + `systemd-oomd` (PSI) + cgroup sınırı + F2FS/ext4 flaş koruması + `fscrypt` BFU/AFU | donma yok; BFU'da alarm/112 çalışır, veri şifreli |
| Servisler | systemd yalıtımı (`ProtectSystem`, `PrivateTmp`, `NoNewPrivileges`, seccomp) | servis ele geçirilse bile sınırlı |
| Ses / görüntü | PipeWire + WirePlumber (arama sesi yönlendirmesi dahil) | tek yığın, düşük gecikme |
| Ağ | NetworkManager + ModemManager, sıcak nokta, ölçülü bağlantı | standart, belgeli |
| Uygulamalar | Flatpak (yalıtılmış) + portallar; sistem paketleri ayrı | uygulama güncellemesi sistemi bozmaz |
| Geliştirici | isteğe bağlı root'lu Pardus kapsayıcısı (apt) | sistemi bozmadan tam Debian |
| Dil | Türkçe öncelikli, yerel ayar ve klavye ilk açılışta | Türkiye için |

## 4. Mobil servisler (MS)

Her servis bir systemd hizmeti + D-Bus arayüzüdür; kabuk ve uygulamalar yalnızca bu arayüzü
görür (cihaz farkını bilmez).

| Servis | Yığın | Kabuktaki karşılığı |
|---|---|---|
| Telefon | ModemManager + gnome-calls (VoLTE/VoWiFi durumu cihaza göre, 2G kapatma) | gelen arama ekranı, kilitliyken acil arama |
| SMS / MMS / AFAD | ModemManager + chatty + Cell Broadcast acil uyarı + UnifiedPush | bildirim, satır içi yanıt, tam ekran afet uyarısı |
| Mobil veri | ModemManager + NetworkManager + `clatd` (464XLAT IPv6), Türk operatör APN'leri | hızlı ayarlar, veri sayacı |
| Wi-Fi | NetworkManager + `wpa_supplicant`/`iwd`, WPA3, sıcak nokta, captive portal penceresi | hızlı ayarlar, yalıtılmış giriş |
| Bluetooth ve paylaşım | BlueZ + PipeWire (A2DP/HFP/LC3), OBEX, yerel hızlı paylaşım (mDNS/HTTPS) | hızlı ayarlar, paylaşım menüsü |
| Ses odağı | WirePlumber mobil politika kuralları (arama/navigasyon/medya önceliği, akış sesleri) | ses göstergesi, ses çıkışı seçici |
| Kamera ve ortam | `libcamera` (`SoftISP`) + PipeWire + ortam dizinleyici + Çöp Kutusu | kamera kısayolu, galeri, belge/QR tarama |
| Konum | `geoclue` + portal izni (kesin/yaklaşık, tek seferlik) | konum göstergesi |
| Bildirim | `org.freedesktop.Notifications` (kabuk sunucusu; kanallar, 24 saat geçmiş) | çekmece, kilit ekranı, odaklanma kipleri |
| **Pardus Mağaza** | Flatpak + imzalı Pardus Mobil deposu, yaş/okul profilleri, güvenlik iptal listesi | mağaza uygulaması, güncelleme bildirimi |
| **OTA** | sistem imajı güncellemesi (`S2`) + istemci servisi + sunucu (imzalı dizin, kanallar, LAN/USB) | Ayarlar güncelleme sayfası |
| Yedekleme ve aktarım | artımlı şifreli yedek + arka plan aktarım yöneticisi + Android geçiş yardımcısı | Ayarlar, Hoş Geldin |
| Kimlik ve güvenlik | `pardusm-guvenlik-servisi`, `Secret Service`/Passkeys (FIDO2), USBGuard, ince izinler, BFU/AFU | kilit ekranı, güvenlik durumu panosu |
| Çoklu profil ve MDM | Kişisel / İş / Çocuk / Misafir profilleri + okul QR MDM + niyet yönlendiricisi | profil değiştirici, sınav/sınıf kipi |

## 5. Kabuk ve deneyim (K)

Ayrıntı: [`KABUK-TASARIM.md`](KABUK-TASARIM.md). Özet: C++ / Qt 6 Widgets, QML yok; kilit
ekranı, durum çubuğu, gezinme çubuğu ve ana ekran ayrı süreçler (0.5.0 yazıldı); kendi
compositor'ümüz `pardusm-compositor` (wlroots) ve `pardusm-hareket-v1` ile prototipteki 1:1
hareketler; aynı kabuk telefon, tablet ve akıllı tahtada kendini uyarlar.

## 6. Uygulamalar (U)

GNOME mobil uygulamaları (Telefon, Mesajlar, Kişiler, Web, Harita …), kendi uygulamalarımız
(Merkez, Hoş Geldin), Pardus Mağaza üzerinden Flatpak. Android uygulamaları isteğe bağlı
(Waydroid); banka uygulamaları hedef değil.

---

## Neyi daha iyi yapıyoruz (özgün yanlar)

1. **Tek ikili, çok cihaz:** 3-6. katmanlar her cihazda aynı; cihaz farkı tek `cihaz.yaml` tanımında, çekirdek SoC ailesi başına tek.
2. **Yalnızca ana hat Linux ve özgür sürücüler:** Eski Android çekirdekleri, `libhybris` ve kapalı blob köprüleri yok; güncel 6.x+ LTS çekirdek, tam güvenlik yamaları ve yukarı akışla sürdürülebilir ömür.
3. **Her şey kaynaktan ve denetlenebilir:** Pardus 25 araç zinciri, internetsiz chroot derleme,
   imza + SHA256 zinciri, eksiksiz GPL kaynak düzeni.
4. **Bozulmayan sistem:** salt okunur imzalı kök, A/B, sağlık denetimi, otomatik geri dönüş.
5. **Özgün kabuk:** QML'siz, ayrı süreçli, çökmede kilitli dönen kilit ekranı, yay fizikli
   hareketler, akıllı tahtaya kadar uyarlanan düzen, Türkçe arama.
6. **Türkiye için:** Türkçe öncelikli, Türk operatör APN'leri, e-Devlet/EBA kısayolları, okul
   tahtaları ve kiosk/sınav kipi, KVKK'ye uygun telemetrisiz tasarım.
7. **Test edilmeden "çalışıyor" denmez:** her özellik QEMU'da ekran görüntüsüyle, cihazda
   laboratuvarda doğrulanır; kanıt planda yazılıdır.
