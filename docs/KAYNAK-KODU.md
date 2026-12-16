# Kaynak koduna erişim (GPL uyumu)

Pardus Mobil imajları ve deposu GPL ve benzeri lisanslı ikili paketler içerir.
Bu lisanslar, ikiliyi dağıtan herkesin karşılık gelen kaynak koduna da erişim
sağlamasını ister. Pardus Mobil bunu üç katmanda karşılar.

## 1. Pardus Mobil'in kendi paketleri

`pardusm-*` paketlerinin kaynağı bu depodur (`paketler/`). Paketler betik ve
yapılandırma dosyalarından oluşur; ikili içermez. Her paket
`/usr/share/doc/<paket>/copyright` (GPL-3.0-or-later) ve `changelog.gz`
taşır. Bunları `scripts/build-packages.sh` üretir, `tests/package-test.sh` denetler.

### Rust uygulamaları (ikili)

`uygulamalar/` altındaki Rust uygulamaları (`pardusm-merkez`,
`pardusm-hosgeldin`) GPL-3.0-or-later lisanslı ikililerdir ve Rust crate'lerini
(gtk4-rs, libadwaita-rs, glib-rs vb.; çoğu MIT ya da MIT/Apache-2.0) **statik**
bağlar. Crate'ler crates.io'dan değil, Pardus 25 deposundaki `librust-*-dev`
paketlerinden alınır (`scripts/build-apps-chroot.sh`). Derleme sırasında
her crate için lisans, yazarlar ve onu sağlayan Pardus/Debian kaynak paketi
kaydedilir; `scripts/package-app.sh` bunlardan:

- `copyright` dosyasına her crate için bir DEP-5 paragrafı (telif sahipleri,
  lisans, kaynak paketi) ve kullanılan her lisansın metnini (MIT gömülü,
  Apache-2.0 için `/usr/share/common-licenses/Apache-2.0`, ötekiler crate'in
  kendi lisans dosyasından) yazar. İmajlarda `/usr/share/doc` altında yalnızca
  `copyright` tutulduğu için bildirimler bu dosyadadır;
- control dosyasına `Static-Built-Using:` alanını (ör. `rust-gtk4 (= 0.9.6-1)`)
  yazar. Bu kaynak paketlerin aynı sürümü Pardus deposunda `deb-src` olarak
  bulunur (bkz. 3. bölüm); `apt-get source rust-gtk4=<sürüm>` ile alınır.

Denetim iş akışı her uygulama paketinde bu alanın ve crate bildirimlerinin
bulunduğunu doğrular.

### C++ uygulamaları (Pardus Mobil kabuğu)

`pardusm-kabuk` (C++ + Qt 6 Widgets) üçüncü taraf kodunu **statik bağlamaz**: Qt
(LGPL-3), layer-shell-qt, libwayland ve PAM paylaşımlı kütüphane olarak Pardus'tan gelir;
ikilinin bağlandığı kütüphaneler derleme günlüğünde listelenir ve QML/Qt Quick'e
bağlanmadığı CI'da denetlenir. Pakete giren tek üçüncü taraf girdi, istemci kodu
derlemede üretilen Wayland protokol tanımıdır
(`uygulamalar/pardusm-kabuk/protocols/`, kaynağı ve izin bildirimi oradaki README'de).

### Kendi sdm845 çekirdeğimiz (deneysel)

`scripts/build-kernel.sh` (Çekirdek iş akışı) çekirdeği Mobian'ın kaynak paketinden derler
(bkz. 2. bölüm, aynı doğrulama zinciri). Bu çekirdek dağıtılırsa karşılık gelen kaynak:
depodaki Mobian kaynak paketi (`linux-6.12-sdm845`, aynı sürüm) + Pardus Mobil yapılandırma eki
(`config/cekirdek/sdm845.ek`) + derleme betiği; tam `.config` dosyası paketle birlikte
`config-<sürüm>` olarak yayımlanır. `make bindeb-pkg` kaynak paketi üretmediğinden, çekirdek
paketiyle birlikte bu üçü depoda tutulmadan çekirdek ikilisi dağıtılmaz.

## 2. Dış depolardan alınan paketler

`config/dis-paketler*.conf` içindeki paketler (ör. Mobian'ın
`linux-image-6.12-sdm845` çekirdeği) `scripts/fetch-external-pkgs.sh` ile alınır.
Betik ikili paketle birlikte **aynı sürümün kaynak paketini** de (`.dsc`,
`.orig.tar.*`, `.debian.tar.*`) indirir ve Pardus Mobil deposuna ekler.
Doğrulama zinciri ikiliyle aynıdır: kaynak deponun imzalı `InRelease`
dosyası → `Sources.gz` SHA256 → her kaynak dosyasının SHA256 değeri.

Kaynağı depodan almak:

```sh
echo "deb-src [signed-by=/usr/share/keyrings/pardusm-depo.gpg] <PARDUSM_DEPO_URL> yirmibes-mobil main" \
  | sudo tee /etc/apt/sources.list.d/pardusm-kaynak.list
sudo apt update && apt-get source linux-image-6.12-sdm845
```

Yukarıdan (upstream) kaynak: Mobian çekirdek kaynak paketi, `repo.mobian.org`
deposunun `trixie` dalında (`main/source/Sources.gz`).
Depoya eklenen kaynak sürümü ikiliyle birebir aynıdır; sürüm bilgisi her
imajın `source-packages.txt` dosyasında yazılıdır.

Kaynak indirmeyi geçici olarak kapatmak için (yalnızca yerel deneme):
`PARDUSM_FETCH_SOURCE=0 ./scripts/fetch-external-pkgs.sh`. Böyle bir depo dağıtılmamalıdır.

**Droidian'ın bozuk kaynakları (Halium, 2026-12-15):** Droidian aynı adlı orig
tarball'ı farklı derlemelerde farklı içerikle yayımlamış; havuzda yalnızca biri
duruyor. Örnek: `audiosystem-passthrough_1.3.0.orig.tar.xz` — ikili paketin
sürümü (`1.3.0-1+droidian1+…f49813c`) `098c55…` bekliyor, havuzdaki dosya eski
derlemenin `180923…` değeriyle eşleşiyor. Bu sürümün birebir kaynağı Droidian
sunucusunda yok. Deneysel Halium derlemesi `PARDUSM_KAYNAK_ESNEK=1` ile çalışır:
ikili paketler yine katı doğrulanır, sağlaması tutmayan kaynak depoya **alınmaz**
ve `$PARDUSM_VERI/depo/eksik-kaynaklar.txt` dosyasına yazılır. Bu listede satır
olan bir depo ya da imaj **dağıtılmaz**; önce kaynak Droidian'dan (git deposu ve
sürüm etiketi) istenmeli ya da paket kaynaktan yeniden derlenmelidir.

## 3. Pardus / Debian paketleri

İmajdaki diğer bütün paketler Pardus 25 (`yirmibes`) deposundan değiştirilmeden
alınır. Kaynakları aynı depoda `deb-src` olarak yayımlanır:

```sh
echo "deb-src https://depo.pardus.org.tr/pardus yirmibes main contrib non-free non-free-firmware" \
  | sudo tee /etc/apt/sources.list.d/pardus-kaynak.list
sudo apt update && apt-get source <paket>
```

Her imajın çıktı dizininde `source-packages.txt` bulunur: imaja giren her
kaynak paketin adı ve tam sürümü. Pardus deposu eski sürümleri kaldırırsa
`https://snapshot.debian.org` üzerinden aynı sürüm bulunabilir. Bir imajı
herkese açık dağıtırken, o imajdaki kaynak paketleri en az üç yıl erişilebilir
tutmak dağıtıcının sorumluluğundadır (GPL-2.0 madde 3, GPL-3.0 madde 6).

## Yazılı teklif

Bir Pardus Mobil imajını bu depodaki kaynağa erişim olmadan aldıysanız,
imajdaki herhangi bir GPL lisanslı bileşenin kaynağını proje deposunda bir
konu (issue) açarak isteyebilirsiniz:
`https://github.com/ARKE0NEXUS/pardus-mobil/issues`.
