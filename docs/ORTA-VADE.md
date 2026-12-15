# Orta vade tasarımı: şifreleme, güvenli güncelleme, kurtarma, Android uygulamaları

Bu belge 2026-12-14'te yazılan orta vade tasarımıdır. Paket adları Pardus 25 arm64
deposunda o tarihte doğrulanmıştır ("var" / "yok"). Güncel durum (2026-12-15) her bölümün
başında; bütün maddelerin izlendiği yer [`ANA-PLAN.md`](ANA-PLAN.md) (S, U ve G bölümleri).

## 1. Disk şifreleme (LUKS)

> **Durum: yapıldı (deneysel).** `PARDUSM_SIFRELI=1`, unl0kr, QEMU'da disk kilidi açılışı,
> birim anahtarı yenileme ve disk parolası değiştirme sınandı (CI 49532150529). Ayrıntı:
> [`SIFRELEME.md`](SIFRELEME.md). Kalan: veri bölümünün ayrı şifrelenmesi (ANA-PLAN S1.05).

**Neden:** Telefon kaybolursa ya da çalınırsa kişisel veriler (mesajlar,
fotoğraflar, Wi-Fi parolaları) korunmalı.

**Araçlar (depoda var):** `cryptsetup`, `cryptsetup-initramfs`, `unl0kr`
(initramfs'te dokunmatik ekran klavyesiyle parola sorar; Mobian ve
postmarketOS da kullanır), `osk-sdl` (eski seçenek).

**Plan:**
1. `build.sh` için `PARDUSM_SIFRELI=1` seçeneği: kök imaj LUKS2 kabı içinde
   ext4 olarak üretilir (`cryptsetup luksFormat --type luks2 --pbkdf argon2id`).
   Telefonun belleği küçük olduğundan argon2id bellek parametresi 256 MB ile
   sınırlanır.
2. İmaj, herkesçe bilinen geçici bir parolayla şifreli gelir. Hoş Geldin
   uygulaması kullanıcıdan yeni bir disk parolası alır ve
   `cryptsetup luksChangeKey` çalıştırır. Değiştirilene kadar varsayılan
   parola uyarısı (bugünkü `pardusm-parola-denetle` düzeneği) sürer.
3. initramfs: `unl0kr` + `cryptsetup-initramfs`; `pardusm-cihaz-*` paketleri
   ekran ve dokunmatik modüllerini initramfs'e ekler (`MODULES=list`).
4. Boot bölümü (boot.img) şifresizdir; yalnızca çekirdek ve initramfs içerir.
5. Test: QEMU'da `unl0kr`a seri konsoldan parola yazılarak açılış
   (`qemu-test.sh --sifreli`).

**Risk:** İlk açılışta kök genişletme (`pardusm-genislet`) LUKS kabını ve
içindeki dosya sistemini birlikte büyütmelidir
(`cryptsetup resize` + `resize2fs`).

## 2. Güvenli güncelleme ve geri dönüş

> **Durum: yapılmadı.** İmaj tabanlı sisteme geçişle birlikte ele alınır (ANA-PLAN S1-S2;
> araç kararı S1.03).

Bugün güncellemeler `apt` ile gelir; çekirdek güncellenince `pardusm-bootimg`
boot bölümünü yeniden yazar. Bozuk bir çekirdek telefonu açılmaz hale
getirebilir.

**A/B yuvalı cihazlar (OnePlus 6/6T):** `qbootctl` (depoda var) ile
1. Yeni boot.img **etkin olmayan** yuvaya yazılır, o yuva "bir kez dene"
   olarak işaretlenir.
2. Açılış başarılı olursa (kabuk ayağa kalktı: Phosh ya da Pardus Mobil kabuğu;
   `pardusm-durum` benzeri bir denetim geçti) `qbootctl -m` ile yuva kalıcı yapılır.
3. Açılmazsa önyükleyici deneme sayısı bitince eski yuvaya döner.

**A/B'siz cihazlar (Poco F1):** Önceki boot.img `/boot/pardusm-onceki.img`
olarak saklanır. Kurtarma: fastboot ile `fastboot boot pardusm-onceki.img`
(belge: `cihazlar/sdm845/KURULUM.md`).

**Kök dosya sistemi anlık görüntüleri (ileride):** btrfs + snapper (depoda
var). Her `apt upgrade` öncesi anlık görüntü alınır. Ext4'ten btrfs'e geçiş
ayrı bir kararla yapılır (zram ve küçük bellekte btrfs başarımı ölçülmeli).

## 3. Kurulum ve kurtarma aracı

> **Durum:** kurulum betiği yapıldı (`scripts/telefona-yaz.sh`: model, kilit, A/B ve onay
> denetimli; 18 test). Kurtarma ortamı yapılmadı (ANA-PLAN S3).

- **Bugün:** `fastboot` ile elle yazma (`cihazlar/sdm845/KURULUM.md`).
- **Yapıldı:** Bilgisayarda çalışan kurulum betiği
  (`scripts/telefona-yaz.sh`). Bağlı cihazı `fastboot getvar product` ile
  tanır, doğru boot.img'yi seçer, SHA256SUMS'u doğrular, kullanıcıdan açık
  onay alır, A/B yuvasını ayarlar. Yanlış modele yazmayı engellemek en
  önemli görevidir.
- **Kurtarma:** Pardus Mobil'in USB ağı (`pardusm-usb-ag`) ve SSH,
  arayüz açılmasa bile telefona girmeyi sağlar. Kurtarma kipi için
  initramfs'te `pardusm.kurtarma=1` çekirdek parametresiyle yalnızca USB ağı
  ve kabuk açan bir hedef planlanıyor.

## 4. Android uygulamaları (Waydroid)

> **Durum: yapılmadı** (ANA-PLAN U1.08). Karar aşağıda: gerçek telefonda temel işlevler
> doğrulanmadan başlanmaz.

`waydroid` Pardus 25 deposunda **yok**; `lxc` var. Seçenekler:
1. Waydroid'i üst kaynaktan (waydroid/waydroid) ya da başka bir dağıtımın kaynak paketinden
   Pardus Mobil deposu için derlemek. Android imajları (LineageOS tabanlı)
   ayrı indirilir ve kendi lisanslarıyla gelir.
2. Çekirdekte `binder` desteği gerekir. Debian çekirdeğinde (QEMU imajı)
   `CONFIG_ANDROID_BINDER_IPC=m` var (2026-12-14 doğrulandı; binderfs kapalı).
   Mobian sdm845 çekirdeğinde
   doğrulanmalı.

Karar: Kademe 3 (gerçek telefonda arama/SMS/veri) doğrulanmadan
başlanmayacak. Kullanıcı belgesinde "Android uygulaması desteği yok" yazıyor
ve bu doğru kalmalı.

## 5. Kendi uygulamalarımız

- **Pardus Mobil Merkezi** (`uygulamalar/pardusm-merkez`, Rust + GTK4 + libadwaita, yapıldı):
  sistem, güvenlik, güncelleme, bağlantı, disk şifreleme, tanı.
- **Hoş Geldin** (`uygulamalar/pardusm-hosgeldin`, Rust'a taşındı): zorunlu parola değişimi,
  şifreli kökte disk şifreleme adımı.
- **Pardus Mobil kabuğu** (`uygulamalar/pardusm-kabuk`, C++ + Qt 6 Widgets, QML yok): ana
  ekran, kilit ekranı, durum ve gezinme çubukları ([`KABUK-TASARIM.md`](KABUK-TASARIM.md)).
  Kabuk parçaları C++/Qt Widgets ile yazılır; var olan Rust/GTK uygulamaları öyle kalır.
- **Derleme: yapıldı.** Hepsi Pardus 25 chroot'unda, Pardus'un paketleriyle internetsiz
  derlenir (`scripts/uygulama-chroot-derle.sh`; Rust ve CMake).
- **Sıradaki adaylar:** Merkez'e "Yedekleme" sayfası (ANA-PLAN U1.10), birleşik Ayarlar (U1.04).
