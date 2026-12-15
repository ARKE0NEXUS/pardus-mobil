# Pardus Mobil kabuğu: tasarım

Durum: **taslak, ilk parça yazıldı** (2026-12-15). Kod: `uygulamalar/pardusm-kabuk`.

Pardus Mobil, Phosh yerine kendi mobil kabuğunu yazıyor. Bu belge mimariyi, teknoloji
seçimini, ilk sürümün kapsamını ve Phosh'tan geçişi anlatır.

## İlkeler

- **Dil C++17, arayüz Qt 6 Widgets. QML / Qt Quick yok.** Görünüm tamamen kendi
  çizimimiz (QPainter); Plasma Mobile ve Lomiri (ikisi de QML) bu yüzden elendi. İkili,
  CI'da `libQt6Qml` / `libQt6Quick`'e bağlanmadığı denetlenerek derlenir.
- **Compositor ile kabuk ayrı süreçler.** Compositor yalnızca pencere, girdi ve çizim
  yönetir; içinde arayüz kodu yoktur. Ana ekran, son uygulamalar, panel ve kilit ekranı
  ayrı Wayland istemcileridir; standart protokollerle konuşur. Biri çökerse ötekiler ayakta
  kalır, compositor değişince istemcilerin kodu değişmez.
- **Ana ekran ile son uygulamalar iki ayrı ekran.** (Phosh'ta ikisi aynı yüzeyde; "iyi
  hissettirmiyor".)
- **Hareketler parmağa 1:1 bağlı, yay fizikli.** Parmak kalkınca değer, parmağın hızını
  taşıyarak hedefe yayla gider; kesik kesik animasyon yok.
- **Özgün görünüm:** kendi simge çizimlerimiz (vektör), süperelips simge kutuları,
  prototipin renkleri. Plasma Shell'in ya da Phosh'un kopyası değil.
- **Davranışın referansı etkileşim prototipidir** (ana ekran + son uygulamalar, dokunmatik
  HTML; proje sahibinin çalışma alanında). Kurallar aşağıdaki "Hareketler" tablosunda ve
  `src/cekirdek/hareket.cpp`'nin birim testlerinde sabitlenmiştir.
- **İnternetsiz, denetlenebilir derleme:** paketler Pardus 25 chroot'unda, yalnızca
  Pardus'un paketleriyle derlenir (`scripts/uygulama-chroot-derle.sh`).

## Teknoloji seçimi

Pardus 25 arm64 deposu (yirmibes + yirmibes-deb, 2026-12-15 indeksi):

| Ne | Pardus 25 paketi | Kullanım |
|---|---|---|
| Qt 6 Widgets | `qt6-base-dev` 6.8.2 | kabuk istemcilerinin arayüzü |
| Qt Wayland | `qt6-wayland` / `-dev` 6.8.2 | Wayland platform eklentisi |
| layer-shell-qt | `liblayershellqtinterface-dev` 6.3.4 (+ `layer-shell-qt`) | ana ekran, panel, son uygulamalar |
| Qt SVG eklentileri | `qt6-svg-plugins` 6.8.2 | tema simgeleri (SVG) |
| libwayland | `libwayland-dev` 1.23.1 | foreign-toplevel, özel protokol, destek sorgusu |
| wlroots | `libwlroots-0.18-dev` 0.18.2 | **kendi compositor'ümüz** |
| phoc | `phoc` 0.46.0 | compositor hazır olana dek |
| Derleyici | `g++` 14.2, `cmake` 3.31 | |

Not: `liblayershellqtinterface-dev` derleme sırasında bir QML modülü paketini de kurar
(paket bağımlılığı); kabuk onu kullanmaz, çalışma zamanı paketine (`liblayershellqtinterface6`)
QML gelmez.

Sonuç:

1. **Kabuk istemcileri: C++17 + Qt 6 Widgets + layer-shell-qt.** Gereken her şey Pardus'ta.
   Ham protokoller (foreign-toplevel, özel hareket protokolü) için `libwayland-client` ve
   `wayland-scanner`.
2. **Compositor: C++17 + wlroots 0.18** (C API; Qt yok). Pardus'ta paketli, ek paketleme
   gerekmez; phoc da wlroots tabanlı olduğundan geçiş riski düşük.
3. Compositor hazır olana dek kabuk **phoc** üstünde çalışır: layer-shell,
   wlr-foreign-toplevel ve screencopy'yi zaten sunuyor (kilit ekranı için ext-session-lock
   desteği G1'de denetlenecek).

Eski değerlendirme: ilk sürüm (0.1.0) Rust + gtk4 + gtk4-layer-shell ile yazılmıştı;
compositor için Smithay 0.6.0 düşünülmüştü (Pardus'ta `smithay`, `calloop` 0.14,
`profiling`, `libseat`, `libseat-sys` eksikti). Dil kararı 2026-12-15'te C++/Qt Widgets
olarak değişti; Rust kodu git geçmişinde (d3d1f1e).

## Mimari

```
                 ┌──────────── pardusm-compositor (C++ + wlroots; şimdilik phoc) ───────────┐
  dokunmatik ──▶ │ girdi · pencere yerleşimi · çizim · kenar bölgesi                         │
                 └──┬───────────────┬──────────────────┬────────────────┬──────────────────┘
     layer-shell    │  layer-shell  │  foreign-toplevel│ ext-session-   │  pardusm-hareket-v1
     (bottom)       │  (top)        │  + screencopy    │ lock           │  (özel, yalnızca kabuğa)
                 ┌──┴──────┐   ┌────┴───┐   ┌─────────┴──────┐   ┌─────┴───────┐
                 │ ana     │   │ panel  │   │ son uygulamalar│   │ kilit ekranı│
                 │ ekran   │   │        │   │                │   │             │
                 └─────────┘   └────────┘   └────────────────┘   └─────────────┘
                 kabuk süreçleri (C++ + Qt Widgets); ortak çekirdek: kabuk_cekirdek (std C++)
```

| Süreç | Görev | Protokoller |
|---|---|---|
| compositor | pencereler, girdi, çizim; alt kenar bölgesindeki dokunuşları uygulamaya değil kabuğa yollar; kabuğun istediği pencere dönüşümlerini çizer | sunucu: xdg-shell, layer-shell, foreign-toplevel (ext + wlr), screencopy / ext-image-copy-capture, ext-session-lock, input-method/virtual-keyboard, pardusm-hareket-v1 |
| ana ekran | saat, arama, uygulama ızgarası; uygulama başlatma | wlr-layer-shell (`bottom`, dört kenara tutturulu) |
| son uygulamalar | açık uygulamaların kartları; değiştir/kapat | layer-shell (`overlay`), foreign-toplevel, pardusm-hareket-v1 |
| panel | saat, pil, ağ, hızlı ayarlar, bildirimler | layer-shell (`top`, ayrılmış bölge) |
| kilit ekranı | PIN, acil arama | ext-session-lock-v1 |

Hareketlerin kararı ve fiziği tek bir yerde, Qt'siz `kabuk_cekirdek` kütüphanesinde
(`yay`, `hareket`) durur; aynı kod compositor'de de kullanılabilir.

### Özel protokol: `pardusm-hareket-v1`

Standart protokollerle yapılamayan tek şey: alt kenardan başlayan bir hareketi uygulamaya
değil kabuğa vermek ve kabuğun, hareket sürerken uygulama pencerelerini parmağa bağlı
olarak ölçekleyip kaydırabilmesi. Android'de başlatıcı aynı işi "recents animation" ile,
uygulama pencerelerinin yüzeylerini kendi sürecinden yöneterek yapar; burada da öyle:

- `pardusm_kabuk_yoneticisi_v1` (global; yalnızca compositor'ün başlattığı kabuk
  sürecine görünür, `WAYLAND_SOCKET` ile verilen ayrı bağlantı)
  - `kenar_al(kenar, kalinlik) → pardusm_kenar_v1`
  - `sahne_al(wl_surface) → pardusm_sahne_v1`
- `pardusm_kenar_v1`: compositor, kenar bölgesinde (varsayılan 44 mantıksal px)
  başlayan dokunuşları uygulamaya göndermez, bu nesneye yollar:
  `basladi(seri, zaman, x, y)`, `hareket(zaman, x, y)`, `bitti(zaman)`, `iptal()`.
- `pardusm_sahne_v1`: kabuğun her karede istediği pencere görünümü:
  `pencere(toplevel, x, y, olcek, kose, saydamlik)`, `gizle(toplevel)`,
  `serbest_birak()` (olağan yerleşime dön). Durum **çift tamponludur** ve kabuğun kendi
  yüzeyinin `wl_surface.commit`'iyle birlikte uygulanır: kartlar (compositor'ün çizdiği
  canlı pencereler) ile kabuğun çizdiği etiketler ve karartma aynı karede kıpırdar.
  `toplevel`, `ext_foreign_toplevel_handle_v1`'dir.

Etkinleştirme, kapatma, küçültme için yeni istek yok: foreign-toplevel yönetimi yeterli.
XML, compositor adımında `protokoller/pardusm-hareket-v1.xml` olarak yazılır ve
`wayland-scanner` ile iki tarafa bağlanır.

## Hareketler (prototipten)

Birimler mantıksal piksel ve milisaniye; yay k = 380, z = 0.82 (≈ %1 taşma).

| Nerede | Hareket | Sonuç |
|---|---|---|
| ana ekran | simgeye dokun | uygulama simgeden büyüyerek açılır |
| ana ekran | alt kenardan yukarı (> 50 px) | son uygulamalar |
| ana ekran | alt kenarda yana (> 30 px, yatay > 1.2 × dikey) | son kullanılan uygulamaya dön |
| uygulama | alt kenardan hızlı yukarı fırlat (vy < −0.6 px/ms) | ana ekran |
| uygulama | alt kenardan yukarı sürükle, bırak | son uygulamalar |
| uygulama | alt kenarda yana (yol > ekranın %20'si ya da hız > 0.4 px/ms) | yandaki uygulama |
| uygulama | 50 px'ten az çekip bırak | iptal, uygulamaya döner |
| son uygulamalar | kartı yukarı at (> 150 px ya da hızlı) | uygulamayı kapat |
| son uygulamalar | karta dokun / boşluğa dokun | o uygulama / ana ekran |

Sürüklenen uygulamanın ölçeği ekranın %55'i kadar çekişte 1 → 0.58 iner; ana ekran
geride 0.94 ölçek ve 0.65 karartmayla bekler. Hız, son 90 ms'deki noktalardan ölçülür.

## İlk sürüm (pardusm-kabuk 0.3.0): kapsam

Yapıldı:

- **Ana ekran** (`pardusm-kabuk`): Qt 6 Widgets + layer-shell-qt; `bottom` katmanında
  ekranı kaplar, uygulamalar üstünde açılır. Prototipteki zemin (iki ışıklı degrade), saat
  ve Türkçe tarih (dokununca Saat / Takvim), "Uygulama ara" kutusu (büyüteç ve temizle
  çizimleriyle), 4 sütunlu, parmakla kinetik ve yaylı taşmalı kaydırılan ızgara.
- **Simgeler:** süperelips kutu (degrade, iç parlama, katmanlı yumuşak gölge; önbellekli).
  Seçim sırası: Pardus Mobil'in kendi vektör çizimi (Telefon, Mesajlar, Web, Merkez, Saat,
  Dosyalar, Kamera, Harita, Takvim, Müzik, Hesap, Hava) → temanın tek renkli simgesi (beyaza
  boyanır) → uygulamanın renkli simgesi (buzlu cam zemin) → adın baş harfi. Basınca yayla
  küçülür; ilk açılışta sırayla yaylı girişle belirir; odak halkasıyla klavyeyle gezilebilir.
- **Açılış geçişi:** dokunulan simgeden tam ekrana, uygulamanın renginde yaylı büyüme;
  uygulama penceresi üstünde açılınca söner. Açılamazsa kısa bildirim.
- **Gezinme çubuğu** (ayrı süreç, `pardusm-kabuk --gezinme`): alt kenarda, `top` katmanında,
  yüksekliği kadar yer ayıran şerit ve tutamaç. Alt kenardan hızlı yukarı fırlatma = ana
  ekran (açık pencereler wlr-foreign-toplevel ile küçültülür), yana kaydırma = açılış
  sırasındaki yandaki uygulama, ana ekrandayken yana = son kullanılan uygulama. Tutamaç
  parmağı izler, bırakınca yayla döner; karar çekirdekteki `hareket::Iz`'den.
- **Açık uygulamayı öne getirme:** ana ekranda zaten açık (küçültülmüş) bir uygulamaya
  dokunulunca yeni kopya başlatılmaz, penceresi öne getirilir (app_id ya da StartupWMClass).
- **Uygulama listesi:** kendi `.desktop` okuyucumuz (yerelleştirilmiş ad, anahtar sözcükler,
  OnlyShowIn/NotShowIn, TryExec, Hidden, Exec alan kodları ve tırnaklama, Terminal=true).
  Uygulama kurulup kaldırıldıkça ızgara yenilenir. Sabit uygulamalar prototip sırasıyla
  başta, ötekiler Türkçe alfabe sırasıyla.
- **Arama:** Türkçe büyük/küçük harf (I/İ) ve şapkasız yazım ("isik" → "Işık"); ad, genel
  ad, açıklama ve anahtar sözcüklerde; Enter ilk eşleşeni açar, Esc temizler; ana ekranda
  yazmaya başlamak aramayı başlatır.
- **Çekirdek kütüphane** (Qt'siz): yay, hareket niyeti, Türkçe metin, `.desktop`, SVG yol,
  düzen, pencere listesi; 35 birim testi.
- **Oturum:** `pardusm-kabuk.service` phoc'u ve ana ekranı tty7'de, PAM'li kullanıcı
  oturumuyla başlatır; her adımı ve çıkış kodunu günlüğe yazar, ana ekran kapanırsa yeniden
  başlatır. **Varsayılan olarak etkin değil**, Phosh ile çakışır.
- **QEMU denetimi** (`scripts/qemu-ekran.sh`, 7. adım): Phosh sınamalarından sonra kabuğu
  başlatır, ana ekranı ekran görüntüsüyle doğrular, ilk simgeye dokunup uygulamanın
  açıldığını wlrctl ve ekranla doğrular, sonra gezinme çubuğunda fırlatma hareketiyle ana
  ekrana dönüşü doğrular; açılmazsa bütün oturum günlüğünü döker.

Bilinen sınırlar (phoc üstünde, özel protokol yokken):

- Son uygulamalar ekranı yok (sürükle-bırak şimdilik ana ekrana döner); G2'de screencopy
  kartlarıyla gelir. Hareket sırasında uygulama penceresi parmağa 1:1 bağlı küçülmez: bunun
  için kendi compositor'ümüz ve `pardusm-hareket-v1` gerekir (G3).
- Panel, kilit ekranı, bildirimler, ekran klavyesi denetimi yok: Phosh bunları sağlıyor,
  kabuk varsayılan olmadan önce hepsi gerekli (aşağıda).

## Kendi compositor'ümüz (ayrı adım)

1. `uygulamalar/pardusm-compositor` (C++17 + wlroots 0.18): DRM/libinput/libseat arka ucu,
   xdg-shell, layer-shell, ext-session-lock, foreign-toplevel (ext + wlr), screencopy,
   input-method. Telefona göre: tek çıktı, pencereler tam ekran, döndürme, ölçek.
2. `pardusm-hareket-v1` (XML + `wayland-scanner` ile iki tarafın bağlaması); compositor'de
   kenar bölgesi ve çift tamponlu sahne durumu; kabukta `kabuk_cekirdek::hareket` ve `yay`.
3. QEMU'da (virtio-gpu, Pixman ile yazılım çizimi) mevcut CI ile sınama: ekran görüntüsü +
   hareket senaryoları (QMP dokunmatik ile kenardan fırlatma/sürükleme).
4. OnePlus 6 (sdm845, freedreno GL) üstünde deneme. Gerçek telefona yazma, proje
   sahibinin onayıyla.

## Phosh'tan geçiş planı

| Aşama | İçerik | Varsayılan |
|---|---|---|
| G0 (bu sürüm) | ana ekran phoc üstünde, elle başlatılır | Phosh |
| G1 | panel (saat, pil, ağ, ses, hızlı ayarlar), kilit ekranı (ext-session-lock, PIN, acil arama), bildirim sunucusu, polkit aracısı, ekran klavyesi (squeekboard) denetimi, güç düğmesi ve ekran karartma | Phosh |
| G2 | alt kenar çubuğu ile ana ekrana dönüş ve uygulama değiştirme (0.3.0 yazıldı, QEMU sınaması bekliyor), son uygulamalar (foreign-toplevel + screencopy kartları) | Phosh |
| G3 | pardusm-compositor + pardusm-hareket-v1: prototipteki 1:1 hareketler | Phosh |
| G4 | OnePlus 6'da günlük kullanım denemesi; ölçütler sağlanınca varsayılan değişir | **pardusm-kabuk** |

Phosh'un bugün sağladığı ve G4'ten önce karşılanması gerekenler: kilit ekranı ve
kilitliyken acil arama, SIM PIN sorusu, gelen arama ekranı (gnome-calls ile), bildirimler,
hızlı ayarlar (Wi-Fi, mobil veri, Bluetooth, uçak kipi, parlaklık, döndürme kilidi), ekran
klavyesinin açılıp kapanması, ekran görüntüsü, boşta karartma ve kilitleme, geri bildirim
(feedbackd) olayları.

Geçiş geri alınabilir: Phosh paketleri imajda kalır;
`systemctl enable pardusm-kabuk.service && systemctl disable phosh.service` ve tersi.
Ölçütler (G4): QEMU denetiminin bütün kabuk sınamaları geçer; OnePlus 6'da bir hafta
günlük kullanımda kilit, arama, SMS, bildirim ve ekran klavyesi sorunsuz.

## Sınama

- Birim: `ctest` (çekirdek, 35 test; Pardus 25 chroot'unda paket derlenirken de çalışır).
- Denetim iş akışı, `kabuk` işi (Debian 13 kapsayıcısı; Ubuntu 24.04'te layer-shell-qt 6
  yok): uyarılar hata sayılarak derleme, ctest, clang-tidy (bugprone, clang-analyzer,
  performance), QML/Qt Quick bağımlılığı olmadığının denetimi. arm64 paketi Pardus 25
  chroot'unda aynı ölçütlerle.
- QEMU (İmaj iş akışı, `cihaz=qemu`): `05_Pardus Mobil kabuğu (deneysel).png`,
  `06_Kabuktan açılan uygulama.png`, `07_Hareketle ana ekrana dönüş.png`. QEMU'da 3B hızlandırma olmadığından GTK4
  uygulamaları Cairo ile çizilir (`pardusm-cihaz-qemu` 0.1.5, `GSK_RENDERER=cairo`);
  gerekçe: CI 49543239027'de Merkez'in ilk karesi llvmpipe ile dakikalarca çizilemedi,
  CI 49587855075'te bu ayarla ilk denemede göründü.
