# Pardus Mobil (PardusM)

Pardus 25 (yirmibes) tabanlı, telefonlar için arm64 işletim sistemi.
Sistem paketleri resmî Pardus deposundan (`depo.pardus.org.tr`) gelir;
Pardus Mobil'e özgü paketler onun üstüne eklenen küçük, imzalı bir depoda durur.
Varsayılan arayüz Phosh'tur (GNOME'un mobil kabuğu). Kendi kabuğumuz **Pardus Mobil kabuğu**
(C++ / Qt Widgets, QML yok; kilit ekranı, durum ve gezinme çubukları, ana ekran ayrı süreçler;
telefon, tablet ve akıllı tahtaya uyarlanır) deneysel olarak imajdadır; uygulama ızgarasından
geçilir ve geri dönülür.

Ana plan: [docs/ANA-PLAN.md](docs/ANA-PLAN.md) · Mimari: [docs/MIMARI.md](docs/MIMARI.md) · Devam rehberi: [docs/DEVAM-REHBERI.md](docs/DEVAM-REHBERI.md) · Yol haritası: [YOL_HARITASI.md](YOL_HARITASI.md) ·
Kabuk: [docs/KABUK-TASARIM.md](docs/KABUK-TASARIM.md) · Kullanıcı kılavuzu ve SSS: [docs/KULLANICI.md](docs/KULLANICI.md)

## Katmanlar

```
┌──────────────────────────────────────────────────────────┐
│ pardusm-cihaz-<cihaz>  çekirdek, firmware, boot.img aracı│  cihaza özel
├──────────────────────────────────────────────────────────┤
│ pardusm-uygulamalar    Telefon, Mesajlar, Rehber, Web ...│
│ pardusm-temel          Phosh, modem, ses, ağ, sensörler  │  Pardus Mobil
│ pardusm-ayarlar        Türkçe, Pardus teması, ilk açılış │  deposu
├──────────────────────────────────────────────────────────┤
│ Pardus 25 (yirmibes + yirmibes-deb + güvenlik), arm64    │  Pardus deposu
└──────────────────────────────────────────────────────────┘
```

Üst paketler sayesinde telefonlar yeni uygulama ve ayarları `apt upgrade` ile alır.

| Paket | Görevi |
|---|---|
| `pardusm-ayarlar` | Phosh'u sistem dilinde açar; Pardus 25 duvar kâğıdı ve `pardus-gnome` ikonları; ilk açılışta disk genişletme |
| `pardusm-temel` | Sistem + Phosh arayüzü + modem/ses/ağ/sensör servisleri (üst paket) |
| `pardusm-uygulamalar` | Telefon (gnome-calls), Mesajlar (chatty), Rehber, GNOME Web, Dosyalar, Hesap Makinesi, Hava Durumu, GNOME Yazılım (güncellemeler) (üst paket) |
| `pardusm-hosgeldin` | İlk girişte açılan tanıtım/ilk ayarlar uygulaması; varsayılan parola değişmeden ileri geçilmez (Rust + GTK4 + libadwaita, `uygulamalar/`) |
| `pardusm-merkez` | Pardus Mobil Merkezi: sistem bilgisi, güvenlik duvarı, güncellemeler, rakamlı PIN, USB ağı, tanı (Rust + GTK4 + libadwaita, `uygulamalar/`) |
| `pardusm-kabuk` | Pardus Mobil kabuğu (deneysel): ana ekran, kilit ekranı (PIN/PAM), durum ve gezinme çubukları; telefon/tablet/akıllı tahta düzeni (C++ + Qt 6 Widgets, `uygulamalar/`; varsayılan kapalı) |
| `pardusm-tani` | Donanım tanı aracı: modem, SIM, mobil veri, SMS, Wi-Fi, ses, sensör denetimi (`pardusm-tani --rapor`) |
| `pardusm-usb-ag` | Telefon USB ile bağlanınca ağ açar (telefon `172.16.42.1`); ekransız hata ayıklama |
| `pardusm-guvenlik` | Otomatik güvenlik güncellemeleri (yalnızca Pardus güvenlik deposu) ve nftables güvenlik duvarı (gelen bağlantılar varsayılan kapalı) |
| `pardusm-cihaz-qemu` | Sanal telefon: çekirdek + açılış durum raporu (otomatik test) |
| `pardusm-cihaz-sdm845` | OnePlus 6/6T, Poco F1: sdm845 çekirdeği, Qualcomm modem/DSP servisleri, firmware çıkarma, `pardusm-bootimg` |

Varsayılan kullanıcı `pardus`, parola `147147` (`config/pardusm.conf`).

## Dizin yapısı

```
build.sh                    imaj derler:  sudo ./build.sh <cihaz>
config/pardusm.conf         sürüm, depolar, kullanıcı, dil
config/paketler/*.list      imaja kurulacak üst paketler
config/dis-paketler.conf    başka depolardan (imza doğrulamalı) alınan paketler
hooks/ozellestir.sh         chroot içinde: kullanıcı, dil, saat, servisler
paketler/<ad>/              Pardus Mobil paketleri (DEBIAN/control + dosyalar)
uygulamalar/<ad>/           kendi uygulamalarımız (Rust + GTK4 + libadwaita)
depo/conf/                  yerel apt deposu yapılandırması (reprepro)
depo/dis-anahtarlar/        dış depoların genel anahtarları
cihazlar/qemu/              sanal telefon
cihazlar/sdm845/            OnePlus 6/6T, Poco F1 (+ KURULUM.md)
cihazlar/android-sablon/    yeni telefon ailesi ekleme rehberi
scripts/                    yardımcı betikler (aşağıda)
tests/                      otomatik testler (./tests/hepsi.sh)
docs/CIHAZLAR.md            desteklenen cihazlar ve test süreci (112/VoLTE dahil)
docs/KULLANICI.md           kullanıcı kılavuzu ve SSS
docs/KAYNAK-KODU.md         GPL: kaynak koduna erişim
docs/DEPO-ANAHTARI.md       depo imza anahtarı: yedekleme ve rotasyon
docs/ORTA-VADE.md           LUKS, güvenli güncelleme, kurtarma, Waydroid planı
tanitim/                    4K tanıtım videosu üretici (video.py)
```

## Derleme (Windows + WSL Ubuntu)

```bash
cd PardusM                         # projenin bulunduğu klasör

sudo ./scripts/hazirla.sh          # bir kez: derleme araçları, arm64 öykünmesi
./scripts/depo-hazirla.sh          # bir kez: Pardus Mobil deposu + imza anahtarı
./scripts/dis-paket-al.sh          # dış paketler (sdm845 çekirdeği)
./scripts/paket-derle.sh           # paketler/* -> .deb -> depo (bağımlılık denetimli)

sudo ./build.sh qemu               # sanal telefon imajı (arm64 öykünmesiyle 30-60 dk)
./scripts/qemu-test.sh             # ekransız aç, otomatik sına
./scripts/qemu-calistir.sh         # telefon boyutunda pencerede aç
./scripts/qemu-ekran.sh            # Phosh'tan gerçek ekran görüntüleri (tanitim/ekranlar)

sudo ./build.sh sdm845             # OnePlus 6/6T, Poco F1 imajı
```

Hepsi tek komutla (testler → depo → paketler → imaj → QEMU testi):
`./scripts/tam-derleme.sh [cihaz]`

Diğer yardımcılar: `./scripts/surum-artir.sh <paket> [yama|kucuk|buyuk]`,
`./scripts/temizle.sh [--is | --cikti <cihaz>]` (disk kullanımı / artık silme).

Uzun derlemeyi arka planda çalıştırmak için: `./scripts/arkaplanda-derle.sh <cihaz>`
(günlük: `/var/tmp/pardusm-build.log`). `--ayrik` ile terminalden bağımsız başlar
(WSL'de systemd varsa geçici bir systemd birimi olarak).

## Tanıtım videosu

```bash
./scripts/qemu-ekran.sh            # isteğe bağlı: gerçek ekran görüntüleri
python3 tanitim/video.py --onizleme 4,13,26   # PNG önizleme
python3 tanitim/video.py           # tanitim/cikti/pardusm-tanitim-4k.mp4 (3840x2160, ffmpeg gerekir)
```

Çıktılar `/srv/pardusm/cikti/<cihaz>/` altında (Windows'tan:
`\\wsl$\Ubuntu-24.04\srv\pardusm\cikti`). Her çıktı klasöründe `SHA256SUMS` bulunur.

| Cihaz | Çıktılar |
|---|---|
| qemu | `pardusm-qemu-rootfs.img`, `vmlinuz`, `initrd.img`, `cmdline.txt` |
| sdm845 | `pardusm-sdm845-rootfs.simg` (fastboot), `pardusm-sdm845-boot-<model>.img` |

### Disk alanı

WSL'in sanal diski C: üzerinde durur ve derleme sırasında büyür; C: dolarsa WSL
G/Ç hatasıyla çöker. Önlemler:

- Sistem doğrudan seyrek bir imaj dosyasına kurulur (kopya yok), sonunda küçültülür.
- `build.sh`, C: üzerinde 2 GB'tan az yer varsa başlamaz (`PARDUSM_GEREKEN_GB`).
- Derleme boyunca bir bekçi C:'yi izler; 1 GB'ın altına düşerse derlemeyi
  durdurur (`PARDUSM_ALT_SINIR_MB`).
- WSL içinde silinen dosyaların yeri Windows'a kendiliğinden dönmez; sanal
  diski küçültmek için WSL kapalıyken (`wsl --shutdown`) yönetici olarak
  `diskpart` → `select vdisk file="...\ext4.vhdx"` → `compact vdisk`.

## Testler

```bash
./tests/hepsi.sh          # hızlı testler (imaj derlemesi gerekmez, ~1 dk)
./scripts/qemu-test.sh    # derlenmiş qemu imajını ekransız açıp sınar
```

| Test | Ne denetler |
|---|---|
| `tests/bootimg-test.sh` | `pardusm-bootimg` her sdm845 modeli için gerçek `boot.img` üretir; `unpack_bootimg` ile açılıp adresler, sayfa boyutu, başlık sürümü, komut satırı ve doğru DTB eklenmesi Mobian değerleriyle karşılaştırılır; hata durumları |
| `tests/paket-test.sh` | Bütün paketler depoya dokunmadan derlenir: bağımlılıklar, sahiplik/izinler, bakım betikleri, conffiles, systemd birimleri ve etkinleştirilmeleri, desktop dosyaları, Python söz dizimi, NetworkManager profil izinleri |
| `tests/build-test.sh` | `build.sh` durağan denetimleri (bağlı kök imajın silinmemesi, kaynak paket listesi, SHA256SUMS) |
| `tests/telefona-yaz-test.sh` | `scripts/telefona-yaz.sh` sahte fastboot ile: tek cihaz, desteklenen ürün, model uyumu, kilit, SHA256, onay, komut sırası |
| `scripts/turkce-denetle.sh` | Derlenmiş imajda dil, klavye, squeekboard Türkçe düzeni, çeviriler, hunspell-tr |
| shellcheck | Bütün betikler |
| GitHub Actions | Yukarıdakiler + paket testleri ve bağımlılık denetimi; Pardus Mobil Merkezi'ni derler, birim testleri, clippy, rustfmt, arm64 .deb |
| `scripts/qemu-test.sh` | Açılışta Phosh çalışıyor mu, kullanıcı/dil doğru mu, disk genişledi mi, çöken servis var mı, güvenlik duvarı etkin mi |

Not: Ubuntu 24.04'ün `mkbootimg` paketi bozuktur (`No module named 'gki'`);
test bunun için yer tutucu kullanır. İmaj derlemesi etkilenmez, çünkü
`boot.img` Pardus'un kendi `mkbootimg`'si ile chroot içinde üretilir.

## Pardus Mobil deposu (yerel)

Yapılandırma projede (`depo/conf/`), veriler WSL'de `/srv/pardusm/`
(depo, imza anahtarı, indeks). Şimdilik yereldir; yayın adresi belirlenince
`config/pardusm.conf` içindeki `PARDUSM_DEPO_URL` doldurulur ve imajlara
eklenir.

- **Kendi paketlerimiz:** `paketler/<ad>/` altında dosya ağacı olarak durur.
  Sürüm `DEBIAN/control` içinden artırılır. `paket-derle.sh`, her bağımlılığın
  Pardus deposunda (ya da `paketler/` altında) olduğunu derlemeden önce denetler.
- **Dış paketler:** `config/dis-paketler.conf` (ör. Mobian'ın sdm845 çekirdeği).
  `dis-paket-al.sh` kaynağın imzalı InRelease dosyasını, anahtarın parmak
  izini ve paketin SHA256 sağlamasını doğrulamadan depoya almaz.

## Gerçek telefona kurulum

Bkz. [cihazlar/sdm845/KURULUM.md](cihazlar/sdm845/KURULUM.md).
Yeni telefon ailesi: [cihazlar/android-sablon/YENI_CIHAZ.md](cihazlar/android-sablon/YENI_CIHAZ.md).

> Uyarı: Kurulum telefondaki Android'i ve tüm verileri siler.

## Lisans

Pardus Mobil'in kendi kodu (betikler, paketler, belgeler) **GNU GPL sürüm 3
ya da sonrası** (GPL-3.0-or-later) ile lisanslanmıştır; tam metin: [LICENSE](LICENSE).

İmajlara giren Pardus/Debian paketleri ve dış depolardan alınan paketler
(ör. Mobian'ın sdm845 çekirdeği) kendi lisanslarıyla dağıtılır. GPL lisanslı
ikili paketler dağıtılırken kaynak kodlarına erişim de sağlanmalıdır
(ayrıntılar: [docs/KAYNAK-KODU.md](docs/KAYNAK-KODU.md)).

"Pardus" adı ve logosu TÜBİTAK'a aittir. Pardus Mobil bağımsız bir projedir;
TÜBİTAK ULAKBİM'in resmî ürünü değildir.
