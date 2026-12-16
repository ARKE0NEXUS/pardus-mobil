# Pardus Mobil (PardusM)

[![Denetim](https://github.com/ARKE0NEXUS/pardus-mobil/actions/workflows/denetim.yml/badge.svg?branch=ana)](https://github.com/ARKE0NEXUS/pardus-mobil/actions/workflows/denetim.yml)
[![Lisans: GPL-3.0-or-later](https://img.shields.io/badge/Lisans-GPL--3.0--or--later-blue.svg)](LICENSE)
[![Mimari: arm64 | amd64](https://img.shields.io/badge/Mimari-arm64%20%7C%20amd64-0f766e.svg)](docs/MIMARI.md)
[![Çekirdek: Mainline Linux 6.12+ LTS](https://img.shields.io/badge/%C3%87ekirdek-Mainline%20Linux%206.12%2B-15803d.svg)](docs/ANA-PLAN.md)
[![Kabuk: C++17 / Qt 6 Widgets](https://img.shields.io/badge/Kabuk-C%2B%2B17%20%2F%20Qt%206%20Widgets%20(QML%20yok)-0369a1.svg)](docs/KABUK-TASARIM.md)

**Pardus 25 (`yirmibes`, Debian 13 tabanlı)** üzerine inşa edilen, **yalnızca ana hat (mainline) Linux çekirdeği ve özgür sürücülerle** çalışan, telefon, tablet ve dokunmatik akıllı tahtalar için sıfır telemetrili, özgür yazılım mobil işletim sistemi (`arm64` ve `amd64`).

Sistem paketleri resmî Pardus deposundan (`depo.pardus.org.tr`) gelir; Pardus Mobil'e özgü paketler onun üstüne eklenen küçük, imzalı bir depoda durur. Varsayılan kararlı arayüz **Phosh**'tur. Özgün mobil kabuğumuz **Pardus Mobil kabuğu** (`pardusm-kabuk 0.6.0`, C++17 / Qt 6 Widgets, QML yok; kilit ekranı, durum çubuğu, bildirim/hızlı ayar çekmecesi, gezinme çubuğu, son uygulamalar ve ana ekran ayrı Wayland süreçleri; telefon, tablet ve akıllı tahtaya uyarlanır) imajda kuruludur ve uygulama ızgarasından tek dokunuşla geçilip geri dönülebilir.

> **Yöneticiler ve Karar Vericiler İçin:** Projenin stratejik gerekçesi, küresel karşılaştırması, 6 katmanlı mimarisi, iş paketleri (İP1–İP8), ekip/laboratuvar planı ve 12 slaytlık sunum akışı → **[`docs/PROJE-TASLAGI.md`](docs/PROJE-TASLAGI.md)**

**Temel Belgeler:** [Yönetici Proje Taslağı](docs/PROJE-TASLAGI.md) · [Ana Plan (619 madde)](docs/ANA-PLAN.md) · [Mimari](docs/MIMARI.md) · [Yol Haritası](YOL_HARITASI.md) · [Kabuk Tasarımı](docs/KABUK-TASARIM.md) · [x86_64 Hızlı Geliştirme](docs/X86-GELISTIRME.md) · [Devam Rehberi](docs/DEVAM-REHBERI.md) · [Kullanıcı Kılavuzu](docs/KULLANICI.md)

---

## Katmanlar

```
┌──────────────────────────────────────────────────────────────────────────┐
│ 6. Uygulamalar         Telefon, Mesajlar, Merkez, Hoş Geldin, Mağaza ... │
│ 5. Kabuk ve Deneyim    pardusm-kabuk (C++/Qt6, ayrı süreçler) / Phosh    │
│ 4. Mobil Servisler     ModemManager, PipeWire, NetworkManager, OTA ...   │  Pardus Mobil
│ 3. Pardus Mobil Temel  Pardus 25 (arm64/amd64), systemd, güvenlik, LUKS2 │  deposu + Pardus 25
├──────────────────────────────────────────────────────────────────────────┤
│ 2. Mobil Çekirdek      %100 Ana Hat (Mainline) Linux 6.12+ LTS (SoC)     │  cihaza özel
│ 1. Cihaz Katmanı       cihaz.yaml, DTB, UCM2, boot.img / UEFI, firmware  │  (ince BSP)
└──────────────────────────────────────────────────────────────────────────┘
```

Üst paketler sayesinde cihazlar yeni uygulama ve ayarları standart paket/imaj güncellemeleriyle alır; 3–6. katmanlar tüm mimari ve cihazlarda aynı kaynaktan üretilir.

| Paket / Uygulama | Görevi |
|---|---|
| `pardusm-ayarlar` | Phosh'u sistem dilinde açar; Pardus 25 duvar kâğıdı ve `pardus-gnome` ikonları; ilk açılışta disk genişletme (`growpart`/ext4/LUKS2) |
| `pardusm-temel` | Sistem + Phosh arayüzü + saf PipeWire/WirePlumber + modem/ağ/sensör servisleri (üst paket) |
| `pardusm-uygulamalar` | Telefon (`gnome-calls`), Mesajlar (`chatty`), Rehber, GNOME Web, E-posta (`geary`), Haritalar, Kamera, Dosyalar, Saat, Takvim, PDF, Medya, GNOME Yazılım (üst paket) |
| `pardusm-hosgeldin` | İlk girişte açılan tanıtım/kurulum uygulaması; varsayılan parola değişmeden ileri geçilmez, şifreli kökte disk şifrelemesi adımı (Rust + GTK4 + libadwaita, `0.4.0`) |
| `pardusm-merkez` | Pardus Mobil Merkezi: sistem bilgisi, güvenlik duvarı, güncellemeler, PIN, LUKS2 birim anahtarı yenileme, USB ağı, tanı (Rust + GTK4 + libadwaita, `0.4.1`) |
| `pardusm-kabuk` | Özgün Pardus Mobil kabuğu (deneysel): ana ekran, kilit ekranı (PIN/PAM, kalıcı bekleme, gizlilik sınırı), durum çubuğu, bildirim sunucusu ve hızlı ayar çekmecesi, gezinme çubuğu, son uygulamalar (`--son`); telefon/tablet/akıllı tahta uyarlanır düzeni (C++17 + Qt 6 Widgets, QML yok, `0.6.0`) |
| `pardusm-tani` | Donanım ve sistem tanı aracı: modem, SIM, veri, SMS, Wi-Fi, ses, sensör ve `DR2` açılış/güvenlik kapısı (`pardusm-tani --saglik`, `--rapor`) |
| `pardusm-usb-ag` | Telefon USB ile bağlanınca ağ açar (telefon `172.16.42.1`); ekransız hata ayıklama |
| `pardusm-guvenlik` | Otomatik güvenlik güncellemeleri (yalnızca Pardus güvenlik deposu) ve `nftables` güvenlik duvarı (gelen bağlantılar varsayılan kapalı) |
| `pardusm-cihaz-qemu` / `qemu-amd64` | `arm64` ve `x86_64` (KVM) sanal telefon/tablet geliştirme ve CI test imajları |
| `pardusm-cihaz-amd64-uefi` | `x86_64` tablet, 2'si-1 arada ve akıllı tahtalar için GPT + 512 MB ESP + `systemd-boot` önyüklenebilir UEFI imajı |
| `pardusm-cihaz-sdm845` | OnePlus 6/6T, Poco F1: `sdm845` ana hat çekirdeği (Mobian veya kaynaktan `6.12.117-pardusm-sdm845`), Qualcomm modem/DSP servisleri, `droid-juicer`, `pardusm-bootimg` |

Varsayılan kullanıcı `pardus`, geçici başlangıç parolası `147147` (`config/pardusm.conf`; ilk açılışta değiştirilmesi zorunludur).

## Dizin yapısı

```
build.sh                    imaj derler:  sudo ./build.sh <cihaz>
config/pardusm.conf         sürüm, depolar, kullanıcı, dil
config/cekirdek/            ana hat çekirdek yapılandırma ekleri (MGLRU, PSI, BBR)
config/paketler/*.list      imaja kurulacak üst paketler
config/dis-paketler.conf    başka depolardan (GPG imza + SHA256 doğrulamalı) alınan paketler
hooks/                      chroot özelleştirme ve LUKS2 şifreleme kancaları
paketler/<ad>/              Pardus Mobil Debian paketleri (DEBIAN/control + dosyalar)
uygulamalar/<ad>/           özgün bileşenler (C++17/Qt6 kabuk + Rust/GTK4 uygulamalar)
depo/conf/                  yerel apt deposu yapılandırması (reprepro, arm64 + amd64)
depo/dis-anahtarlar/        dış depoların genel anahtarları
cihazlar/<hedef>/           cihaz.yaml (şema doğrulamalı), cihaz.conf ve kurulum belgeleri
  qemu/                     arm64 sanal telefon
  qemu-amd64/               x86_64 KVM hızlı geliştirme VM'i
  amd64-uefi/               x86_64 UEFI GPT + systemd-boot tablet/tahta imajı
  sdm845/                   OnePlus 6/6T, Poco F1 (+ KURULUM.md)
  android-sablon/           yeni ana hat cihaz ailesi ekleme rehberi
scripts/                    derleme, çekirdek, device_gen.py, KVM/QEMU test ve flaşlama betikleri
tests/                      otomatik testler (./tests/run-all.sh)
docs/PROJE-TASLAGI.md       yöneticiler için stratejik proje teklifi ve 12 slaytlık sunum akışı
docs/ANA-PLAN.md            619 etkin ana maddelik ayrıntılı teknik plan ve DR5 tasarımları
docs/X86-GELISTIRME.md      x86_64 KVM hızlı geliştirme ve arm64 çapraz geçiş rehberi
docs/CIHAZLAR.md            desteklenen cihazlar ve test süreci (112/VoLTE dahil)
docs/KULLANICI.md           kullanıcı kılavuzu ve SSS
docs/SIFRELEME.md           LUKS2 + unl0kr disk şifreleme (deneysel)
docs/KAYNAK-KODU.md         GPL: kaynak koduna erişim ve statik Rust crate izi
docs/DEPO-ANAHTARI.md       depo imza anahtarı: yedekleme ve rotasyon
docs/sema/cihaz.schema.json cihaz.yaml JSON Schema v1 tanımı
tanitim/                    4K tanıtım videosu üretici (video.py)
```

## Derleme ve Hızlı Geliştirme

Ayrıntılı `x86_64` KVM geliştirici akışı için: [`docs/X86-GELISTIRME.md`](docs/X86-GELISTIRME.md).

```bash
cd PardusM                         # projenin bulunduğu klasör

sudo ./scripts/setup-host.sh       # bir kez: derleme araçları, arm64 öykünmesi
./scripts/init-repo.sh             # bir kez: Pardus Mobil deposu + imza anahtarı
./scripts/fetch-external-pkgs.sh   # dış paketler (sdm845 çekirdeği, kaynak paketiyle)
./scripts/build-packages.sh        # paketler/* -> .deb -> depo (bağımlılık denetimli)

sudo ./build.sh qemu-amd64         # hızlı x86_64 KVM sanal cihaz imajı
./scripts/qemu-dev.sh              # tek komutla KVM geliştirici VM'i (telefon/tablet/tahta)

sudo ./build.sh amd64-uefi         # x86_64 UEFI GPT + systemd-boot tablet/tahta imajı
sudo ./scripts/qemu-uefi-test.sh   # OVMF UEFI + genişletme otomatik testi

sudo ./build.sh qemu               # arm64 sanal telefon imajı
./scripts/qemu-test.sh             # ekransız aç, otomatik sına
./scripts/qemu-screenshots.sh      # Phosh ve kabuktan gerçek ekran görüntüleri

sudo ./build.sh sdm845             # OnePlus 6/6T, Poco F1 imajı (kendi çekirdeğimiz: PARDUSM_KERNEL=pardusm)
```

Hepsi tek komutla (testler → depo → paketler → imaj → QEMU testi): `./scripts/build-all.sh [cihaz]`.
Diğer yardımcılar: `./scripts/bump-version.sh <paket> [patch|minor|major]`, `./scripts/clean.sh [--work | --out <cihaz>]`, `./scripts/build-background.sh <cihaz>`.

## Çıktılar

Çıktılar `/srv/pardusm/cikti/<cihaz>/` altında oluşur. Her çıktı klasöründe `SHA256SUMS` ve `source-packages.txt` (GPL kaynak izi) bulunur.

| Cihaz | Mimari | Çıktılar |
|---|---|---|
| `qemu` | `arm64` | `pardusm-qemu-rootfs.img`, `vmlinuz`, `initrd.img`, `cmdline.txt` |
| `qemu-amd64` | `amd64` | `pardusm-qemu-amd64-rootfs.img`, `vmlinuz`, `initrd.img`, `cmdline.txt` |
| `amd64-uefi` | `amd64` | `pardusm-amd64-uefi-disk.img` (GPT + 512 MB ESP + `systemd-boot` + kök) |
| `sdm845` | `arm64` | `pardusm-sdm845-rootfs.simg` (`fastboot`), `pardusm-sdm845-boot-<model>.img` |

### Disk alanı koruması (WSL)
WSL'in sanal diski C: üzerinde durur ve derleme sırasında büyür:
- Sistem doğrudan seyrek bir imaj dosyasına kurulur ve sonunda küçültülür.
- `build.sh`, C: üzerinde 2 GB'tan az yer varsa başlamaz (`PARDUSM_GEREKEN_GB`); bekçi 1 GB altında derlemeyi durdurur (`PARDUSM_ALT_SINIR_MB`).
- Büyük imaj ve çekirdek derlemeleri GitHub Actions'ın yerel `arm64`/`x86_64` sunucularında çalıştırılır.

## Testler ve Kalite Kapıları

```bash
./tests/run-all.sh          # hızlı testler (imaj derlemesi gerekmez, ~1 dk)
./scripts/qemu-test.sh     # derlenmiş qemu imajını ekransız açıp sınar
```

| Test / Kapı | Ne denetler |
|---|---|
| `tests/bootimg-test.sh` | `pardusm-bootimg` her `sdm845` modeli için gerçek `boot.img` üretir; `unpack_bootimg` ile adresler, sayfa boyutu, başlık sürümü, komut satırı ve DTB doğrulanır |
| `tests/device-test.sh` | `cihaz.yaml` JSON Schema v1 doğrulaması, olumsuz girdi reddi ve `scripts/device_gen.py` altın dosya testleri |
| `tests/package-test.sh` | Bütün paketler derlenerek bağımlılık, sahiplik/izin, bakım betikleri, `conffiles`, `systemd` birimleri, `.desktop`, Flatpak/Flathub ve A/B sağlık kapısı denetlenir |
| `tests/uefi-test.sh` | `amd64-uefi` GPT/ESP/systemd-boot yapılandırma ve genişletme denetimleri |
| `tests/build-test.sh` & `helper-test.sh` | `build.sh` durağan güvenlik denetimleri, kaynak paket listesi, `SHA256SUMS` ve yardımcı betikler |
| `tests/flash-phone-test.sh` | `scripts/flash-phone.sh` sahte `fastboot` ile 18 güvenlik denetimi (model uyumu, kilit, SHA256, onay, A/B sırası) |
| `tests/i18n-test.sh` | `pardusm-kabuk` `.ts`/`.qrc` ve Rust uygulamalarının `.po` Türkçe çeviri katalogları doğrulanır |
| `pardusm-kabuk` CI | Debian 13'te `-Werror`, `clang-tidy`, **QML/Qt Quick bağımlılığı yok** (`readelf`), Qt'siz çekirdek (`shell_core`) + offscreen arayüz testleri, **ASan/UBSan + 4 `libFuzzer` hedefi** |
| `uygulama` & `uygulamalar-arm64` CI | `pardusm-merkez` ve `pardusm-hosgeldin` (`rustfmt`, `clippy -D warnings`, birim testleri) + Pardus 25 chroot'unda internetsiz `arm64` `.deb` üretimi ve crate lisans izi |
| `shellcheck` & Python AST | Bütün betikler ve Python araçları |
| `qemu-screenshots.sh` & `qemu-board.sh` | Phosh, zorunlu parola, LUKS2 disk şifreleme, özgün kabuk (kilit, ana ekran, uygulama açma, bildirim, son uygulamalar) ve 1920×1080 akıllı tahta doğrulaması |

## Tanıtım videosu

```bash
./scripts/qemu-screenshots.sh                # isteğe bağlı: gerçek ekran görüntüleri
python3 tanitim/video.py --preview 4,13,26   # PNG önizleme
python3 tanitim/video.py                     # tanitim/cikti/pardusm-tanitim-4k.mp4 (3840x2160, ffmpeg)
```

## Gerçek telefona kurulum ve katkı

- Gerçek telefona kurulum: [`cihazlar/sdm845/KURULUM.md`](cihazlar/sdm845/KURULUM.md) *(Uyarı: Kurulum telefondaki Android'i ve tüm verileri siler).*
- Yeni ana hat cihaz ailesi ekleme: [`cihazlar/android-sablon/YENI_CIHAZ.md`](cihazlar/android-sablon/YENI_CIHAZ.md).
- Katkı ve davranış kuralları: [`CONTRIBUTING.md`](CONTRIBUTING.md) · [`CODE_OF_CONDUCT.md`](CODE_OF_CONDUCT.md) · [`SECURITY.md`](SECURITY.md).

## Lisans ve Yasal Bildirim

Pardus Mobil'in kendi kodu (kabuk, uygulamalar, betikler, paketler, belgeler) **GNU GPL sürüm 3 ya da sonrası** (`GPL-3.0-or-later`) ile lisanslanmıştır; tam metin: [LICENSE](LICENSE).

İmajlara giren Pardus/Debian paketleri ve dış depolardan alınan paketler kendi lisanslarıyla dağıtılır. GPL lisanslı ikili paketler dağıtılırken kaynak kodlarına eksiksiz erişim sağlanır (ayrıntılar: [docs/KAYNAK-KODU.md](docs/KAYNAK-KODU.md)).

> "Pardus" adı ve logosu TÜBİTAK'a aittir. Pardus Mobil bağımsız bir özgür yazılım projesidir; TÜBİTAK ULAKBİM'in resmî ürünü değildir.
