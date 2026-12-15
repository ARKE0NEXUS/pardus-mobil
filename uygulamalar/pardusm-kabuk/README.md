# pardusm-kabuk

Pardus Mobil'in kendi mobil kabuğu (deneysel): **ana ekran** (launcher) ve **gezinme
çubuğu**, iki ayrı süreç (`pardusm-kabuk`, `pardusm-kabuk --gezinme`).
**C++17 + Qt 6 Widgets + layer-shell-qt; QML / Qt Quick yok.** Compositor'den ayrı bir
süreçtir. Mimari, protokoller ve yol: [`docs/KABUK-TASARIM.md`](../../docs/KABUK-TASARIM.md).

## Yapı

- `src/cekirdek/`: Qt'siz, yalnızca standart C++ çekirdek (birim testli, `tests/`)
  - `yay`: sönümlü yay (k = 380, z = 0.82), bütün hareketlerin fiziği
  - `hareket`: alt kenar hareketinin niyeti (fırlat = ana ekran, sürükle-bırak = son
    uygulamalar, yana = uygulama değiştir)
  - `metin`: UTF-8, Türkçe büyük/küçük harf (I/İ), şapkasız arama, alfabe sırası, tarih
  - `masaustu`: freedesktop `.desktop` okuyucu (yerelleştirme, OnlyShowIn/NotShowIn,
    TryExec, Hidden, Exec alan kodları ve tırnaklama), uygulama dizinlerini tarama
  - `yol`: SVG yol çözücü (M L H V C S Q T A Z; yay → Bézier)
  - `duzen`: ana ekran sırası, simge renkleri, Pardus Mobil simge çizimleri
  - `pencere_listesi`: açık pencereler (açılış sırası, etkin, son kullanılan, komşu,
    masaüstü dosyasıyla eşleştirme)
- `src/`: Qt Widgets arayüzü
  - `anaekran`: saat, tarih, arama, kinetik kaydırmalı ızgara, açılış geçişi, bildirim
  - `simge`: süperelips kutulu simge; çizim > tek renkli tema simgesi > renkli simge >
    baş harf; basınca ve ilk açılışta yay fizikli
  - `katman`: wlr-layer-shell (`bottom` katmanı); desteği ayrı bir Wayland bağlantısıyla sorar
  - `cizim`: süperelips, vektör simge, gölge, boyama
  - `gezinme`: alt kenarda şerit ve tutamaç; hızlı yukarı fırlatma = ana ekran, yana =
    yandaki uygulama; tutamaç parmağı izler, yayla döner
  - `pencereler`: wlr-foreign-toplevel-management istemcisi (kendi Wayland bağlantısı);
    küçült, öne getir, kapat. Ana ekran açık uygulamayı yeniden başlatmaz, öne getirir
- `protokoller/`: Pardus'ta paketli olmayan protokol XML'leri (kaynak ve lisans README'de)
- `veri/`: `pardusm-kabuk.service` ve `pardusm-kabuk-oturum` (phoc üstünde oturum; Phosh
  ile çakışır, varsayılan olarak kapalı)

## Derleme

Pardus 25 arm64 paketi (internetsiz, Pardus'un paketleriyle; uyarılar hata sayılır):

    sudo ./scripts/uygulama-chroot-derle.sh cikti pardusm-kabuk

Geliştirme (Debian 13 / Pardus 25: `g++ cmake qt6-base-dev qt6-wayland-dev
liblayershellqtinterface-dev libwayland-dev`):

    cmake -S . -B build -DCMAKE_COMPILE_WARNING_AS_ERROR=ON && cmake --build build
    ctest --test-dir build --output-on-failure

Qt olmadan yalnızca çekirdek ve testleri: `cmake -S . -B build -DKABUK_YALNIZ_CEKIRDEK=ON`.

## Denemek

Telefonda: `sudo systemctl start pardusm-kabuk.service`; Phosh'a dönmek:
`sudo systemctl start phosh.service`. Masaüstünde (layer-shell yoksa) tam ekran pencere
olarak açılır.
