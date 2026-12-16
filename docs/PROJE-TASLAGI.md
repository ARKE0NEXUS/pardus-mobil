# Pardus Mobil (PardusM) — Yönetici Proje Taslağı ve Stratejik Teklif

> **Yasal ve Kurumsal Bildirim:** "Pardus" adı ve logosu TÜBİTAK'a aittir. Bu çalışma mevcut
> aşamasında bağımsız, kamuya açık bir özgür yazılım projesidir ve TÜBİTAK ULAKBİM'in resmî
> ürünü değildir. Kurumsal işbirliği, resmî adlandırma ve marka yönetişimi bu belgenin
> **12. Bölüm (Yönetici Karar Masası — `Y1.01`)** kapsamında ele alınmaktadır.

| Belge Alanı | Bilgi |
|---|---|
| **Proje Adı (Geçici)** | Pardus Mobil (PardusM) — Özgür, Ana Hat Linux Tabanlı Mobil İşletim Sistemi |
| **Belge Türü** | Yönetici Proje Taslağı, Teknik Mimari Teklifi ve Uygulama Programı |
| **Sürüm / Tarih** | 1.0 · 16 Aralık 2026 |
| **Lisans Modeli** | GNU GPL-3.0-or-later (Tam kaynak erişimi, sıfır lisans kilidi) |
| **Taban Platform** | Pardus 25 (`yirmibes`, Debian 13 tabanlı) · `arm64` ve `amd64` (`x86_64`) |
| **Çekirdek Stratejisi** | %100 Ana Hat (Mainline) Linux 6.12+ LTS + Tam Özgür Sürücü Yığını (Halium yok) |
| **Arayüz / Uygulama Yığını** | Özgün C++17 / Qt 6 Widgets çok süreçli kabuk (QML yok) + `wlroots` compositor + Rust/GTK4 sistem uygulamaları |
| **Açık Kaynak Deposu** | https://github.com/ARKE0NEXUS/pardus-mobil (Herkese açık, canlı CI/CD) |
| **Ayrıntılı Teknik Plan** | [`docs/ANA-PLAN.md`](ANA-PLAN.md) (619 etkin ana madde · alt şablonlarla ≈ 1.050 iş kalemi) |

---

## 1. Yönetici Özeti

### 1.1 Stratejik Problem
Günümüzde akıllı telefon ve mobil uç nokta ekosistemi küresel ölçekte iki kapalı/yarı-kapalı platformun (Google Android/GMS ve Apple iOS) mutlak hâkimiyeti altındadır. Bu bağımlılık kamu kurumları, Ar-Ge kuruluşları, eğitim ekosistemi ve bireysel kullanıcılar açısından dört yapısal risk doğurmaktadır:

1. **Veri Egemenliği ve Telemetri Riski:** Kapalı sistem bileşenleri, bulut bağımlı kimlik/bildirim altyapıları ve denetlenemeyen telemetri akışları KVKK ve ulusal siber güvenlik ilkeleriyle çelişmektedir.
2. **Yapay Donanım Eskitme ve Ekonomik Kayıp:** Ticari mobil üreticiler cihaz desteğini genellikle 2–4 yıl ile sınırlamakta; çalışan donanımlar güvenlik yaması alamadığı için atıl kalmakta ve yüksek ithalat/e-atık maliyeti oluşmaktadır.
3. **Eski Android Çekirdeği (Halium) Çıkmazı:** Geleneksel açık kaynak mobil girişimlerin çoğu üreticinin terk ettiği 4.9/4.14/5.4 Android çekirdekleri ve kapalı `libhybris` katmanlarına bağımlıdır. Bu yaklaşım zamanında CVE yaması almayı, modern çekirdek güvenliğini ve sürdürülebilir cihaz ölçeklemesini imkânsız hâle getirmektedir.
4. **Ulusal Afet, Eğitim ve Kurum Gereksinimlerinde Eksiklik:** Türkiye'nin deprem/afet haberleşme ihtiyacı (AFAD hücre yayını, şebekesiz iletişim), yerel kamu dijital servisleri (e-Devlet, e-İmza/AKİS, MEB/ETAP) ve kurumsal cihaz yönetimi tek bir denetlenebilir mobil tabanda karşılanamamaktadır.

### 1.2 Önerilen Çözüm: Pardus Mobil
Pardus Mobil, **Pardus 25 (`yirmibes`)** üzerine inşa edilen, **yalnızca ana hat (mainline) Linux çekirdeği ve özgür sürücü yığınıyla** çalışan, telefon, tablet ve dokunmatik akıllı tahtalara tek kaynaktan uyarlanan, **bozulmayan (imaj tabanlı `dm-verity` + A/B OTA)**, **sıfır telemetrili** ve **yüksek güvenlikli** yeni nesil bir özgür mobil işletim sistemidir.

Projenin farkı yalnızca "bir Linux dağıtımını telefona portlamak" değil; uçtan uca modern bir mobil işletim sistemi mühendisliği sunmasıdır:
- **Tek Kök Dosya Sistemi, Çoklu Cihaz ve Mimari:** `arm64` telefonlar/tabletler ile `amd64` UEFI tablet/akıllı tahtalar aynı 3–6. katman ikililerini paylaşır; donanım farkı yalnızca şema doğrulamalı `cihaz.yaml` katmanında kalır.
- **Özgün, Hafif ve Güvenli Kabuk (`pardusm-kabuk`):** QML / JavaScript çalışma zamanı olmadan saf **C++17 + Qt 6 Widgets** ile yazılmış, her bileşeni (kilit ekranı, durum çubuğu, bildirim/hızlı ayarlar, gezinme, son uygulamalar, ana ekran) ayrı Wayland süreçleri olarak çalışan, çökme yalıtımlı özgün mobil arayüz.
- **Sıfır Güven / Savunma Seviyesi Mimari:** `LUKS2` + `fscrypt` BFU/AFU veri koruması, salt okunur `dm-verity` kök, `nftables` güvenlik duvarı, `USBGuard`, `systemd` servis yalıtımı, `ASan/UBSan/libFuzzer` CI kapısı, `SPDX SBOM` ve kamu/kurumlar için **Yüksek Güvence Profili + Uzaktan Tasdik + PQC** yol haritası.

### 1.3 Bu Bir Fikir Sunumu Değil: Kanıtlanmış Çalışan Altyapı
Pardus Mobil, kâğıt üzerindeki bir taslak değil; **16 Aralık 2026 itibarıyla GitHub Actions üzerinde her gönderimde otomatik derlenen, test edilen ve sanal cihazlarda açılıp görsel olarak doğrulanan** çalışan bir sistemdir:

- **14.800+ satır özgün kaynak kodu** (`7.707` satır C++17, `1.480` satır Rust, `3.841` satır Shell, `1.821` satır Python).
- **11 sistem paketi** (`pardusm-*`), **3 özgün uygulama/kabuk** (`pardusm-kabuk 0.6.0`, `pardusm-merkez 0.4.1`, `pardusm-hosgeldin 0.4.0`), **4 cihaz hedefi** (`qemu`, `qemu-amd64`, `amd64-uefi`, `sdm845`).
- **Tamamen internetsiz, kaynak doğrulamalı derleme hattı:** Tüm Rust ve C++ paketleri Pardus 25 chroot'unda yalnızca Pardus deposu paketleriyle derlenir; `6.12.117-pardusm-sdm845` ana hat çekirdeği kaynaktan 539 saniyede üretilmiştir (CI `49606637932`).
- **Otomatik doğrulama kültürü:** Hiçbir özellik CI/QEMU veya gerçek cihaz kanıtı olmadan "tamamlandı" sayılmaz. `LUKS2` disk şifreleme, zorunlu parola değişimi, kilit/ana ekran/tahta arayüzleri ve `x86_64` imajı CI'da kanıtlanmıştır.

### 1.4 Yönetici Güveni İçin Dürüst Kapsam Sınırları
Proje gerçekçi olmayan vaatlerden özellikle kaçınır:
- **Google Play Services / Play Integrity gerektiren uygulamalar** (çoğu ticari mobil bankacılık uygulaması, Widevine L1 DRM, NFC HCE banka ödemesi) teknik olarak üçüncü taraf özgür işletim sistemlerine kapalıdır ve **hedef kapsamı dışındadır**. Kamu hizmetleri yalıtılmış PWA katmanı (`e-Devlet`, `MHRS`, `e-Nabız`, `EBA`, `UYAP`) ile desteklenir.
- **Kapalı sürücülü MediaTek telefon SoC'leri** ana hat desteği eksikliği nedeniyle kapsam dışıdır; strateji açık/ana hat olgunluğu yüksek **Qualcomm Snapdragon**, **Rockchip/NXP açık donanım** ve **`x86_64` UEFI** cihazlar üzerine kuruludur.
- **Kritik Yol (M1):** Tüm sistem QEMU ve CI'da doğrulansa da gerçek telefonda (OnePlus 6 `sdm845`) canlı arama, SMS, mobil veri, VoLTE ve 112 doğrulaması henüz yapılmamıştır ve birincil önceliktir.

---

## 2. Stratejik Gerekçe ve Ulusal Değer Önerisi

| Stratejik Eksen | Mevcut Durum (Kapalı Ekosistemler) | Pardus Mobil Yaklaşımı | Kurumsal / Ulusal Kazanç |
|---|---|---|---|
| **Dijital Egemenlik** | Kapalı sistem çekirdeği, yabancı bulut ve telemetri bağımlılığı | %100 açık kaynak (GPL-3.0), sıfır telemetri, yerli depo & imza anahtarı | Denetlenebilir ulusal mobil taban; KVKK ve CB DDO BİGR tam uyumu |
| **Siber Güvenlik** | 2–3 yıl sonra yamalanmayan Android çekirdekleri; kapalı bloblar | Güncel ana hat Linux LTS (6.12+), `dm-verity`, A/B OTA, BFU/AFU, PQC | Kritik kamu/kurum iletişiminde uzun ömürlü ve sertifikasyon odaklı güvenlik |
| **Donanım Ekonomisi** | 3 yılda yazılımsal eskitme, yüksek cihaz yenileme maliyeti | Ana hat çekirdek ile ≥ 5–8 yıl güvenlik desteği; tek SoC çekirdeği → onlarca model | Kamu ve eğitimde toplam sahip olma maliyetinde (TCO) düşüş; e-atık azaltımı |
| **Afet Dayanıklılığı** | Baz istasyonu kesilince iletişim durur; pil saatler içinde biter | BFU'da AFAD hücre yayını + ≥ 72 saat Afet Kipi + BLE/Wi-Fi Direct/LoRa Mesh SOS | Deprem ve olağanüstü durumlarda hayati ve şebekesiz iletişim sürekliliği |
| **Ekosistem Sinerjisi** | Masaüstü, akıllı tahta ve mobil birbirinden kopuk | Pardus 25 Masaüstü + ETAP (ortak bileşen) + Mobil tek Debian/Pardus tabanı | Ortak paketleme, ortak insan kaynağı ve tek kurumsal yönetim kültürü |
| **Yerli OEM Kapısı** | Yerli cihaz üreticileri Google GMS lisans ve sertifikasyonuna bağımlı | Sürümlü ince OEM/BSP sözleşmesi (`CK2`, `cihaz.yaml`); 3–6. katman tek genel rootfs | Yerli/bölgesel telefon, tablet ve saha terminali üreticilerine hazır OS |

---

## 3. Küresel ve Yerel Karşılaştırma Matrisi

| Özellik / Ölçüt | **Pardus Mobil** | Android / AOSP (GMS) | GrapheneOS | Ubuntu Touch / Droidian | postmarketOS / Mobian | Sailfish OS | HarmonyOS NEXT |
|---|---|---|---|---|---|---|---|
| **Çekirdek Stratejisi** | **%100 Ana Hat Linux 6.12+ LTS** | Üretici GKI / Android | Pixel Android çekirdeği | Eski Android + Halium (`libhybris`) | Ana hat Linux | Çoğunlukla Halium / Android | Özel çekirdek (kapalı) |
| **Açık Kaynak & Denetim** | **Tam (%100 GPL, internetsiz chroot, SBOM)** | AOSP açık, GMS kapalı | Tam açık (yalnızca Pixel) | Açık + kapalı vendor blob | Tam açık | Arayüz (Silica) kapalı/ticari | Büyük ölçüde kapalı |
| **Telemetri & Gizlilik** | **Sıfır telemetri (KVKK uyumlu)** | Yoğun bulut telemetrisi | Çok yüksek gizlilik | Düşük | Çok yüksek | Düşük-Orta | Kapalı ekosistem |
| **Kabuk / Arayüz Mimarisi** | **Özgün C++17 / Qt 6 Widgets (QML yok, çok süreçli)** | Java/Kotlin + SurfaceFlinger | AOSP arayüzü | Lomiri (QML) / Phosh | Phosh / Plasma Mobile (QML) | Silica (QML, kapalı) | ArkUI (özel) |
| **Bozulmayan Sistem (A/B + `dm-verity`)** | **Hedef mimaride çekirdek tasarım (`S1`–`S2`)** | Var | Var (AVB2 tam) | Kısmi / klasik apt | Kısmi (klasik paket) | Kısmi | Var |
| **Türkiye Uyumu (TR/AFAD/e-Devlet/ETAP)** | **Doğuştan (TR ilk dil, APN, kamu PWA, AFAD, AKİS)** | Genel yerelleştirme | İngilizce odaklı | Sınırlı | Sınırlı | Sınırlı | Genel yerelleştirme |
| **Çoklu Form Faktörü (Telefon/Tablet/Tahta)** | **Tek kod tabanı (`arm64` + `amd64` UEFI)** | Ayrı dağıtımlar | Yalnızca Pixel | Kısmi | Kısmi | Sınırlı | Çoklu cihaz |
| **Kurumsal / Kamu Yüksek Güvence & PQC** | **Tasarım içinde (`E27`: MDFPP/BİGR/Attestation/PQC)** | Ticari EMM/Knox | Güçlü bireysel güvenlik | Yok | Yok | Kurumsal/Rusya (Aurora) | Kurumsal |

**Stratejik Konumlandırma:** Pardus Mobil; **postmarketOS/Mobian'ın ana hat Linux temizliğini**, **GrapheneOS'un güvenlik disiplinini**, **Android/iOS'un imaj tabanlı A/B bozulmazlığını** ve **Türkiye'nin kamu, eğitim ve afet gereksinimlerini** tek, QML'siz, yüksek verimli bir ulusal açık kaynak platformunda birleştirir.

---

## 4. Teknik Mimari ve 5 Kritik Mühendislik Kararı

### 4.1 Altı Katmanlı Modüler Sistem Mimarisi

Her katman yalnızca bir altındaki katmanla standart arayüzler (Linux ABI, D-Bus, Wayland, FreeDesktop Portalları) üzerinden konuşur. **3–6. katmanlar tüm cihazlarda (telefon, tablet, akıllı tahta, `arm64` ve `amd64`) birebir aynı ikililerdir.**

```mermaid
flowchart TD
    L6["6. Uygulamalar (U): Telefon, Mesajlar, Kamera, Pardus Merkez, Pardus Mağaza (Flatpak), Kamu PWA, Afet"]
    L5["5. Özgün Kabuk ve Compositor (K): C++17 / Qt 6 Widgets (QML yok) — Kilit, Panel, Bildirim, Gezinme, Son Uygulamalar, Ana Ekran + wlroots Compositor"]
    L4["4. Mobil Servisler (MS): ModemManager/464XLAT, PipeWire Ses Odağı, libcamera SoftISP, OTA, UnifiedPush, Secret Service/Passkeys, MDM, Cihaz-İçi YZ (Opt-in)"]
    L3["3. Pardus Mobil Temel (S): Pardus 25 (Debian 13), PID 1 = systemd, Salt Okunur dm-verity Kök, A/B Yuva, LUKS2 + fscrypt BFU/AFU, nftables, USBGuard"]
    L2["2. Mobil Çekirdek (MÇ): %100 Ana Hat Linux 6.12+ LTS (SoC Ailesi Başına Tek Çekirdek), Mesa Özgür GPU, q6dsp, V4L2 Venus, s2idle, PAC/BTI, Landlock/AppArmor"]
    L1["1. Cihaz / OEM BSP Katmanı (CK): Şema Doğrulamalı cihaz.yaml, Aygıt Ağacı (.dtb), UCM2, Panel/Çentik, Termal, U-Boot/lk2nd/UEFI/boot.img, droid-juicer Firmware"]

    L6 --> L5
    L5 --> L4
    L4 --> L3
    L3 --> L2
    L2 --> L1
```

### 4.2 Güvenli Açılış, BFU/AFU Şifreleme ve A/B OTA Kurtarma Akışı

```mermaid
flowchart LR
    BOOT["Önyükleyici (AVB2 / UEFI Secure Boot / U-Boot)"] --> KERN["İmzalı Ana Hat Çekirdek + initramfs"]
    KERN --> VERITY["dm-verity Salt Okunur /usr (A veya B Yuvası)"]
    VERITY --> BFU["BFU Durumu: Kilit Ekranı, 112 Acil, AFAD Hücre Yayını, Alarm; Kişisel Veri fscrypt ile Şifreli; USB Yalnızca Şarj"]
    BFU -->|"Doğru PIN / Parola (PAM + Kalıcı Bekleme)"| AFU["AFU Durumu: Tam Kullanıcı Oturumu, Uygulamalar, Bildirimler, Onaylı USB/MTP"]
    AFU -->|"Hareketsizlik Zaman Aşımı (24-72 saat)"| BFU
    VERITY --> HEALTH{"Açılış Sağlık Kapısı (pardusm-tani --saglik, 5 dk)"}
    HEALTH -->|"Geçti"| COMMIT["Etkin Yuva Kalıcı İşaretlenir (qbootctl / systemd-boot)"]
    HEALTH -->|"Kaldı veya 3x Bootloop"| ROLLBACK["Otomatik Önceki Yuvaya Geri Dönüş + Kurtarma Ortamı (S3.01)"]
```

### 4.3 Beş Temel Mühendislik Kararı (Yönetici Özeti)

1. **%100 Ana Hat (Mainline) Linux — Halium'un Kesin Reddi (`H1.04`, 2026-12-15):** Halium denemesinde eski Android çekirdekleri, GKI 2.0 `vendor_boot` uyumsuzlukları ve bozuk kaynak paketleri (CI `49542987770`: 13 eksik kaynak) tespit edilerek Halium arşivlenmiştir. Ana hat Linux ile tek bir SoC çekirdeği (`sdm845`, `sm7225`, `sm8250` vb.) onlarca modeli çalıştırır; 300 GB AOSP sunucusu gerekmez; güvenlik yamaları yıllarca kesintisiz gelir.
2. **`PID 1 = systemd` Korunur (`0.5` Kararı):** Çekirdek ile kullanıcı alanı arasına kapsayıcı ara katmanı koyma yaklaşımı reddedilmiştir. `systemd` doğrudan `PID 1` kalarak `dm-verity`, A/B geri dönüş, `s2idle` derin uyku ve cgroupv2 uygulama dondurmasını en düşük gecikmeyle yönetir; kapsayıcılama doğru yerde (**Flatpak uygulama yalıtımı** ve isteğe bağlı geliştirici `distrobox`) kullanılır.
3. **QML'siz, Çok Süreçli C++17 / Qt 6 Widgets Kabuk (`KABUK-TASARIM.md`):** JavaScript/QML katmanını tamamen dışlayan, `libQt6Qml`/`libQt6Quick` bağlanmadığı CI'da zorunlu denetlenen özgün kabuk; düşük RAM (< 600 MB hedefi), çökme yalıtımı (bir bileşen çökerse diğerleri ve kilit ekranı ayakta kalır) ve tek kodla telefon/tablet/akıllı tahta uyarlaması sunar.
4. **Sürümlü İnce OEM / BSP Sözleşmesi (`CK2`, `DR5.16`):** Yerli veya yabancı donanım üreticileri işletim sistemini çatallamadan yalnızca 1–2. katmanı (`cihaz.yaml` + ana hat çekirdek/DTB + UCM2 + `systemd-sysext`) teslim eder; böylece tüm cihazlar aynı genel OTA güncellemelerini bozulmadan alır.
5. **Çapraz Mimari (`arm64` + `amd64`) Hızlı Doğrulama Kulvarı (`A4`, `DR5.17`):** Telefon donanımı beklenmeden 3–6. katmanların tamamı KVM hızlandırmalı `x86_64` üzerinde saniyeler içinde geliştirilip test edilir, aynı kaynaktan `arm64` telefon paketlerine derlenir.

---

## 5. Bugüne Kadar Kanıtlanmış İlerleme (16 Aralık 2026)

Aşağıdaki tablo yalnızca depoda kodu bulunan ve test/CI kanıtı olan somut çıktıları listeler:

### 5.1 Sayısal Kod ve Bileşen Envanteri

| Bileşen | Teknoloji | Sürüm | Hacim / Kapsam | Doğrulama Durumu |
|---|---|---|---|---|
| **Pardus Mobil Kabuğu** (`pardusm-kabuk`) | C++17 + Qt 6.8 Widgets + `layer-shell-qt` (QML yok) | `0.7.0` | **8.451 satır** (`src/{common,core,platform,shell}`, `.ts` çeviri kataloğu) · Ana ekran, kilit ekranı (kalıcı PIN beklemesi, gizlilik sınırı, acil arama/tıbbi kart `K2.05`), durum çubuğu, bildirim sunucusu, hızlı ayar çekmecesi (parlaklık eğrisi `K2.08` + PipeWire ses `K2.12`), boşta karartma (`K2.07`), son uygulamalar (`--son`), 4 `libFuzzer` hedefi, ASan/UBSan | Debian 13 `-Werror` + `clang-tidy` + `shell_core`/fuzzing + offscreen arayüz testi + `arm64`/`amd64` internetsiz chroot |
| **Pardus Mobil Merkezi** (`pardusm-merkez`) | Rust + GTK4 + libadwaita | `0.5.0` | Sistem bilgisi, güvenlik durumu panosu (`SY5.18`), güvenlik duvarı, güncellemeler, PIN, LUKS2 birim anahtarı yenileme, USB ağı, tanı | `cargo clippy -D warnings` + modüler `pages/*` + `.po` Türkçe çeviri + QEMU 04 ekranı |
| **Hoş Geldin Sihirbazı** (`pardusm-hosgeldin`) | Rust + GTK4 + libadwaita | `0.5.0` | İlk kurulum, zorunlu varsayılan parola değişimi, şifreli kökte disk şifreleme adımı (**2.111 satır** Rust toplamı) | `cargo clippy -D warnings` + modüler `logic`/`system`/`ui` + `.po` Türkçe çeviri |
| **İmaj & Derleme Hattı** (`build.sh`, `scripts/`) | Bash + Python 3 (`mmdebstrap`, `reprepro`) | — | **3.947 satır** Shell + **1.767 satır** Python · 11 `.deb` paketi, imzalı depo, GPG/SHA256 dış paket doğrulama, `cihaz.yaml` şema doğrulayıcı/üretici (`device_gen.py`) | `tests/run-all.sh` (`bootimg`, paket + Flatpak/A-B sağlık kapısı, `flash-phone`, cihaz altın testleri, i18n, `shellcheck`, Python AST) |
| **Ana Hat Çekirdek** (`linux-image-*-pardusm-sdm845`) | Linux `6.12.117` LTS + MGLRU/PSI/BBR | `6.12.117` | Kaynaktan derleme hattı (`build-kernel.sh`), çoklu SoC aile desteği, seçilebilir `PARDUSM_KERNEL` | GitHub Actions `arm64` 539 sn ilk derleme, OnePlus 6 DTB pakette (CI `49606637932`) |
| **Güvenlik ve Tanı Paketleri** | `nftables`, `LUKS2`/`unl0kr`, `systemd` | `0.1.2`–`0.2.6` | Güvenlik duvarı, otomatik güvenlik yamaları, deneysel LUKS2 kök şifreleme, `pardusm-tani --health` DR2 A/B sağlık/güvenlik denetimi + `pardusm-acilis-onayla` | LUKS2 açılış + reencrypt + `pardusm-tani --health` gerileme testleri |
| **Çoklu Hedef İmajlar** | `arm64` + `amd64` | — | `qemu` (`arm64`), `sdm845` (OnePlus 6/6T, Poco F1), `qemu-amd64` (KVM), `amd64-uefi` (GPT + `systemd-boot`) | `qemu` (`49630606052`), `sdm845` imaj derleme, `qemu-amd64` (`49773691546`) yeşil; `amd64-uefi` `5fbacb5` doğrulamada |

### 5.2 Plan İlerleme Özeti (`docs/ANA-PLAN.md`)
- **619 etkin ana madde** (alt madde şablonları ve 20 ayrıntılı teknik tasarım `DR5.1`–`DR5.20` ile **≈ 1.050 iş kalemi**).
- **36 madde** kanıtlı tamamlandı (`[x]`), **42 madde** yazıldı ve CI/QEMU doğrulamasında (`[~]`), **541 madde** fazlı yol haritasında planlı (`[ ]`).
- **57 Halium maddesi** stratejik karar (`H1.04`) ile temizlenip arşive kaldırıldı (`[-]`).

---

## 6. Hedef Kullanım Senaryoları ve Pazar/Kurum Konumlandırması

### Faz 1 — Geliştirici, Akademi ve Özgür Yazılım Topluluğu (0–6 Ay)
- **Kullanıcılar:** Linux geliştiricileri, üniversite bilgisayar/elektrik-elektronik mühendisliği bölümleri, özgür yazılım meraklıları, TEKNOFEST ve TÜBİTAK 2209 öğrenci projeleri.
- **Değer:** Gerçek Linux terminali, KVM geliştirici VM'i (`qemu-dev.sh`), açık `cihaz.yaml` donanım port hattı, C++/Qt6, Rust/GTK4 ve Flutter/PWA SDK'sı (`E28`).

### Faz 2 — Kamu Kurumları, Belediyeler ve Yüksek Güvence İletişimi (6–12 Ay)
- **Kullanıcılar:** Veri egemenliği ve sıfır telemetri gerektiren bakanlık birimleri, belediye/enerji/sağlık saha ekipleri, kritik altyapı yöneticileri ve Ar-Ge merkezleri.
- **Değer:** Tek politikayla açılan **Kamu Yüksek Güvence Profili (`E27.01`)**, kurumsal MDM + QR ile sıfır-dokunuş kurulum (`T1.12`), **Uzaktan Cihaz Tasdiki (`E27.03`)**, **USB-C/NFC Akıllı Kart & T.C. e-İmza / AKİS (`E27.06`)**, hava boşluklu kurum OTA hattı (`E27.05`), `journald` FSS değiştirilemez denetim günlüğü (`E30.02`) ve **Post-Quantum Cryptography (PQC)** hazırlığı (`E27.04`).

### Faz 3 — Eğitim (Tablet Sınıfları & ETAP Ortak Bileşen) ve Afet/Saha (12–18 Ay)
- **Eğitim:** Karar `T1.11` gereği **Pardus ETAP'ın rakibi değil tamamlayıcısıdır**. Tablet sınıfları, sınav/kiosk kipi (`T1.06`), öğretmen ekran yönetimi (`SY7.05`) ve yerel okul LAN OTA önbelleği (`S2.10`) ile ortak bileşen paylaşımı hedeflenir.
- **Afet ve Saha Dayanıklılığı (`E29`):** BFU kilitliyken dahi tam ekran çalışan AFAD hücre yayını (`E1.07`), **≥ 72 saat Afet Kipi (`E29.02`)**, çevrimdışı toplanma alanı haritası ve GSM kesintisinde **Wi-Fi Direct / BLE Mesh / LoRa (Meshtastic/Reticulum)** üzerinden şebekesiz SOS haberleşmesi (`E29.01`).
- **Yerli Donanım Üreticileri (`CK2`, `E13.03`):** Türkiye'de üretilen/montajlanan tablet, dayanıklı saha terminali ve kilidi açık telefonlar için sürümlü ince BSP sözleşmesi (`pardusm-bsp-abi` v1) ile hazır ulusal işletim sistemi.

---

## 7. Güvenlik, Gizlilik ve Mevzuat Uyum Çerçevesi

| Güvenlik / Uyum Alanı | Uygulanan ve Planlanan Teknik Mekanizma | İlgili Standart / Mevzuat |
|---|---|---|
| **Açılış ve Kök Bütünlüğü** | İmzalı çekirdek/UKI + `dm-verity` salt okunur `/usr` + A/B geri alma koruması + PCR/TPM2 Uzaktan Tasdik (`G1.03`, `E25.01`, `E27.03`) | Common Criteria MDFPP, CB DDO BİGR |
| **Veri Şifreleme ve Fiziksel Koruma** | `LUKS2` (argon2id) + `fscrypt` v2 BFU/AFU ayrımı, kalıcı PIN beklemesi, hareketsizlikte BFU'ya yeniden başlatma, `USBGuard` kilitliyken yalnızca şarj (`E5.06`–`E5.07`, `G1.11`) | KVKK Md. 12, ISO/IEC 27001 |
| **Bellek ve Derleyici Güvenliği** | `PIE`, `Full RELRO`, `_FORTIFY_SOURCE=3`, ARM64 `PAC`/`BTI`, `init_on_free=1`, C++ `ASan/UBSan` + `libFuzzer` CI kapısı, Rust bellek güvenliği (`G1.08`, `Q1.06`) | NIST SSDF, AB CRA |
| **Servis ve Uygulama Yalıtımı** | `systemd` exposure < 3.0 (`ProtectSystem=strict`, `seccomp`), Flatpak + `wp-security-context-v1`, ince kapsamlı fotoğraf/kişi/tek seferlik izinler (`S1.09`, `G1.04`, `G1.09`) | En Az Yetki İlkesi (Zero Trust) |
| **Ağ, Kimlik ve PQC** | `nftables` varsayılan kapalı gelen trafik, 2G kapatma (IMSI-catcher koruması), DNS-over-TLS, Always-On WireGuard + kill-switch, FIDO2 Passkeys, AKİS/e-İmza, hibrit `ML-KEM`/`ML-DSA` (`G1.10`, `E27.04`, `E27.06`) | CB DDO BİGR, NIST PQC |
| **Tedarik Zinciri & Lisans** | İnternetsiz Pardus 25 chroot derleme, GPG/SHA256 kaynak eşleştirme, `Static-Built-Using` crate izi, `SPDX SBOM`, `SLSA` kanıtı, tekrarlanabilir derleme (`Y1.10`–`Y1.16`, `Ç1.11`) | GNU GPL-2.0/3.0, AB CRA, EO 14028 |
| **Telekomünikasyon ve Kişisel Veri** | Sıfır telemetri, BTK IMEI bilgilendirmesi, TCK 132/133 gereği arama kaydı yok, 112 AML ve AFAD hücre yayını yasal eşgüdümü (`Y1.18`–`Y1.19`) | KVKK, TCK 132/133, BTK |
| **Gizlilik Öncelikli Cihaz-İçi YZ** | Varsayılan **kapalı** (`opt-in`), `PrivateNetwork=yes` (sıfır bulut trafiği), yalnızca açık ağırlıklı Türkçe TTS/STT/OCR modelleri (`E31`) | KVKK, AB AI Act şeffaflık |

---

## 8. Fazlı Yol Haritası ve İş Paketleri (18 Aylık Program)

### 8.1 Kilometre Taşları ve Kritik Yol Akışı

```mermaid
flowchart LR
    M0["M0-M0.5: Kabuk 0.6 + x86_64 KVM/UEFI CI Yeşil (Mevcut)"] --> M1["M1 (Kritik Yol): OnePlus 6 İlk Açılış, Arama, SMS, Veri, Ses"]
    M1 --> M2["M2: Kabuk G1-G2 Tamamlama (Bildirim, Hızlı Ayar, 112, Son Uyg.)"]
    M2 --> M3["M3: Salt Okunur dm-verity, A/B OTA, Bootloop Kurtarma"]
    M1 --> M4["M4: cihaz.yaml, U-Boot, libcamera SoftISP, 2. Ana Hat SoC"]
    M2 --> M5["M5: Özgün wlroots Compositor + 1:1 Yay Hareketleri + ext-session-lock"]
    M3 --> M6["M6: 5+ SoC Fabrikası, Cihaz Lab, Kamu Profili (E27), Afet Kipi (E29)"]
    M4 --> M6
    M5 --> M6
    M6 --> M8["M8: 1.0 GA Sürümü — Bağımsız Güvenlik Denetimi, 10+ Cihaz, Kurucu, Pilotlar"]
```

### 8.2 İş Paketleri Kırılımı (TÜBİTAK / Kamu Ar-Ge Formatına Uyumlu)

| İş Paketi | Adı | Süre (Ekip ile) | Ana Çıktılar ve Kabul Kriterleri | İlgili Plan Bölümleri |
|---|---|---|---|---|
| **İP1** | **Ana Hat Çekirdek ve Donanım Getirme (Mainline Bringup)** | Ay 1–12 | OnePlus 6 (`sdm845`) günlük kullanım (M1), `cihaz.yaml` tam üretici, çoklu SoC çekirdek matrisi (Fairphone 4/5, `sm8250`, `sm7125`, PinePhone Pro, `amd64-uefi`), `libcamera` SoftISP, `s2idle` < %1/saat pil | `CK`, `MÇ`, `A1`–`A4` |
| **İP2** | **Bozulmayan Sistem Tabanı, A/B OTA ve Kurtarma** | Ay 2–7 | `S1.03` araç kararı, salt okunur `dm-verity`, LUKS2+`fscrypt` BFU/AFU, A/B delta OTA (< 200 MB), 100× güç kesintisi %100 açılış, 3× bootloop kurtarma, `systemd-sysext` | `S1`–`S3`, `MS1.11`, `E30` |
| **İP3** | **Özgün Mobil Kabuk ve Wayland Compositor** | Ay 1–9 | `pardusm-kabuk` 1.0 (G1–G2 eksiksiz), `pardusm-compositor` (`wlroots` 0.18 + `pardusm-hareket-v1`), 60/120 fps, < 50 ms dokunma gecikmesi, `ext-session-lock`, harici ekran masaüstü kipi, WCAG AA erişilebilirlik | `K1`–`K6`, `SY1`–`SY4`, `E3`–`E4`, `E7` |
| **İP4** | **Mobil Servisler, Telekom ve Türkiye Özellikleri** | Ay 2–10 | Çift SIM, 464XLAT IPv6, Türk operatör APN/VoLTE/IMS doğrulaması, AFAD hücre yayını (BFU), 112 AML incelemesi, PipeWire ses odağı, UnifiedPush, şebekesiz Afet Kipi ve Mesh SOS (`E29`) | `MS`, `E1`–`E2`, `E9`, `E22`, `E29` |
| **İP5** | **Güvenlik, Kamu Yüksek Güvence ve Sertifikasyon Hazırlığı** | Ay 4–15 | `pardusm-profil-kamu`, Uzaktan Tasdik (TPM2/DICE), AKİS/e-İmza PKCS#11, PQC hibrit imza/TLS, `USBGuard`, ince portal izinleri, TSE/MDFPP/BİGR uyum matrisi, bağımsız güvenlik denetimi (`G1.07`) | `G1`, `E5`, `E25`, `E27` |
| **İP6** | **Uygulama Ekosistemi, Pardus Mağaza ve Kurucu** | Ay 4–12 | Birleşik Ayarlar (`U1.04`), imzalı Flatpak Pardus Mağaza (`MS1.10`), kamu PWA paketi (`E9.01`), `pardusm-kur` (Windows/Linux/WebUSB), Android geçiş yardımcısı, SDK (Qt6/GTK4/Flutter) ve isteğe bağlı cihaz-içi Türkçe YZ (`E31`) | `U`, `E6`, `E8`, `E11`, `E15`, `E28`, `E31` |
| **İP7** | **Otomatik Cihaz Laboratuvarı, QA ve Tedarik Zinciri** | Ay 3–16 | UART + akıllı güç röleli fiziksel cihaz test laboratuvarı (`Q1.02`), 1000× uyku/uyanma, 7 gün kararlılık testi, sürekli `libFuzzer`, `SLSA` + `SPDX SBOM`, açık başarım panosu (`E12.07`) | `Ç`, `Q`, `E12` |
| **İP8** | **Pilot Uygulamalar, Eğitim/ETAP Uyumu ve 1.0 Yayını** | Ay 9–18 | 3 kulvarlı saha pilotu (Geliştirici/Akademik · Kamu Güvenli İletişim · Eğitim Tablet/Kiosk), ETAP bileşen paylaşımı raporu, 1.0 Yönetici Onay Kapısı (`E32.05`), resmi depo & ULAKNET aynası | `T`, `D`, `Y`, `E10`, `E14`, `E32` |

---

## 9. Ekip Ölçekleme Senaryoları, Donanım Laboratuvarı ve Altyapı

### 9.1 Üç Ölçekleme Senaryosu

| Senaryo | Ekip Büyüklüğü | Süre (1.0'a) | Rol Dağılımı | Kapsam ve Hedef |
|---|---|---|---|---|
| **A — Çekirdek Tohum (Seed / MVP)** | **3–4 Mühendis** | 6 Ay (M1–M3) | 1 Çekirdek/BSP · 1 Kabuk/C++ · 1 Sistem/Güvenlik/OTA · 1 Uygulama/QA | OnePlus 6 günlük kullanım + Kabuk G1–G2 + A/B `dm-verity` + Windows/WebUSB kurucu + Akademik önizleme |
| **B — Kurumsal Ürün Ekibi *(Önerilen)*** | **8–10 Mühendis** | 12 Ay (M1–M8) | 2 Çekirdek/Mainline · 2 Kabuk/Compositor · 2 Sistem/Güvenlik/MDM · 2 Uygulama/UX/Erişilebilirlik · 1–2 QA/Lab/DevSecOps | **1.0 GA Sürümü**, 5+ ana hat SoC, özgün `wlroots` compositor, Kamu Yüksek Güvence Profili, Afet Kipi, 3 saha pilotu |
| **C — Ulusal Platform & OEM Programı** | **15–18 Mühendis** | 18 Ay (1.0 + Sertifikasyon) | Senaryo B + Özel Kamera/ISP ekibi, Telekom/VoLTE/IMS uzmanı, Common Criteria/TSE sertifikasyon & hukuk ekibi, OEM entegrasyon mühendisleri | 10+ altın sertifikalı cihaz, yerli OEM telefon/tablet ürünü, TSE/MDFPP sertifikasyonu, yaygın kamu/eğitim dağıtımı |

### 9.2 Fiziksel Cihaz Test Laboratuvarı ve Altyapı İhtiyacı (Somut Kalemler)

| Kalem Grubu | Somut İhtiyaç | Kullanım Amacı |
|---|---|---|
| **Öncü Referans Telefonlar** | 3–4× OnePlus 6/6T (`sdm845`), 2× Poco F1 (`sdm845`) | M1 kritik yol doğrulaması, CI cihaz laboratuvarı, günlük kullanım (dogfooding) |
| **2. Dalga Ana Hat Cihazlar** | 2× Fairphone 4/5 (`sm7225`/`qcm6490`), 2× Poco F3 / Xiaomi Pad 5 (`sm8250`), 2× Redmi Note 9S/Pro (`sm7125`), 1× PinePhone Pro + PineTab 2 | Çoklu SoC çekirdek matrisi, 5G/OLED/tablet doğrulaması, açık donanım referansı |
| **Büyük Ekran / `amd64` Testi** | 2× Dokunmatik `x86_64` tablet/2-in-1 + 1× Etkileşimli Tahta paneli (veya IR dokunmatik çerçeve) | `amd64-uefi` Secure Boot/UKI, çoklu dokunma kalibrasyonu, ETAP ortak bileşen testi |
| **Otomasyon ve Donanım Hata Ayıklama** | Akıllı USB güç röleleri (uhubctl/PDU), USB-UART seri hata ayıklama kabloları, yüksek hassasiyetli USB-C güç ölçerler, 3 Türk operatör test SIM kartı (Turkcell, Vodafone, Türk Telekom) + harici LoRa USB/BT modülleri | Otomatik CI flaşlama (`Q1.02`), `< %1/saat` pil ölçümü, VoLTE/464XLAT/AFAD ve şebekesiz Mesh testi |
| **Güvenlik ve Yayın Altyapısı** | 2–3× Donanım güvenlik anahtarı (HSM / YubiKey, çevrimdışı kök + yedek), yüksek RAM'li yerel `arm64`/`amd64` derleme sunucusu, statik OTA/depo sunucusu + ULAKNET/üniversite aynası | Depo/OTA imza zinciri (`Ç1.05`), tekrarlanabilir derleme, yüksek bant genişlikli güncelleme yayımı |
| **Bağımsız Dış Hizmetler** | Bağımsız sızma ve kriptografi denetimi (`G1.07`), hukuki/marka danışmanlığı (`Y1.04`, `Y1.19`), görme engelli kullanıcılarla erişilebilirlik sınaması (`Q1.07`) | 1.0 GA öncesi şeffaf kamuya açık denetim ve mevzuat güvencesi |

---

## 10. Ölçülebilir Başarı Kriterleri (KPI & SLA Hedefleri)

Her sürümde otomatik ölçülüp herkese açık başarım panosunda (`E12.07`) yayımlanacak 1.0 kabul eşikleri (`docs/ANA-PLAN.md` `DR2`):

| Kategori | Gösterge (KPI) | 1.0 Kabul Eşiği |
|---|---|---|
| **Başarım ve Akıcılık** | Soğuk açılış (cihaz) · Ekran uyanma · Dokunma gecikmesi · Kare hızı | `< 15 sn` · `< 250 ms` · `< 50 ms` · `60/120 fps (< %1 kaçan kare)` |
| **Bellek ve Pil** | Boşta RAM (kabuk + servisler) · Derin uyku oranı · Bekleme pil tüketimi | `< 600 MB` · `> %95 s2idle` · `< %1 / saat` (SIM/modem bağlı) |
| **Afet ve Acil Durum** | AFAD hücre yayını gecikmesi · Afet kipi bekleme · Askıdan aramaya uyanma | `< 5 sn (BFU/sessizde)` · `≥ 72 saat` · `< 2 sn` |
| **Güvenilirlik (OTA)** | Delta boyutu · 100× güç kesintisi & 3× bootloop kurtarma başarısı | `< 200 MB` · **`%100 açılış garantisi`** |
| **Güvenlik ve Tedarik Zinciri** | `systemd` exposure · Kritik CVE yama SLA · Bellek/Fuzz · GPL/SBOM tamlığı | `< 3.0` · `< 7 gün` · `0 ASan/UBSan hatası` · `%100 kaynak eşleşmesi` |
| **Erişilebilirlik & Dil** | Türkçe kapsam · Otomatik erişilebilirlik denetimi · Donanım destek ömrü | `%100 TR` · `0 etiketsiz öğe, ≥ 4.5:1 kontrast` · `≥ 5 yıl LTS yama` |

---

## 11. Temel Riskler ve Azaltım Stratejisi

| Risk | Olasılık / Etki | Somut Azaltım Planı |
|---|---|---|
| **2G/3G kapanışı ve VoLTE/IMS operatör beyaz listesi** | Yüksek / Yüksek | Operatör teknik ekipleriyle erken laboratuvar işbirliği (`E32.01`); `MS1.04`/`A3.05` ana hat IMS takibi; her cihaz kartında (`D1.07`) dürüst VoLTE/112 durumu |
| **Yeni telefonlarda önyükleyici kilidi ve kapalı kamera/parmak izi** | Yüksek / Yüksek | Kilidi açılabilir referans cihaz odağı (Fairphone 4/5, Shiftphone, Pine64, seçili Snapdragon ikinci el); `libcamera` SoftISP (`A3.04`); uzun vadede yerli açık donanım OEM ortaklığı (`E13.03`) |
| **Uygulama ekosistemi boşluğu / geliştirici çekememe** | Yüksek / Yüksek | Çoklu UI çerçevesi desteği (Qt6, GTK4, Flutter Linux, PWA: `E28.01`), hazır Türkiye kamu PWA paketi (`E9.01`), üniversite/TEKNOFEST programı ve isteğe bağlı yalıtılmış Waydroid (`E28.03`) |
| **Marka ve hukuki belirsizlik ("Pardus" adı, BTK, 112)** | Orta / Yüksek | `Y1.01` kararının Faz 1 başında kapatılması (ULAKBİM protokolü veya bağımsız ürün markası); `Y1.19` hukuki incelemesi; karar çıkana dek her yerde açık "resmî ürün değildir" bildirimi |
| **Tek geliştirici darboğazı (Otobüs Faktörü)** | Yüksek / Yüksek | `DEVAM-REHBERI.md`, 619 maddelik izlenebilir `ANA-PLAN.md`, tam otomatik CI/QEMU kapıları ve Senaryo A/B çekirdek ekibine geçiş |
| **Bekleme pil tüketiminin `< %1/saat` hedefine ulaşamaması** | Yüksek / Yüksek | `RPMh`/`s2idle`/`wakeup_sources` profili + cgroupv2 uygulama dondurma + Doze zamanlayıcı birleştirme + donanım güç ölçerli CI laboratuvarı (`DR5.11`) |

---

## 12. Yönetici Karar Masası ve 30-60-90 Günlük Eylem Planı

Projenin prototip aşamasından kurumsal ürün aşamasına geçmesi için yöneticilerden beklenen **6 somut karar**:

| # | Karar Kimliği | Karar Konusu | Seçenekler ve Mühendislik Önerisi |
|---|---|---|---|
| **1** | **`Y1.01`** | **Marka ve Kurumsal Çatı** | **(A) Önerilen:** TÜBİTAK ULAKBİM ile resmî işbirliği / alt proje protokolü ve "Pardus Mobil" adının yetkilendirilmesi · **(B)** Bağımsız tescilli ürün adı + "Pardus 25 Tabanlı" ibaresi |
| **2** | **`E32.02`** | **Ekip ve Laboratuvar Bütçesi** | **Senaryo A** (3–4 kişi, 6 ay MVP) veya **Senaryo B** (8–10 kişi, 12 ay 1.0 GA + cihaz laboratuvarı) onayı ve donanım tedarik listesinin açılması |
| **3** | **`S1.03`** | **İmaj & A/B Güncelleme Teknolojisi** | QEMU A/B + güç kesintisi kıyas raporu (`DR5.8`) sonrası `systemd-sysupdate + systemd-repart` vs `RAUC` vs `OSTree` seçimi |
| **4** | **`S2.09`** | **Resmî Depo ve OTA Barındırma** | İlk aşamada GitHub Pages/Releases + uzun vadede ULAKNET / üniversite aynası ve HSM/YubiKey çevrimdışı imza altyapısı |
| **5** | **`E32.01` / `E32.03`** | **Pilot Kulvar ve Paydaş Protokolleri** | Pilot önceliğinin seçilmesi (Akademik / Kamu Yüksek Güvence / Eğitim Tablet) + Türk operatörleri ve AFAD/112 teknik test eşgüdümü |
| **6** | **`U1.11` & `E11.04`** | **Ürün Politikaları (Kamera & Eklenti)** | Varsayılan `libcamera` SoftISP kamera uygulaması seçimi (`U1.11`) ve güvenlik için üçüncü taraf kabuk eklentisi kapalı politikası (`E11.04`, önerilen) |

### İlk 30-60-90 Günlük Uygulama Takvimi (Onay Sonrası)

- **İlk 30 Gün (Kritik Yol M1 & Altyapı):** Referans `sdm845` (OnePlus 6/6T, Poco F1) test cihazlarının temini, OnePlus 6 üzerinde ilk canlı açılış ve arama/SMS/veri/Wi-Fi/ses doğrulaması (`A2.04`–`A2.07`), `Y1.01` marka/işbirliği kararının netleşmesi, `amd64-uefi` CI kapanışı ve `S1.03` A/B karşılaştırma raporunun teslimi.
- **60. Gün (Günlük Kullanılabilir Kabuk & İlk A/B):** `pardusm-kabuk` G1–G2 tamamlanması (bildirim, hızlı ayarlar, gelen arama, 112/tıbbi bilgi, boşta karartma, `screencopy` son uygulamalar), `dm-verity` + A/B OTA + bootloop korumasının QEMU'da 100× güç kesintisiyle kanıtlanması, `pardusm-kur` Windows/Linux kurucu ilk sürümü.
- **90. Gün (Ölçekleme ve Pilot Başlangıcı):** 2. ana hat SoC ailesinin (`sm7225` Fairphone veya `sm8250`) derlenmesi, `pardusm-compositor` (`wlroots`) ilk QEMU açılışı, fiziksel cihaz CI laboratuvarının (`Q1.02`) devreye alınması ve ilk geliştirici/kurumsal önizleme pilotunun başlatılması.

---

## Ek A: Yöneticilere Sunum İçin 12 Slaytlık Anlatım Akışı

Bu belgeyi doğrudan sunuma (PowerPoint / LibreOffice Impress / PDF) dönüştürmek için önerilen slayt dizilimi:

1. **Kapak:** *Pardus Mobil — %100 Ana Hat Linux Tabanlı Özgür ve Güvenli Mobil İşletim Sistemi* (Proje kimliği, açık kaynak deposu ve yasal bildirim notu).
2. **Neden Şimdi? (Stratejik Problem):** %99 yabancı mobil duopol, telemetri/KVKK riski, 3 yıllık donanım eskitme maliyeti ve Halium/eski Android çekirdeğinin güvenlik çıkmazı.
3. **Çözüm Vizyonu:** Pardus 25 tabanlı, tek kök dosya sistemli, telefon + tablet + akıllı tahtaya uyarlanan, sıfır telemetrili ulusal özgür mobil işletim sistemi.
4. **Küresel Karşılaştırma:** Pardus Mobil vs Android/GMS, GrapheneOS, Ubuntu Touch (Halium), postmarketOS, Sailfish OS — benzersiz kesişim noktası.
5. **6 Katmanlı Mimari & 5 Kritik Karar:** Ana hat Linux (`H1.04`), `PID 1 = systemd`, QML'siz C++17/Qt6 çok süreçli kabuk, ince OEM/BSP (`cihaz.yaml`) ve `arm64`/`amd64` eşitliği.
6. **Bu Bir Slayt Projesi Değil (Canlı Kanıtlar):** 14.800+ satır çalışan kod, 11 paket, 4 hedef, QEMU ekran görüntüleri (Kilit, Ana Ekran, Merkez, Hoş Geldin, Akıllı Tahta), kaynaktan `6.12.117` çekirdek, LUKS2 ve ASan/UBSan/libFuzzer CI kanıtları.
7. **Güvenlik, Gizlilik ve Kamu Yüksek Güvence (`E27`):** `dm-verity` + A/B OTA, BFU/AFU `fscrypt`, `USBGuard`, Uzaktan Tasdik, e-İmza/AKİS, PQC hazırlığı ve TSE/MDFPP/BİGR/KVKK uyumu.
8. **Türkiye'ye Özel Fark Yaratıcılar:** AFAD hücre yayını (BFU), **≥ 72 saat Afet Kipi & şebekesiz Mesh SOS (`E29`)**, kamu PWA paketi (`e-Devlet`/`MHRS`/`EBA`), Türk operatör 464XLAT/VoLTE, gizlilik öncelikli çevrimdışı Türkçe YZ (`E31`).
9. **Uygulama Ekosistemi ve Dürüst Sınırlar:** İmzalı Flatpak Pardus Mağaza, Qt6/GTK4/Flutter/PWA geliştirici yolu, isteğe bağlı yalıtılmış Waydroid — ve banka/Play Integrity konusunda şeffaf, güven veren dürüstlük.
10. **18 Aylık Fazlı Yol Haritası (M0–M8) ve İş Paketleri (İP1–İP8):** Kritik yol **M1 (OnePlus 6 canlı doğrulama)** → M3 (Bozulmayan A/B) → M5 (Özgün Compositor) → M8 (1.0 GA + Bağımsız Denetim).
11. **Ekip, Laboratuvar ve Pilot Planı:** Senaryo A/B/C ölçekleme tablosu, fiziksel cihaz test laboratuvarı ihtiyaçları ve 3 kulvarlı pilot programı (Geliştirici · Kamu · Eğitim).
12. **Karar Masası & İlk 90 Gün:** Yöneticilerden beklenen 6 somut onay (`Y1.01`, bütçe/ekip, `S1.03`, `S2.09`, pilot/operatör eşgüdümü) ve 30-60-90 günlük ilk çıktılar.
