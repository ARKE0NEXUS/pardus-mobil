# Pardus Mobil kabuğu: tasarım

Durum: **taslak, ilk parça yazıldı** (2026-12-15). Kod: `uygulamalar/pardusm-kabuk`.

Pardus Mobil, Phosh yerine kendi mobil kabuğunu yazıyor. Bu belge mimariyi, teknoloji
seçimini, ilk sürümün kapsamını ve Phosh'tan geçişi anlatır.

## İlkeler

- **Dil Rust**; C++/Qt/QML yok. Arayüz GTK4 (Pardus'un ve GNOME uygulamalarının araç
  takımı), libadwaita'ya bağlı değil: kabuğun görünümü kendi.
- **Compositor ile kabuk ayrı süreçler.** Compositor yalnızca pencere, girdi ve çizim
  yönetir. Ana ekran, son uygulamalar, panel ve kilit ekranı ayrı Wayland istemcileridir;
  standart protokollerle konuşur. Biri çökerse ötekiler ayakta kalır, her biri ayrı
  geliştirilip sınanır.
- **Ana ekran ile son uygulamalar iki ayrı ekran.** (Phosh'ta ikisi aynı yüzeyde; "iyi
  hissettirmiyor".)
- **Hareketler parmağa 1:1 bağlı, yay fizikli.** Parmak kalkınca değer, parmağın hızını
  taşıyarak hedefe yayla gider; kesik kesik animasyon yok.
- **Davranışın referansı etkileşim prototipidir** (ana ekran + son uygulamalar, dokunmatik
  HTML; proje sahibinin çalışma alanında). Kurallar aşağıdaki "Hareketler" tablosunda ve
  `src/hareket.rs`'in birim testlerinde sabitlenmiştir.
- **İnternetsiz, denetlenebilir derleme:** paketler Pardus 25 chroot'unda, Pardus'un
  `librust-*-dev` paketleriyle derlenir (`scripts/uygulama-chroot-derle.sh`).

## Teknoloji seçimi

Pardus 25 arm64 deposu (yirmibes + yirmibes-deb, 2026-12-15 indeksi) denetlendi:

| Crate | Pardus 25 paketi | Not |
|---|---|---|
| gtk4 | `librust-gtk4-dev` 0.9.6 (GTK 4.18.6) | Merkez ve Hoş Geldin'de de kullanılıyor |
| gtk4-layer-shell | `librust-gtk4-layer-shell-dev` 0.4.0, C kütüphanesi 1.0.4 | ana ekran, panel, son uygulamalar |
| libadwaita | `librust-libadwaita-dev` 0.7.2 | kabukta gerekmiyor |
| gdk4-wayland | `librust-gdk4-wayland-dev` 0.9.6 | GTK yüzeyinden ham Wayland nesnelerine geçiş |
| wayland-client / -server | 0.31.8 / 0.31.7 | |
| wayland-protocols (+ -wlr, -misc) | 0.32.6 (0.3.6) | foreign-toplevel, screencopy, session-lock |
| wayland-scanner | 0.31.6 | özel protokolümüzün Rust bağlaması |
| calloop | 0.13.0 (ayrıca 0.10) | **Smithay 0.6 için 0.14 gerekir** |
| smithay | **yok** | |
| drm, gbm, input, udev, xkbcommon, pixman | 0.14.1, 0.18.0, 0.9.0, 0.9.1, 0.8.0, 0.2.1 | Smithay'in istediği sürümlerle örtüşüyor |
| libseat (+ -sys) | **yok** (C kütüphanesi `libseat1` 0.9.1 var) | DRM oturumu için |
| profiling | **yok** | Smithay'in zorunlu bağımlılığı |

Sonuç:

1. **Kabuk istemcileri (ana ekran, son uygulamalar, panel, kilit): Rust + gtk4 +
   gtk4-layer-shell.** Gereken her şey Pardus'ta; hemen başlanabilir. Ham protokoller
   (foreign-toplevel, özel hareket protokolü) için `gdk4-wayland` + `wayland-client`.
2. **Compositor: Smithay 0.6.0.** Bağımlılıklarının büyük çoğunluğu Pardus'ta, sürümleri
   uyumlu. Eksik beş crate (`smithay` 0.6.0, `calloop` 0.14, `profiling`, `libseat`,
   `libseat-sys`) Debian'ın Rust paketleme biçimiyle (`debcargo`) Pardus Mobil deposunda
   paketlenecek; kaynakları depoya girer, lisans izi (docs/KAYNAK-KODU.md) aynı kalır.
   Bu iş, compositor adımının ilk işidir. Smithay 0.7 `rustix` 1.0 ve `thiserror` 2
   istediği için Pardus 25'e daha uzak; 0.6.0 seçildi.
3. Compositor hazır olana dek kabuk **phoc** (Phosh'un wlroots compositor'ü, Pardus'ta
   0.46.0) üstünde çalışır: layer-shell, wlr-foreign-toplevel ve screencopy'yi zaten sunuyor
   (kilit ekranı için ext-session-lock desteği G1'de denetlenecek).

## Mimari

```
                 ┌──────────────── pardusm-compositor (Smithay; şimdilik phoc) ─────────────┐
  dokunmatik ──▶ │ girdi · pencere yerleşimi · çizim · kenar bölgesi                         │
                 └──┬───────────────┬──────────────────┬────────────────┬──────────────────┘
     layer-shell    │  layer-shell  │  foreign-toplevel│ ext-session-   │  pardusm-hareket-v1
     (bottom)       │  (top)        │  + screencopy    │ lock           │  (özel, yalnızca kabuğa)
                 ┌──┴──────┐   ┌────┴───┐   ┌─────────┴──────┐   ┌─────┴───────┐
                 │ ana     │   │ panel  │   │ son uygulamalar│   │ kilit ekranı│
                 │ ekran   │   │        │   │                │   │             │
                 └─────────┘   └────────┘   └────────────────┘   └─────────────┘
                   pardusm-kabuk süreçleri (Rust + GTK4); ortak çekirdek: pardusm_kabuk (lib)
```

| Süreç | Görev | Protokoller |
|---|---|---|
| compositor | pencereler, girdi, çizim; alt kenar bölgesindeki dokunuşları uygulamaya değil kabuğa yollar; kabuğun istediği pencere dönüşümlerini çizer | sunucu: xdg-shell, layer-shell, foreign-toplevel (ext + wlr), screencopy / ext-image-copy-capture, ext-session-lock, input-method/virtual-keyboard, pardusm-hareket-v1 |
| ana ekran | saat, arama, uygulama ızgarası; uygulama başlatma | wlr-layer-shell (`bottom`, dört kenara tutturulu) |
| son uygulamalar | açık uygulamaların kartları; değiştir/kapat | layer-shell (`overlay`), foreign-toplevel, pardusm-hareket-v1 |
| panel | saat, pil, ağ, hızlı ayarlar, bildirimler | layer-shell (`top`, ayrılmış bölge) |
| kilit ekranı | PIN, acil arama | ext-session-lock-v1 |

Hareketlerin kararı ve fiziği tek bir yerde, bağımlılıksız `pardusm_kabuk` kütüphanesinde
(`src/yay.rs`, `src/hareket.rs`) durur; birim testleri prototiple aynı davranışı sabitler.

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

## İlk sürüm (pardusm-kabuk 0.1.0): kapsam

Yapıldı:

- `pardusm-kabuk`: ana ekran. GTK4 + gtk4-layer-shell; `bottom` katmanında ekranı kaplar,
  uygulamalar üstünde açılır. Prototipteki görünüm: saat, Türkçe tarih, "Uygulama ara"
  kutusu, 4 sütunlu uygulama ızgarası. Varsayılan uygulamalar prototipin sırası ve
  renkleriyle başta, ötekiler Türkçe alfabe sırasıyla; tek renkli simgesi olan
  uygulamalar renkli zemin üstünde beyaz. Arama Türkçe büyük/küçük harf ve şapkasız
  yazımı tanır ("isik" → "Işık"); Enter ilk eşleşeni açar. Uygulama kurulup kaldırıldıkça
  ızgara yenilenir. Ana ekran görünürken yay fiziğiyle öne gelir.
- `pardusm_kabuk` kütüphanesi: yay, hareket niyeti, Türkçe metin, düzen (18 birim testi).
- Oturum: `pardusm-kabuk.service` phoc'u ve ana ekranı tty7'de, PAM'li kullanıcı
  oturumuyla başlatır. **Varsayılan olarak etkin değil**, Phosh ile çakışır.
- QEMU denetimi (`scripts/qemu-ekran.sh`, 7. adım): Phosh sınamalarından sonra kabuğu
  başlatır, ana ekranı ekran görüntüsüyle doğrular, ilk simgeye dokunup uygulamanın
  açıldığını wlrctl ve ekranla doğrular.

Bilinen sınırlar (phoc üstünde, özel protokol yokken):

- Açılan uygulamadan ana ekrana hareketle dönülemez (uygulamayı kapatmak gerekir);
  son uygulamalar ekranı yok. Bunlar 0.2'de foreign-toplevel ile, 1:1 hareket ise kendi
  compositor'ümüzle gelir.
- Panel, kilit ekranı, bildirimler, ekran klavyesi denetimi yok: Phosh bunları sağlıyor,
  kabuk varsayılan olmadan önce hepsi gerekli (aşağıda).

## Kendi compositor'ümüz (ayrı adım)

1. Eksik beş crate'i (`smithay` 0.6.0, `calloop` 0.14, `profiling`, `libseat`,
   `libseat-sys`) Pardus Mobil deposunda paketle; `uygulama-chroot-derle.sh` onları da
   kursun. Derleme yine internetsiz.
2. `uygulamalar/pardusm-compositor`: Smithay'in DRM/libinput/libseat arka ucu, xdg-shell,
   layer-shell, ext-session-lock, foreign-toplevel (ext + wlr), screencopy, input-method.
   Telefona göre: tek çıktı, pencereler tam ekran, döndürme, ölçek.
3. `pardusm-hareket-v1` (XML + iki tarafın bağlaması); compositor'de kenar bölgesi ve
   çift tamponlu sahne durumu.
4. QEMU'da (virtio-gpu, Pixman ile yazılım çizimi) mevcut CI ile sınama: ekran
   görüntüsü + hareket senaryoları (QMP dokunmatik ile kenardan fırlatma/sürükleme).
5. OnePlus 6 (sdm845, freedreno GL) üstünde deneme. Gerçek telefona yazma, proje
   sahibinin onayıyla.

## Phosh'tan geçiş planı

| Aşama | İçerik | Varsayılan |
|---|---|---|
| G0 (bu sürüm) | ana ekran phoc üstünde, elle başlatılır | Phosh |
| G1 | panel (saat, pil, ağ, ses, hızlı ayarlar), kilit ekranı (ext-session-lock, PIN, acil arama), bildirim sunucusu, polkit aracısı, ekran klavyesi (squeekboard) denetimi, güç düğmesi ve ekran karartma | Phosh |
| G2 | son uygulamalar (foreign-toplevel + screencopy kartları), alt kenar çubuğu ile ana ekrana dönüş | Phosh |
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

- Birim: `cargo test` (Pardus 25 chroot'unda paket derlenirken de çalışır).
- Denetim iş akışı: `kabuk` işi Debian 13 kapsayıcısında biçim, test ve clippy
  (Ubuntu 24.04'te gtk4-layer-shell yok); arm64 paketi Pardus 25 chroot'unda.
- QEMU (İmaj iş akışı, `cihaz=qemu`): `05_Pardus Mobil kabuğu (deneysel).png`,
  `06_Kabuktan açılan uygulama.png`. QEMU'da 3B hızlandırma olmadığından GTK4
  uygulamaları Cairo ile çizilir (`pardusm-cihaz-qemu` 0.1.5, `GSK_RENDERER=cairo`);
  gerekçe: CI 49543239027'de Merkez'in ilk karesi llvmpipe ile dakikalarca çizilemedi.
