# Katkı Rehberi

Pardus Mobil'e katkılarınızı bekliyoruz. Proje dili **Türkçedir** (kod içi tanımlayıcılar, yorumlar, belgeler, commit iletileri ve konu başlıkları). Katkıda bulunmadan önce [`CODE_OF_CONDUCT.md`](CODE_OF_CONDUCT.md) belgesini okuyun.

## Başlamadan Önce
- Yönetici özeti ve stratejik çerçeve: [`docs/PROJE-TASLAGI.md`](docs/PROJE-TASLAGI.md)
- Ayrıntılı iş listesi (madde kimlikleri): [`docs/ANA-PLAN.md`](docs/ANA-PLAN.md)
- Katmanlı mimari ve kurallar: [`docs/MIMARI.md`](docs/MIMARI.md) · [`docs/DEVAM-REHBERI.md`](docs/DEVAM-REHBERI.md)
- Hızlı `x86_64` KVM geliştirme döngüsü: [`docs/X86-GELISTIRME.md`](docs/X86-GELISTIRME.md)
- Cihaz getirme ve test süreci: [`docs/CIHAZLAR.md`](docs/CIHAZLAR.md) · [`cihazlar/android-sablon/YENI_CIHAZ.md`](cihazlar/android-sablon/YENI_CIHAZ.md)

## Teknoloji ve Mimari Kurallar

1. **Yalnızca Ana Hat (Mainline) Linux (`H1.04`):** Donanım desteği yalnızca ana hat Linux çekirdeği, `.dtb` ve özgür sürücülerle sağlanır; Halium/`libhybris` veya yeniden dağıtımı yasak kapalı bloblar kabul edilmez.
2. **Özgün Kabuk (`uygulamalar/pardusm-kabuk`):** **C++17 + Qt 6 Widgets** (`layer-shell-qt`). **QML / Qt Quick yasaktır** (CI `readelf` ile zorunlu denetler). Mantık katmanı Qt'siz `kabuk_cekirdek` kütüphanesinde yazılır ve birim/bulanık testlerle doğrulanır.
3. **Sistem Uygulamaları (`uygulamalar/pardusm-merkez`, `pardusm-hosgeldin`):** **Rust + GTK4 + libadwaita**. Mobil ekranlara (360 px genişlik, ≥ 48 px dokunma hedefleri) uyumlu olmalı ve `.desktop` dosyasında `X-Purism-FormFactor=Workstation;Mobile;` taşımalıdır.
4. **Cihaz Tanımları:** Yeni cihaz/aile tanımları `docs/sema/cihaz.schema.json` şemasına uygun `cihaz.yaml` ile eklenir ve `scripts/cihaz-uret.py` + `tests/cihaz-test.sh` altın dosya testlerinden geçirilir.
5. **İnternetsiz Derleme & GPL Uyumu:** Tüm paketler Pardus 25 chroot'unda yalnızca Pardus deposu paketleriyle internetsiz derlenebilmelidir (`docs/KAYNAK-KODU.md`).

## Değişiklik Göndermeden Önce Kontrol Listesi

1. Depo testlerini çalıştırın: `./tests/hepsi.sh` (bootimg, cihaz şeması, paketler, UEFI, telefona-yaz, shellcheck, Python AST).
2. Kabuk çekirdeğini sınayın: `cmake -S uygulamalar/pardusm-kabuk -B /tmp/kc -DKABUK_YALNIZ_CEKIRDEK=ON -DKABUK_SANITIZER=ON -DCMAKE_COMPILE_WARNING_AS_ERROR=ON && cmake --build /tmp/kc && ctest --test-dir /tmp/kc --output-on-failure`.
3. Bir paketi değiştirdiyseniz sürümünü artırın: `./scripts/surum-artir.sh <paket>`.
4. Uygulama eklediyseniz mobil uyumunu ve bağımlılıklarını denetleyin: `./scripts/mobil-uyum.sh` ve `./scripts/paket-derle.sh --kontrol`.
5. **Gizlilik denetimi:** Depo herkese açıktır; kişisel veri, e-posta veya gizli anahtar sızmadığını doğrulayın (`git grep -n -I -E "@gmail|t\.me/"`).
6. **Commit ve DCO:** Commit iletisinde ilgili `ANA-PLAN.md` madde kimliğini belirtin (ör. `K2.05: ...`) ve katkınızın özgün olduğunu beyan etmek için **Developer Certificate of Origin (DCO)** imzası (`git commit -s` → `Signed-off-by: Adınız <e-posta>`) ekleyin (`Y1.17`).
7. Gerçek cihazda denediyseniz kişisel verisi maskelenmiş `pardusm-tani --rapor` çıktısını ekleyin.

## Lisans
Gönderdiğiniz tüm katkılar projenin lisansı olan **GNU GPL-3.0-or-later** (`LICENSE`) kapsamında lisanslanır.
