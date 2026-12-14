# Kademe 4 - Halium ile geniş Android uyumu

Durum: **tasarım + ön çalışma**. Bu belgedeki sayılar 2026-12-14'te depolar
sorgulanarak üretildi (`scripts/halium-kapanis.py`).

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
| Güven: Droidian anahtar parmak izi | **Doğrulanmadı** | Parmak izi Droidian'ın kendi kaynağından (ör. GitHub'daki `droidian-archive-keyring` deposu) bağımsız olarak doğrulanmadan hiçbir paket depoya alınmaz |

## Adımlar

1. **Güven:** Droidian arşiv anahtarını bağımsız kaynaktan doğrula,
   `depo/dis-anahtarlar/droidian.gpg` olarak koy, parmak izini yaz.
2. **Paket listesi:**
   ```bash
   DROIDIAN_PARMAK=<doğrulanmış-parmak-izi> ./scripts/halium-kapanis.py --conf \
       adaptation-hybris-api33-phone adaptation-hybris-phosh adaptation-android-generic \
       > config/dis-paketler-halium.conf
   ```
   (`dis-paket-al.sh` bu dosyayı da okuyacak şekilde genişletilmeli.)
3. **`pardusm-cihaz-halium-apiNN`** üst paketi: Droidian uyarlama paketleri +
   `pulseaudio` + `pardusm-temel`.
4. **İlk cihaz:** Droidian'ın resmî desteklediği ve Halium çekirdek paketi
   depoda olan bir telefon (deponun `adaptation-droidian-*` /
   `adaptation-<cihaz>` paketleri: ör. Google Pixel 3a `sargo`, Xiaomi
   Redmi Note 9 Pro / 9S `miatoll`, Sony Xperia 5 `bahamut`, F(x)tec Pro1).
5. **`cihazlar/halium-<cihaz>/`** tanımı ve `KURULUM.md`.
6. **Doğrulama:** Phosh açılışı, GPU (libhybris), arama/SMS (ofono2mm),
   ses, kamera, sensörler.

## Sınırlar (dürüst değerlendirme)

- "Bütün Android'ler" yine mümkün değil: kilidi açılamayan önyükleyiciler
  (bazı Huawei, ABD Samsung modelleri) ve Halium çekirdeği hiç derlenmemiş
  cihazlar kapsam dışıdır.
- Treble genel uyarlaması bile çoğu cihazda **cihaza özel Halium çekirdeği**
  ister; "tek imaj her telefonda" değil, "tek kök sistem + cihaz başına küçük
  çekirdek/ayar paketi" hedeflenir.
- Android sürücüleri kapalı kaynaktır; güvenlik güncellemeleri üreticinin
  son Android sürümüne bağlı kalır.
