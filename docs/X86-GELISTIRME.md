# x86_64 Hızlı Geliştirme ve Çapraz Mimari Akışı

Bu rehber (`A4.05`, `DR5.17`), telefon donanımı beklemeden 3–6. katmanların tamamını
(temel sistem, servisler, `pardusm-kabuk`, `pardusm-merkez`, `pardusm-hosgeldin`, gelecekte
`pardusm-compositor` ve A/B OTA) **KVM hızlandırmalı `x86_64` üzerinde dakikalar içinde**
geliştirip ardından tek kaynakla `arm64` (`sdm845` ve diğer ana hat telefonlara) taşıma
akışını anlatır.

## Neden önce `x86_64`?

- **Tek kaynak, iki mimari:** `uygulamalar/` ve `paketler/` altındaki tüm kod `amd64` ve
  `arm64` için ortaktır. Fark yalnızca 1–2. katmandadır (`cihaz.yaml` + çekirdek/DTB).
- **KVM hızı:** `x86_64` Linux makinede (özellikle bol RAM ve SSD'li geliştirme iş
  istasyonunda) `qemu-amd64` ve `amd64-uefi` donanım hızlandırmasıyla saniyeler içinde açılır;
  telefon flaşlama beklemeden kabuk, bildirim, son uygulamalar, kilit ekranı ve UEFI geri
  dönüşü denenebilir.
- **Güvenlik notu (güçlü yerel makine):** 64 GB RAM + NVMe SSD gibi yüksek donanımlı bir
  masaüstü bilgisayar, yerel imaj/çekirdek/KVM derlemeleri için idealdir; ancak halka açık
  depoya doğrudan *self-hosted GitHub Actions runner* olarak bağlanmamalıdır (PR kaynaklı
  kod çalıştırma riski). Bunun yerine geliştirici makinesinde doğrudan yerel derleme + test
  ve CI için GitHub'ın kendi barındırdığı `ubuntu-24.04` / `ubuntu-24.04-arm` sunucuları
  kullanılır.

## 1. Hızlı yerel C++ / Rust geliştirme döngüsü (saniyeler)

Kabuğun Qt'siz çekirdeği, bulanık sınama duman testleri ve ASan/UBSan bellek denetimi
doğrudan geliştirici makinesinde saniyeler içinde çalışır:

```bash
# Çekirdek birim testleri + bulanık sınama (Release, -Werror)
cmake -S uygulamalar/pardusm-kabuk -B /tmp/kabuk-build \
  -DKABUK_YALNIZ_CEKIRDEK=ON -DCMAKE_COMPILE_WARNING_AS_ERROR=ON
cmake --build /tmp/kabuk-build -j"$(nproc)"
ctest --test-dir /tmp/kabuk-build --output-on-failure

# ASan + UBSan ile bellek ve tanımsız davranış denetimi
cmake -S uygulamalar/pardusm-kabuk -B /tmp/kabuk-san \
  -DKABUK_YALNIZ_CEKIRDEK=ON -DKABUK_SANITIZER=ON \
  -DCMAKE_BUILD_TYPE=Debug -DCMAKE_COMPILE_WARNING_AS_ERROR=ON
cmake --build /tmp/kabuk-san -j"$(nproc)"
ctest --test-dir /tmp/kabuk-san --output-on-failure

# Clang libFuzzer (isteğe bağlı, uzun süreli tarama)
CXX=clang++ cmake -S uygulamalar/pardusm-kabuk -B /tmp/kabuk-fuzz \
  -DKABUK_YALNIZ_CEKIRDEK=ON -DKABUK_FUZZ=ON
cmake --build /tmp/kabuk-fuzz -j"$(nproc)"
/tmp/kabuk-fuzz/fuzz-yol -max_total_time=60
```

Tam Qt 6 Widgets kabuğu + başsız `offscreen` arayüz testleri (Pardus 25 / Debian 13):

```bash
cmake -S uygulamalar/pardusm-kabuk -B /tmp/kabuk-tam -DCMAKE_COMPILE_WARNING_AS_ERROR=ON
cmake --build /tmp/kabuk-tam -j"$(nproc)"
ctest --test-dir /tmp/kabuk-tam --output-on-failure
```

Depo çapında tüm durağan testler, `cihaz.yaml` altın dosya testleri ve `shellcheck`:

```bash
bash tests/hepsi.sh
```

## 2. `x86_64` imaj derleme ve tek komutla KVM geliştirme VM'i

```bash
# 1) Yerel depo, uygulamalar (amd64) ve paketler
./scripts/depo-hazirla.sh
PARDUSM_MIMARI=amd64 sudo -E ./scripts/uygulama-chroot-derle.sh /tmp/uyg-amd64
PARDUSM_MIMARI=amd64 ./scripts/paket-derle.sh
PARDUSM_MIMARI=amd64 ./scripts/uygulama-depoya-ekle.sh /tmp/uyg-amd64/*.deb

# 2) Hızlı QEMU imajı (veya gerçek x86 tablet/PC için amd64-uefi)
sudo -E ./build.sh qemu-amd64
# UEFI + GPT + systemd-boot disk imajı:
# sudo -E ./build.sh amd64-uefi

# 3) Tek komutla KVM geliştirici VM'i (telefon / tablet / tahta profilleri)
./scripts/qemu-gelistir.sh --ekran telefon --ram 4096 --paylas "$PWD"
./scripts/qemu-gelistir.sh --cihaz amd64-uefi --ekran tahta --ram 4096
```

Misafir içinde paylaşılan dizini bağlayıp yeni derlenen ikilileri imajı baştan kurmadan
denemek için:

```bash
sudo mkdir -p /mnt/pardusm
sudo mount -t 9p -o trans=virtio,version=9p2000.L pardusm /mnt/pardusm
```

Varsayılan kip `snapshot` olduğundan imaj dosyası değişmez; kalıcı değişiklik için `--kalici`
verilir.

## 3. Otomatik QEMU doğrulama (CI ile birebir aynı)

```bash
# qemu-amd64: açılış, Phosh, parola akışı, kabuk 0.6.0, bildirim, son uygulamalar, akıllı tahta
PARDUSM_CIHAZ=qemu-amd64 sudo -E ./scripts/derleme-sonrasi.sh

# amd64-uefi: OVMF UEFI + systemd-boot + GPT + pardusm-genislet + geri dönüş çekirdeği
sudo -E ./scripts/qemu-uefi-test.sh
```

## 4. `x86_64`'ten `arm64` telefona (`sdm845`) geçiş

`x86_64`'te doğrulanan her değişiklik aynı kaynaktan `arm64` paketlerine ve gerçek telefona
taşınır:

1. `Denetim` CI'ı (`uygulamalar-arm64`) tüm Rust ve C++ uygulamalarını Pardus 25 `arm64`
   chroot'unda internetsiz derler ve `ctest` ile doğrular.
2. Çekirdek gerektiğinde `scripts/cekirdek-derle.sh --aile sdm845` (veya `Çekirdek` iş akışı)
   ile kaynaktan `linux-image-*-pardusm-sdm845` paketi üretilir.
3. `sudo -E ./build.sh sdm845` (kendi çekirdeğimiz için `PARDUSM_CEKIRDEK=pardusm`) ile
   `rootfs.simg` + model başına `boot-*.img` + `SHA256SUMS` üretilir.
4. Gerçek cihaza kurulum yalnızca `docs/CIHAZLAR.md` adımları ve `scripts/telefona-yaz.sh`
   güvenlik denetimleriyle yapılır.
