# Kademe 4 - Halium ile geniş Android uyumu

Durum: **tasarım + ön çalışma; 2026-12-15'te donduruldu.** Bu belgedeki sayılar 2026-12-14'te
depolar sorgulanarak üretildi (`scripts/halium-kapanis.py`).

> Bu belge kısa vadeli yolu (Droidian'ın imzalı ikilileri) anlatır. Uzun vadeli hedef **kendi
> Halium hattımız**dır: bütün parçalar kaynaktan, Pardus araç zinciriyle; tek genel Android
> sistem kabı; cihaz başına yalnızca çekirdek ve "bir günde port". Plan ve madde kimlikleri:
> [`ANA-PLAN.md`](ANA-PLAN.md) H bölümü. Yeniden açma kararı: H1.04.
>
> İlk CI denemesi (49542987770, `cihaz=halium-miatoll`): kapanış (67 paket) depoya alındı;
> 13 kaynak paketi Droidian'da bozuk ya da eksik (aralarında `libhybris`, `libgbinder`,
> `libglibutil`, `ofono`, `gst-droid`, `bluebinder`; `eksik-kaynaklar.txt`), bu hâliyle
> DAĞITILAMAZ; imaj kurulumu `flatpak` paketinin kurulum sonrası betiğinde (çıkış 2) kaldı
> (H2.18).

## Neden Halium

Ana hat (mainline) çekirdek yolu (Kademe 3) en kararlı yoldur ama yalnızca
çekirdeği ana hatta taşınmış az sayıda telefonda çalışır. Halium yolunda:

- Telefon **kendi Android çekirdeğiyle** (Halium yapılandırmasıyla derlenmiş) açılır.
- Üretici sürücüleri (GPU, kamera, modem, ses, sensör) Android'in `vendor`
  bölümünden, bir LXC kapsayıcısında çalışan küçük bir Android sisteminde
  kalır (`lxc-android`).
- Pardus tarafı bu sürücülere **libhybris** (GPU/EGL), **ofono-binder**
  (modem), **pulseaudio-modules-droid** (ses), **sensorfw-hybris** (sensör),
  **gstreamer1.0-droid** (kamera) köprüleriyle erişir.
- Project Treble'lı (Android 9+ ile çıkmış) telefonlarda Android API
  seviyesine göre ortak paketler (`adaptation-hybris-api28` … `api34`)
  kullanılabilir; cihaza özel kısım çekirdek ve küçük ayar paketine iner.

## Neden Droidian'dan

Droidian, **Debian trixie** tabanlıdır (Pardus 25 ile aynı taban) ve Halium
yığınını Debian paketleri olarak yayınlar:

- Depo: `https://production.repo.droidian.org`, dal `trixie`, 2272 paket (arm64).
- API 28-34 için `adaptation-hybris-apiNN[-phone]`, genel Treble uyarlaması
  `adaptation-android-generic`, Phosh için `adaptation-hybris-phosh`.

Kapanış hesabı (`adaptation-hybris-api33-phone adaptation-hybris-phosh
adaptation-android-generic`): **Pardus'ta olmayan 61 paket** gerekiyor; diğer
bütün bağımlılıklar Pardus'tan karşılanıyor, **hiçbir depoda bulunamayan paket yok.**

Bu 61 paket, sdm845 çekirdeğinde olduğu gibi `scripts/dis-paket-al.sh` ile
imza + parmak izi + SHA256 doğrulamasıyla Pardus Mobil deposuna kopyalanır;
telefonlarda tek depo (Pardus + Pardus Mobil) kalır.

## Bilinen uyumsuzluklar ve kararlar

| Konu | Durum | Karar |
|---|---|---|
| Ses: Droidian PulseAudio (`pulseaudio-modules-droid-*`), Pardus Mobil PipeWire | Birlikte kurulamaz | `pardusm-temel` artık `pipewire-pulse \| pulseaudio` kabul ediyor; Halium cihaz paketi PulseAudio'yu seçer |
| Sensörler: Droidian `sensorfw`, Phosh `iio-sensor-proxy` bekler | `hadess-sensorfw-proxy` köprüsü kapanışta var | Halium cihazlarında köprü kullanılır |
| Modem: Droidian `ofono` + `ofono2mm` (ModemManager taklidi) | `gnome-calls`/`chatty` ModemManager ister | `ofono2mm` kapanışta var; aramalar onunla denenmeli |
| Açılış: Halium çekirdeği + `boot.img` cihaz başına | `flash-bootimage` kapanışta var | `pardusm-bootimg` yerine/yanında değerlendirilecek |
| Güven: Droidian anahtar parmak izi | **Doğrulandı (2026-12-15)**, aşağıya bakın | `depo/dis-anahtarlar/droidian.gpg` yalnızca güncel imza anahtarını içerir; anahtar 2027-01-06'da sona eriyor, yenisi aynı yolla doğrulanmalı |

## Adımlar

1. ~~**Güven:** Droidian arşiv anahtarını bağımsız kaynaktan doğrula,
   `depo/dis-anahtarlar/droidian.gpg` olarak koy, parmak izini yaz.~~ Yapıldı (aşağıda).
2. ~~**Paket listesi**~~ Yapıldı (miatoll): `config/halium/miatoll.conf`, 63 paket.
   Cihaz listeleri genel `config/dis-paketler*.conf` deseninin dışındadır ve yalnızca
   açıkça verilince okunur: `./scripts/dis-paket-al.sh config/halium/miatoll.conf`.
3. **`pardusm-cihaz-halium-apiNN`** üst paketi: Droidian uyarlama paketleri +
   `pulseaudio` + `pardusm-temel`.
4. **İlk cihaz:** Xiaomi `miatoll` seçildi; yedek Google Pixel 3a `sargo`.
   Gerekçe ve plan aşağıda, "İlk cihaz planı" bölümünde.
5. **`cihazlar/halium-<cihaz>/`** tanımı ve `KURULUM.md`.
6. **Doğrulama:** Phosh açılışı, GPU (libhybris), arama/SMS (ofono2mm),
   ses, kamera, sensörler.

## İlk cihaz planı (2026-12-15)

Veri: Droidian `trixie` deposu (`InRelease` tarihi 2026-12-03), arm64
`Packages.gz`; kapanış `scripts/halium-kapanis.py` ile hesaplandı.

| | Xiaomi `miatoll` (Redmi Note 9S / 9 Pro / Poco M2 Pro) | Google Pixel 3a `sargo` | Sony Xperia 5 `bahamut` |
|---|---|---|---|
| Uyarlama paketi (son) | `adaptation-xiaomi-miatoll` 102.3, 2026-08 | `adaptation-google-sargo` 29, 2024-05 | `adaptation-sony-bahamut` 17, 2025-08 |
| Halium çekirdeği | 4.14.336 (`linux-bootimage-xiaomi-miatoll`, 2025-12) | 4.9.124 (2023-12) | 4.14.190 (2024-06) |
| Android API | 29 (`adaptation-hybris-api29-phone`) | 28 (`api28-phone`) | (kumano ortak paketi) |
| Android sistem kabı | telefondaki vendor bölümü | `android-system-google-sargo` paketi | — |
| Pardus'ta olmayan paket (kapanış) | 63 | 65 | hesaplanmadı |

**Seçim: `miatoll`.** Droidian'da etkin olarak bakılıyor (çekirdek ve uyarlama
2025-2026'da güncellenmiş), Türkiye'de çok satılmış ve ikinci elde ucuz bir aile.
Droidian'ın `adaptation-xiaomi-miatoll` meta paketi Lomiri uygulamalarını
(`lomiri-camera-app`, `lomiri-gallery-app`, `droidian-quirks-*`) da çektiği için
**doğrudan kullanılmaz**; Pardus Mobil kendi cihaz paketinde yalnızca donanım
parçalarını seçer:

```
pardusm-cihaz-halium-miatoll
  Depends: pardusm-temel, pulseaudio,
           linux-bootimage-xiaomi-miatoll, adaptation-hybris-api29-phone,
           adaptation-miatoll-configs, adaptation-miatoll-android,
           ofono-binder-plugin, ofono-configs-binder-common, adaptation-hybris-phosh
```

Kapanış (bu yedi paket): Droidian'dan **63 paket**, hepsi depoda bulunuyor.

**Yedek: `sargo`.** Önyükleyici kilidi üretici hesabı gerektirmeden
`fastboot flashing unlock` ile açılır ve Android sistem kabı paket olarak gelir.
Ama cihaz bakımı 2024'te durmuş, çekirdek 2023 tarihli. `miatoll`'da aşılamayan
bir engel çıkarsa (ör. kilit açma) ikinci aday budur.

Uygulama sırası (her adım ayrı commit, gerçek telefona yazmadan önce kullanıcı onayı):

1. ~~`config/halium/miatoll.conf`~~ Yapıldı (2026-12-15): yedi paketin kapanışı, 63
   paket; `dis-paket-al.sh` liste dosyasını argüman olarak alır. CI 49542987770'de denendi:
   ikililer alındı (kapanış sürüm farkındalıklı hesapla 67 paket), 13 kaynak paketi alınamadı.
2. `paketler/pardusm-cihaz-halium-miatoll`: yukarıdaki bağımlılıklar; PipeWire
   yerine PulseAudio (`pulseaudio-modules-droid-*`), sensör köprüsü
   `hadess-sensorfw-proxy`.
3. `cihazlar/halium-miatoll/`: `build.sh` için cihaz tanımı (rootfs imajı;
   `boot.img` Droidian'ın `linux-bootimage` paketinden) ve `KURULUM.md`.
4. CI: İmaj iş akışına `cihaz=halium-miatoll` (yalnızca derleme; Halium
   imajı QEMU'da açılamaz).
5. Gerçek cihazda deneme: **kullanıcı onayı ve cihaz gerekir.** Kurulumdan önce
   Droidian'ın miatoll için istediği Android/vendor yazılım sürümü cihaz
   sayfasından denetlenmeli. Xiaomi önyükleyici kilidi Mi Unlock ile ve hesap
   bekleme süresinden sonra açılır.

### Halium açılışı: boot.img ve kök dosya sistemi (kaynaktan doğrulandı, 2026-12-15)

- **boot.img:** `linux-bootimage-4.14-336-xiaomi-miatoll` paketi `/boot` altına hazır
  `boot.img-<sürüm>`, `dtbo.img-<sürüm>`, `vbmeta.img-<sürüm>` ve `recovery.img-<sürüm>`
  koyar (Droidian `Contents-arm64`). `flash-bootimage` paketi bunları çekirdek
  güncellenince telefonda yazar (`/etc/kernel/bootimage_postinst.d/zz-flash-bootimage`,
  ayarı `/lib/flash-bootimage/<sürüm>.conf`). Pardus Mobil'in `pardusm-bootimg`'i
  Halium cihazlarında **kullanılmaz**.
- **Kök dosya sistemi:** Halium initramfs'i (`initramfs-tools-halium`, droidian dalı,
  `scripts/halium`) önce LVM arar: VG `droidian` ya da `sailfish`, LV `droidian-rootfs`
  (çekirdek satırında `droidian.lvm.disable` ile kapatılır; `droidian.lvm.vg=`,
  `droidian.lvm.root_lv=` ile değiştirilir). Bulamazsa `userdata` bölümünü
  (`userdata`, `UDA`, `DATAFS`, `USERDATA` adlarıyla) bağlar ve sırasıyla
  `rootfs.img` ("halium" düzeni), `ubuntu.img`, `halium-rootfs/` dizinine bakar;
  hiçbiri yoksa kökü sistem bölümünde arar.
- **Pardus Mobil kararı (ilk sürüm):** "halium" düzeni. `build.sh` mevcut ext4
  kök imajını `rootfs.img` olarak üretir; kurulumda `boot`, `dtbo`, `vbmeta`
  fastboot ile yazılır, `rootfs.img` userdata bölümünün köküne kopyalanır.
  LVM düzeni (Droidian'ın fastboot imajları) sonraki adımdır.

## Sınırlar (dürüst değerlendirme)

- "Bütün Android'ler" yine mümkün değil: kilidi açılamayan önyükleyiciler
  (bazı Huawei, ABD Samsung modelleri) ve Halium çekirdeği hiç derlenmemiş
  cihazlar kapsam dışıdır.
- Treble genel uyarlaması bile çoğu cihazda **cihaza özel Halium çekirdeği**
  ister; "tek imaj her telefonda" değil, "tek kök sistem + cihaz başına küçük
  çekirdek/ayar paketi" hedeflenir.
- Android sürücüleri kapalı kaynaktır; güvenlik güncellemeleri üreticinin
  son Android sürümüne bağlı kalır.

## Droidian anahtar doğrulaması (2026-12-15)

İmza anahtarı: **`B03D FCE1 5F8C CC2B 3F4B  6594 5E77 5B2A 27AB 0C94`**
("Droidian development archive automatic signing key (Jan/2025)", rsa4096,
2025-01-06'da oluşturuldu, **2027-01-06'da sona eriyor**).

| Kanal | Sonuç |
|---|---|
| GitHub `droidian/droidian-archive-keyring`, `droidian/droidian.gpg` (commit `b4c3a11b88`, 2025-01-06, Eugenio Paolantonio; commit imzasız) | Anahtar bu dosyada; commit mesajı parmak izini açıkça yazıyor |
| Droidian deposu `production.repo.droidian.org/dists/trixie/InRelease` (2026-12-03) | Yalnızca bu anahtarla doğrulanıyor (`gpgv`: Good signature) |
| Depodaki `droidian-archive-keyring` paketi (2024.04.08) | Eski üç anahtar GitHub'dakiyle aynı; **güncel anahtar pakette yok** (paket yenilenmemiş) |
| keyserver.ubuntu.com | Droidian anahtarlarının hiçbiri yok |
| Üçüncü taraf: `dmdhrumilmistry/motog73` (topluluk portu) | Aynı parmak izini kullanıyor (zayıf kanıt) |

Değerlendirme: Anahtar, birbirinden bağımsız iki altyapıda (GitHub ve Droidian'ın
kendi sunucusu) tutarlı; ikisini birlikte ele geçirmeden sahte bir anahtar bu
sonucu veremez. Droidian'ın imzalı bir duyurusu ya da anahtar sunucusu kaydı
bulunamadı; bu, Mobian anahtarında da kabul ettiğimiz düzeydir.
`depo/dis-anahtarlar/droidian.gpg` yalnızca bu anahtarı içerir (SHA256
`3037cb892235d963df22c66d6af6b50edc5e4ba1a916af9e37fe4814ab441a62`), böylece
`dis-paket-al.sh` başka bir Droidian anahtarıyla imzalanmış depoyu kabul etmez.

**Yapılacak:** Anahtar 2027-01-06'da sona eriyor. Droidian yeni anahtara
geçtiğinde aynı denetim (GitHub + InRelease) tekrarlanmalı; `scripts/halium-kapanis.py`
içindeki varsayılan parmak izi ve bu belge güncellenmeli.
