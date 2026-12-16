## Özet

<!-- Ne değişti ve neden? İlgili `docs/ANA-PLAN.md` madde kimliğini yazın (ör. K2.05, E27.01). -->

## Kanıt ve Test Sonuçları

<!-- DR1 kuralı: kanıt olmadan "çalışıyor" denmez. Çalıştırdığınız testleri, CI numarasını veya ekran görüntüsünü yazın. -->
- [ ] `./tests/hepsi.sh` geçti
- [ ] İlgili C++ (`ctest` + ASan/UBSan) veya Rust (`cargo test`, `clippy -D warnings`) testleri geçti
- [ ] QEMU / gerçek cihaz doğrulaması eklendi veya gerekçesi açıklandı

## Kalite ve Güvenlik Kontrol Listesi

- [ ] Dil kuralına uyuldu (Türkçe tanımlayıcılar, yorumlar, belgeler ve commit iletileri)
- [ ] Ana hat Linux / QML'siz C++ Qt 6 kabuk / sıfır telemetri mimari kuralları korundu
- [ ] Paket değiştiyse sürüm artırıldı (`./scripts/surum-artir.sh`)
- [ ] Kişisel bilgi veya gizli anahtar sızmadığı doğrulandı (`git grep -n -I -E "@gmail|t\.me/"`)
- [ ] Commitler DCO imzalı (`git commit -s` → `Signed-off-by:`) ve GPL-3.0-or-later uyumlu
