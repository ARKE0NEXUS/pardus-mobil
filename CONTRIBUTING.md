# Katkı rehberi

Katkılarınızı bekliyoruz. Proje dili Türkçedir (kod içi adlar, yorumlar, belgeler).

## Başlamadan
- Mimari ve derleme: [README.md](README.md)
- Yol haritası: [YOL_HARITASI.md](YOL_HARITASI.md)
- Cihaz ekleme ve test: [docs/CIHAZLAR.md](docs/CIHAZLAR.md)

## Değişiklik gönderirken
1. Testleri çalıştırın: `./tests/hepsi.sh` (paket, boot.img, shellcheck, python).
2. Bir paketi değiştirdiyseniz sürümünü artırın: `./scripts/surum-artir.sh <paket>`.
3. Uygulama eklediyseniz telefonda görüneceğini denetleyin: `./scripts/mobil-uyum.sh`.
4. Yeni bağımlılıkların Pardus deposunda olduğunu denetleyin: `./scripts/paket-derle.sh --kontrol`.
5. Gerçek cihazda denediyseniz `pardusm-tani --rapor` çıktısını ekleyin.

## Uygulama geliştirme
Pardus Mobil'e özgü yeni uygulamalar için önerilen yığın: **Rust + GTK4 +
libadwaita** (gtk-rs). Uygulamalar telefon ekranına (360 piksel genişlik)
uymalı ve masaüstü dosyasında `X-Purism-FormFactor=Workstation;Mobile;` bulunmalıdır.

## Lisans
Gönderdiğiniz katkılar projenin lisansı olan GPL-3.0-or-later ile lisanslanır.
