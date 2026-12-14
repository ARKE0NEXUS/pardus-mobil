# Orta vade tasarımı: şifreleme, güvenli güncelleme, kurtarma, Android uygulamaları

Bu belge henüz yapılmamış işlerin planıdır. Paket adları Pardus 25 arm64
deposunda 2026-12-14 itibarıyla doğrulanmıştır ("var" / "yok").

## 1. Disk şifreleme (LUKS)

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

Bugün güncellemeler `apt` ile gelir; çekirdek güncellenince `pardusm-bootimg`
boot bölümünü yeniden yazar. Bozuk bir çekirdek telefonu açılmaz hale
getirebilir.

**A/B yuvalı cihazlar (OnePlus 6/6T):** `qbootctl` (depoda var) ile
1. Yeni boot.img **etkin olmayan** yuvaya yazılır, o yuva "bir kez dene"
   olarak işaretlenir.
2. Açılış başarılı olursa (Phosh ayağa kalktı, `pardusm-durum` benzeri bir
   denetim geçti) `qbootctl -m` ile yuva kalıcı yapılır.
3. Açılmazsa önyükleyici deneme sayısı bitince eski yuvaya döner.

**A/B'siz cihazlar (Poco F1):** Önceki boot.img `/boot/pardusm-onceki.img`
olarak saklanır. Kurtarma: fastboot ile `fastboot boot pardusm-onceki.img`
(belge: `cihazlar/sdm845/KURULUM.md`).

**Kök dosya sistemi anlık görüntüleri (ileride):** btrfs + snapper (depoda
var). Her `apt upgrade` öncesi anlık görüntü alınır. Ext4'ten btrfs'e geçiş
ayrı bir kararla yapılır (zram ve küçük bellekte btrfs başarımı ölçülmeli).

## 3. Kurulum ve kurtarma aracı

- **Bugün:** `fastboot` ile elle yazma (`cihazlar/sdm845/KURULUM.md`).
- **Sonraki adım:** Bilgisayarda çalışan bir kurulum betiği
  (`scripts/telefona-yaz.sh`). Bağlı cihazı `fastboot getvar product` ile
  tanır, doğru boot.img'yi seçer, SHA256SUMS'u doğrular, kullanıcıdan açık
  onay alır, A/B yuvasını ayarlar. Yanlış modele yazmayı engellemek en
  önemli görevidir.
- **Kurtarma:** Pardus Mobil'in USB ağı (`pardusm-usb-ag`) ve SSH,
  arayüz açılmasa bile telefona girmeyi sağlar. Kurtarma kipi için
  initramfs'te `pardusm.kurtarma=1` çekirdek parametresiyle yalnızca USB ağı
  ve kabuk açan bir hedef planlanıyor.

## 4. Android uygulamaları (Waydroid)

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

## 5. Kendi uygulamalarımız (Rust + GTK4 + libadwaita)

- **Pardus Mobil Merkezi** (`uygulamalar/pardusm-merkez`, yapıldı): sistem,
  güvenlik, güncelleme, bağlantı, tanı.
- **Sıradaki adaylar:** (1) Hoş Geldin'in Rust'a taşınması (bugün Python);
  (2) disk şifreleme parolası sayfası (Bölüm 1); (3) Merkez'e "Yedekleme"
  sayfası (ev dizinini USB/bilgisayara).
- **Derleme:** CI yerel arm64 sunucuda derler ve paketler. Hedef: aynı paketi
  Pardus'un `librust-*-dev` paketleriyle chroot içinde, internetsiz,
  yeniden üretilebilir derlemek. Crate sürümleri buna göre seçildi.
