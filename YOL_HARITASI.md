# Pardus Mobil - Yol Haritası

Her kademe bir öncekinin üstüne kurulur. Bu belge kısa durum özetidir; yöneticiler ve karar
vericiler için kapsamlı proje teklifi [`docs/PROJE-TASLAGI.md`](docs/PROJE-TASLAGI.md), bütün iş
kollarının madde kimlikli ayrıntılı planı (619 etkin ana madde + 57 arşiv), kilometre taşları,
riskler ve bekleyen kararlar [`docs/ANA-PLAN.md`](docs/ANA-PLAN.md) belgesindedir.
İşaretler: `[x]` yapıldı ve doğrulandı (kanıtı yanında), `[~]` yazıldı / doğrulama sürüyor, `[ ]` yapılmadı.

## Kademe 1 - Derleme altyapısı
- [x] Pardus 25 arm64 deposundan imaj üreten `build.sh`
- [x] Türkçe, TR klavye, İstanbul saati, Phosh arayüzü
- [x] Paketlerin depoda olup olmadığını derlemeden önce kontrol
- [x] Disk koruması: seyrek imaja doğrudan kurulum, C: bekçisi
- [x] QEMU sanal telefonda Phosh açılıyor (2026-12-15, GitHub arm64; dil, genişletme, güvenlik duvarı doğrulandı)

## Kademe 2 - Pardus Mobil deposu
Kendi paketlerimiz için ayrı bir apt deposu; Pardus deposunun ÜSTÜNE eklenir.
- [x] `depo/` : reprepro ile imzalı apt deposu (`yirmibes-mobil` dalı), yerel
- [x] `pardusm-ayarlar`: dil, Pardus teması, ilk açılışta disk genişletme
- [x] `pardusm-temel` / `pardusm-uygulamalar` üst paketleri
- [x] Bağımlılık denetimi (`scripts/build-packages.sh --check`)
- [x] Dış paket alma: imza + parmak izi + SHA256 doğrulamalı (`scripts/fetch-external-pkgs.sh`)
- [x] `build.sh` imajı Pardus Mobil deposuyla birlikte derler
- [ ] Depoyu yayınlama (GitHub Pages / kendi sunucu - karar verilecek)

## Kademe 3 - İlk gerçek telefonlar (ana hat çekirdek)
- [x] Hedef aile: Snapdragon 845 (OnePlus 6/6T, Poco F1) - Mobian'ın test ettiği
- [x] sdm845 çekirdeği Mobian'dan imza doğrulamalı olarak depoya alındı
- [x] `pardusm-cihaz-sdm845`: Qualcomm modem/DSP servisleri, droid-juicer, qbootctl, zram
- [x] `pardusm-bootimg`: model tablosundan boot.img; çekirdek güncellenince boot bölümünü yeniler
- [x] Kurulum belgesi: `cihazlar/sdm845/KURULUM.md`
- [x] `sudo ./build.sh sdm845` ile ilk imaj (GitHub Actions arm64, 2026-12-15)
- [x] Tanı aracı `pardusm-tani` + test süreci: `docs/CIHAZLAR.md`
- [ ] Gerçek telefonda deneme: arama/SMS/mobil veri/Wi-Fi

## Kademe 4 - Çoklu ana hat (mainline) SoC aileleri ve cihaz getirme hattı
Pardus Mobil yalnızca **ana hat (mainline) Linux çekirdeği ve özgür sürücüler** yolundan
ilerler (karar `H1.04`, 2026-12-15). Tek bir SoC çekirdeği + aygıt ağacı (`.dtb`) bütün bir
cihaz ailesini çalıştırır; kapalı Android sürücü köprüleri (Halium) kapsam dışı bırakılmıştır.
- [~] `cihaz.yaml` şeması ve üretici (`CK1.03`–`CK1.04`, `cc4ff84`, CI `49772287874` yeşil: JSON Schema v1, `scripts/device_gen.py`, altın dosya testleri `CK1.13` `[x]`); kalan: `udev`/`hwdb`/UCM2 üretimi ve `dtbs_check` doğrulaması (`CK1.18`)
- [~] Çoklu SoC ana hat çekirdek matrisi (`A3.02`, `faef732`: aile parametreli derleyici + seçilebilir `PARDUSM_KERNEL`), `U-Boot`/`lk2nd` açık önyükleyici (`A3.03`)
- [ ] Ana hat kamera (`libcamera` SoftISP + GPU debayering: `A3.04`) ve `qcom-venus`/`iris` video
- [ ] Yeni ana hat aileleri: Fairphone 4/5 (`sm7225`/`qcm6490`), `sm8250` (Poco F3, Xiaomi Pad 5),
      `sm7125` (`miatoll` ana hat portu), `msm8953`, PinePhone Pro / Librem 5
- [~] `x86_64` (`amd64`) desteği: hızlı KVM öykünücüsü (`qemu-amd64`, CI `49773691546` yeşil; `scripts/qemu-dev.sh` + `docs/X86-GELISTIRME.md`) ve tablet/dizüstü/akıllı tahta
      için önyüklenebilir GPT + `systemd-boot` UEFI disk imajı (`amd64-uefi`, `growpart`, `scripts/qemu-uefi-test.sh`; `5fbacb5` `PARTN` düzeltmesi doğrulamada)
- [x] Arşivlenen Halium iskeletinin depodan temizlenmesi (`A3.10`, `8ed9e28`, CI `49772287874` yeşil; `pardusm-temel` 0.1.3 saf PipeWire; ön çalışma arşivi: `docs/KADEME4-HALIUM.md`)
- [x] Desteklenen cihaz listesi ve test süreci (`docs/CIHAZLAR.md`)

## Uygulamalar ve geliştirici araçları
- [x] `pardusm-hosgeldin`: ilk giriş tanıtım/ilk ayarlar (GTK4 + libadwaita)
- [x] GNOME Yazılım + PackageKit (güncellemeler arayüzden)
- [x] `pardusm-usb-ag`: USB üzerinden ağ (ekransız hata ayıklama)
- [x] Testler: `tests/run-all.sh` (bootimg, cihaz, paketler, Flatpak, A/B sağlık kapısı, i18n `.ts`/`.po`, shellcheck, python söz dizimi)
- [x] Tanıtım videosu üretici: `tanitim/video.py` (4K, gerçek QEMU ekranlarıyla)
- [x] İlk Rust uygulaması: `uygulamalar/pardusm-merkez` (`0.5.0`, modüler `src/{i18n,system,pages/*}` + `po/tr.po`, `SY5.18` güvenlik durumu kartı; Rust + GTK4 + libadwaita). CI yerel arm64 sunucuda derleyip .deb üretir; `pardusm-uygulamalar` çeker
- [x] Pardus Mobil Merkezi QEMU'da açılıyor ve PIN/disk yardımcısı sınanıyor (CI 49587855075, 04 ekranı)
- [x] arm64 paketi Pardus'un Rust paketleriyle chroot içinde internetsiz derleniyor
      (`scripts/build-apps-chroot.sh`: rustc 1.85.1, gtk4 0.9.6, libadwaita 0.7.2)

## Özgün kabuk (C++ + Qt Widgets, QML yok; Phosh'un yerine)
Tasarım: `docs/KABUK-TASARIM.md`. Compositor ile kabuk ayrı süreçler; kilit ekranı, durum
çubuğu, gezinme çubuğu ve ana ekran ayrı Wayland istemcileri. Hareketler yay fizikli.
- [x] Teknoloji seçimi (Pardus 25 arm64 deposu denetlendi): istemciler C++17 + Qt 6.8 Widgets
      + layer-shell-qt 6.3; compositor C++ + wlroots 0.18 (hepsi Pardus'ta). İlk deneme Rust +
      GTK4 idi (0.1.0, d3d1f1e); 2026-12-15'te C++/Qt Widgets'a geçildi
- [x] Tasarım belgesi: süreçler, protokoller, `pardusm-hareket-v1` özel protokolü, geçiş planı
- [~] `uygulamalar/pardusm-kabuk` 0.7.0 (modüler `src/{common,core,platform,shell}`, `.ts` çeviri kataloğu + `TsTranslator`; CI'da Debian 13'te `-Werror` + `clang-tidy` + ASan/UBSan + 4 `libFuzzer` hedefi + offscreen arayüz testleri, Pardus 25
      arm64/amd64 paketi internetsiz): ana ekran (Türkçe arama, kinetik ızgara, yaylı giriş ve açılış
      geçişi, Pardus Mobil vektör simgeleri, süperelips kutular, kendi `.desktop` okuyucumuz);
      gezinme çubuğu (alt kenardan fırlatma = ana ekran, sürükle = son uygulamalar, yana = uygulama değiştir);
      kilit ekranı (PIN/PAM, kalıcı bekleme `lock_state.cpp`, acil arama/tıbbi kart `K2.05`/`SY3.05`, kilitliyken gizlilik/hızlı ayar sınırı);
      durum çubuğu (saat, ağ, pil, çekmece tetikleme); bildirim sunucusu ve hızlı ayar çekmecesi (`--bildirim`, parlaklık eğrisi `K2.08` + PipeWire ses `K2.12`);
      boşta karartma/kilitleme durum makinesi (`K2.07`); son uygulamalar ekranı (`--son`); telefon / tablet / akıllı tahta uyarlanır düzeni
- [x] Telefonda: Phosh ızgarasında "Pardus Mobil kabuğu" ↔ kabukta "Phosh'a dön" (polkit:
      yalnızca iki servis); İmaj iş akışında `kabuk` seçeneği (açılışta kabuk, Phosh yedekte)
- [~] QEMU'da tam sınama (`qemu-amd64` CI `49773691546` yeşil; `arm64` CI `49630606052` kilit, ana ekran, uygulama açma ve tahta geçti; yeni 0.7.0 İngilizce kod tabanı, `--son`, `K2.05`/`K2.07`/`K2.08`/`K2.12` ve CI doğrulaması sürüyor)
- [~] G1 kalan: bildirim/hızlı ayar (`0dc33b6`), acil arama + tıbbi kart (`K2.05`), boşta karartma (`K2.07`), parlaklık eğrisi (`K2.08`), ses denetimi (`K2.12`) yazıldı ve CI/QEMU doğrulamasında; kalan: satır içi yanıt, canlı NM/BlueZ/PipeWire alt sayfaları ve gelen arama (`K2.04`)
- [~] G2 kalan: son uygulamalar ekranı (`--son`, `d1f3642`) eklendi; `screencopy` canlı kart önizlemesi ve kenar geri/PiP (`K3.07`)
- [ ] G3: kendi compositor'ümüz (C++ + wlroots) + `pardusm-hareket-v1`; 1:1 hareketler
- [ ] G4: OnePlus 6'da deneme; ölçütler sağlanınca varsayılan kabuk

## Kendi sdm845 çekirdeğimiz (deneysel)
- [x] Kaynaktan derleme hattı: `scripts/build-kernel.sh`, Çekirdek iş akışı. Mobian'ın
      sdm845-mainline yamalı kaynak paketi (imza + SHA256 doğrulamalı), telefonda çalışan
      yapılandırma + `config/cekirdek/sdm845.ek` (MGLRU, PSI, BBR), Pardus 25 araç zinciri
- [x] İlk derleme (CI 49606637932): 6.12.117-pardusm-sdm845, 539 sn, OnePlus 6 aygıt ağacı pakette
- [ ] OnePlus 6'da deneme (proje sahibi); açılırsa imajda seçilebilir çekirdek

## Sonraki kademeler
Kilometre taşları (M0–M8) ve bütün maddeler `docs/ANA-PLAN.md`'de: imaj tabanlı sistem ve A/B
güncelleme (`S`), kabuğun G1–G4 aşamaları (`K`), kendi compositor'ümüz (`K4`), çoklu ana hat SoC
aileleri ve bringup hattı (`A`), akıllı tahta ve tabletler (`T`), altyapı ve yayın (`Ç`), test
laboratuvarı (`Q`), güvenlik (`G`), kamu/savunma yüksek güvence kipi (`E27`), uygulama ekosistemi
(`E28`), afet/şebekesiz haberleşme (`E29`), öz-iyileştirme/denetim günlüğü (`E30`), gizlilik
öncelikli isteğe bağlı cihaz-içi YZ (`E31`) ve stratejik yönetişim/pilot programları (`E32`).
Yöneticiler için tam stratejik teklif: [`docs/PROJE-TASLAGI.md`](docs/PROJE-TASLAGI.md).
Kritik yol: **M1, OnePlus 6'da ilk açılış** (gerçek cihaz, proje sahibi).

## Proje ve güvenlik temelleri
- [x] Git deposu (yerel) ve GPL-3.0-or-later lisansı (`LICENSE`)
- [x] Varsayılan parola değiştirilene kadar Hoş Geldin ilerlemiyor ve her girişte hatırlatıyor
      (`pardusm-parola-denetle`, pardusm-ayarlar 0.2.0)
- [x] Temel uygulamalar: Saat/Alarm, Takvim, Harita, Kamera, Fotoğraf, PDF, Video, Müzik,
      Ses Kaydedici, Terminal, Türkçe yazım denetimi (pardusm-uygulamalar 0.2.0)
- [x] Kaynak kodu GitHub'da (ARKE0NEXUS/pardus-mobil); GitHub Actions denetimi
- [x] GPL: dış paketlerin kaynak paketleri depoya alınıyor, imajlar `source-packages.txt`
      taşıyor (`docs/KAYNAK-KODU.md`); paketlerde copyright ve changelog
- [ ] apt deposunu yayımlama (yer seçilecek)
- [x] Güvenlik duvarı (nftables) ve otomatik güvenlik güncellemeleri (`pardusm-guvenlik`)
- [x] Depo anahtarı paketi, yedekleme ve rotasyon planı (`docs/DEPO-ANAHTARI.md`)
- [x] Kullanıcı kılavuzu ve SSS (`docs/KULLANICI.md`)
- [x] Disk şifreleme (LUKS, deneysel; `docs/SIFRELEME.md`)
- [x] E-posta (geary) varsayılan uygulamalarda (pardusm-uygulamalar 0.2.2)

## Çalışma planı (2026-12-15)
Sırayla; her madde test edilip ayrı commit'lenir. Derlemeler GitHub'ın arm64
sunucusunda yapılır (yerel diskte yer az).
1. [x] sdm845 ilk imajı (İmaj iş akışı, `cihaz=sdm845`): rootfs + model başına boot.img + SHA256SUMS
2. [x] QEMU denetimini sağlamlaştırma: `qemu-guest-agent` ile misafirde komut çalıştırma.
       Kilit ölçütü: logind `LockedHint` ve `org.gnome.ScreenSaver.GetActive` Phosh kilidini
       göstermiyor (ikincisi ekran uyanıklığını izliyor; CI 49521579190'da "GEÇTİ" denmiş
       ama üç ekran da yanlıştı). Artık: kilit açılışı = aydınlık, sabit ve kilit
       ekranlarından farklı ekran; pencereler `wlrctl` ile öne alınıp etkinlik + ekran
       değişimiyle doğrulanır; test oturumunda boşta karartma ve tuş tekrarı kapalı.
       01 Kilit, 02 Uygulamalar, 03 Hoş Geldin ekranları gözle doğrulandı (CI 49528942529,
       49532150529). Merkez penceresinin görünmemesinin nedeni bulundu (CI 49543239027): GTK4 GL
       çizicisi llvmpipe'a düşüyor, KVM'siz öykünmede ilk kare dakikalarca çizilemiyor; Cairo ile
       3 sn'de göründü. Çözüm: `pardusm-cihaz-qemu` 0.1.5 QEMU oturumunda `GSK_RENDERER=cairo`;
       CI 49587855075'te Merkez penceresi ilk denemede göründü, 04 ekranı kaydedildi.
3. [x] Hoş Geldin penceresinin ve zorunlu parola akışının QEMU'da sınanması: varsayılan
       parola işareti, basit PIN reddi, yeni PIN, kilitleme, yanlış PIN açmaz, yeni PIN açar
       (CI 49532150529, wlrctl + ekran ölçütüyle)
4. [x] Pardus Mobil Merkezi'nin Pardus 25 chroot'unda, Pardus'un Rust paketleriyle
       (librust-gtk4-dev 0.9, librust-libadwaita-dev 0.7) internetsiz derlenmesi
5. [x] E-posta (geary) varsayılan uygulamalara (derleme artık GitHub'da; yer sorunu yok)
6. [x] LUKS disk şifreleme (deneysel): `PARDUSM_SIFRELI=1`, unl0kr (XKB verisi kendi
       initramfs kancamızla), QEMU'da disk kilidi açılışı, ilk açılış genişletmesi, Merkez yardımcısıyla
       birim anahtarı yenileme (443 sn) ve disk parolası değiştirme; yeni parola açar, eski
       açmaz (CI 49532150529; `docs/SIFRELEME.md`)
7. [x] Hoş Geldin'in Rust + GTK4 + libadwaita'ya taşınması (`uygulamalar/pardusm-hosgeldin`
       0.4.0; şifreli kökte "Disk Şifrelemesi" adımı: 6 sayfa, şifresizde 5; QEMU ekranında doğrulandı)
8. [x] Droidian anahtar parmak izinin bağımsız kaynaklardan doğrulanması (`docs/KADEME4-HALIUM.md`)
9. [ ] Kullanıcı kararı bekleyen: apt deposunun yayın yeri (öneri: GitHub Pages)
10. [~] Özgün kabuk (C++ / Qt Widgets) QEMU'da tam sınama: kilit, ana ekran, uygulama açma,
       hareketle ana ekrana dönüş, yeniden kilit, akıllı tahta düzeni (yukarıdaki "Özgün kabuk")
11. [x] Kendi sdm845 çekirdeğimizin kaynaktan ilk derlemesi (Çekirdek iş akışı, CI 49606637932: 6.12.117-pardusm-sdm845)
12. [ ] OnePlus 6'da ilk açılış (ANA-PLAN A2.04; gerçek cihaz, proje sahibinin onayıyla)
