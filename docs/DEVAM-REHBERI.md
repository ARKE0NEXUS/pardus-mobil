# Devam rehberi (başka bir araçla ya da başka bir geliştiriciyle sürdürmek için)

Son güncelleme: 2026-12-16 (ana plan: 619 etkin ana madde + 57 kapsam dışı/arşiv Halium; tek yol ana hat/mainline; yöneticiler için proje taslağı: [`PROJE-TASLAGI.md`](PROJE-TASLAGI.md)). Bu belge, işe yeni başlayan bir geliştiricinin (insan ya da yapay
zekâ aracı) projeyi kaldığı yerden, aynı kurallarla sürdürmesi için gereken her şeyi içerir.
Önce [`PROJE-TASLAGI.md`](PROJE-TASLAGI.md) (yönetici özeti), [`ANA-PLAN.md`](ANA-PLAN.md) (ne yapılacak), [`MIMARI.md`](MIMARI.md) (katmanlar) ve
[`../YOL_HARITASI.md`](../YOL_HARITASI.md) (kısa durum) okunmalı.

## 1. Çalışma kuralları

1. **Dil:** kaynak kod, dosya adları, tanımlayıcılar, teknik yorumlar ve commit iletileri **İngilizce**; son kullanıcı arayüzü `.ts`/`.po`/`.mo` kataloglarıyla **Türkçe**, proje/yönetişim belgeleri Türkçe.
2. **Kanıt:** bir şey CI çıktısı, QEMU ekran görüntüsü ya da gerçek cihaz sınaması olmadan
   "çalışıyor" diye işaretlenmez. Planlarda işaretler: `[x]` doğrulandı (kanıtı yanında),
   `[~]` yazıldı / doğrulanıyor, `[ ]` yapılmadı.
3. **Durulacak yerler (proje sahibinin onayı):** gerçek telefona yazma (fastboot), depoyu ya da
   imajları yeni bir yerde yayımlama, imza anahtarlarıyla ilgili her şey, ad/marka kararları.
4. **Gizlilik:** depo herkese açık. Kişisel bilgi (ad, e-posta, sohbet içeriği, bağlantılar)
   depoya girmez. Her gönderimden önce: `git grep -n -I -E "@gmail|t\.me/"` boş olmalı.
5. **Mimari kurallar:** **yalnızca ana hat (mainline) Linux çekirdeği ve özgür sürücüler**
   (Halium proje sahibi kararı `H1.04` ile kapsam dışı bırakıldı); kabuk C++17 + Qt 6 Widgets,
   **QML / Qt Quick yok** (CI denetliyor); compositor ile kabuk ayrı süreçler; cihaz farkı
   yalnızca cihaz katmanında (`CK`) ve çekirdekte (`MÇ`).
6. **Derleme:** her paket Pardus 25 chroot'unda, Pardus'un paketleriyle, internetsiz derlenir
   (`scripts/build-apps-chroot.sh`); dış paketler imza + SHA256 zinciriyle alınır.
7. **Küçük adımlar:** her değişiklik ayrı commit, sonra CI; kırmızı CI düzeltilmeden üstüne
   yeni iş eklenmez.

## 2. Ortam (geliştirici makinesi) ve tuzaklar

- Windows + WSL Ubuntu 24.04. **C: sürücüsünde yer çok az:** WSL'e büyük paket (ör. Qt
  geliştirme paketleri) kurulmaz, imaj yerelde derlenmez. Ağır işler GitHub Actions'ta.
- Windows'ta Python yok; Python ve kabuk betikleri WSL'de çalıştırılır.
- **Yerel testler (WSL):**
  - Depo testleri: `./tests/run-all.sh` (bootimg, build, package, flash-phone, helper, uefi, device, i18n, shellcheck, python AST).
  - Kabuğun Qt'siz çekirdeği (`shell_core`):
    `cmake -S uygulamalar/pardusm-kabuk -B /tmp/kc -DSHELL_CORE_ONLY=ON -DSHELL_SANITIZER=ON -DCMAKE_COMPILE_WARNING_AS_ERROR=ON && cmake --build /tmp/kc && ctest --test-dir /tmp/kc --output-on-failure`
  - Kabuğun Qt arayüzü yerelde derlenemez (Ubuntu 24.04'te layer-shell-qt 6 yok): Denetim
    iş akışının `kabuk` işi Debian 13 kapsayıcısında derler (-Werror, ctest, clang-tidy).
  - Rust uygulamaları (Windows'ta GTK olmadan tip denetimi): `.claude` dışındaki notlar için
    Denetim iş akışına bakın; asıl derleme CI'da.
- **Gönderim:** `git -c http.sslBackend=openssl push origin ana` (dal adı `ana`).
- **Toplu metin düzeltmesinde dikkat:** Perl ile `s{...}{...}` yaparken metindeki `{`, `}`,
  `/` karakterleri ayraçla çakışabiliyor; çok satırlı ve özel karakterli düzeltmelerde dosya
  düzenleyiciyi kullanın.

## 3. CI (GitHub Actions)

Depo: `ARKE0NEXUS/pardus-mobil`. Araç: `gh` (oturum açık olmalı).

| İş akışı | Ne zaman | Ne yapar |
|---|---|---|
| `denetim.yml` | her gönderimde | shellcheck, paket testleri, Rust uygulamaları, **kabuk (Debian 13)**, arm64 Pardus chroot paketleri |
| `imaj.yml` | elle | hedef mimarinin yerel sunucusunda (`arm64` / `x86_64`) imaj derler; `qemu`/`qemu-amd64` için QEMU sınamaları + ekran görüntüleri, `amd64-uefi` için OVMF UEFI + GPT testi. Girdiler: `cihaz` (`qemu`/`qemu-amd64`/`amd64-uefi`/`sdm845`), `sifreli`, `kabuk`, `cekirdek`, `video` |
| `cekirdek.yml` | elle | kendi sdm845 çekirdeğimizi kaynaktan derler (`scripts/build-kernel.sh`) |
| `video.yml` | elle | tanıtım videosu |

Sık komutlar:

```sh
gh run list -R ARKE0NEXUS/pardus-mobil --limit 8
gh workflow run imaj.yml -R ARKE0NEXUS/pardus-mobil --ref ana -f cihaz=qemu -f video=false -f sifreli=false -f kabuk=false
gh run view <çalışma> -R ARKE0NEXUS/pardus-mobil --json jobs --jq '.jobs[] | "\(.conclusion) \(.name) \(.databaseId)"'
gh api repos/ARKE0NEXUS/pardus-mobil/actions/jobs/<iş>/logs --allow-escape-sequences | sed 's/\x1b\[[0-9;]*m//g' > gunluk.txt
gh run download <çalışma> -R ARKE0NEXUS/pardus-mobil -n pardusm-qemu-sonuc -D sonuc
```

`kabuk=false` (Phosh açılışı) tam akışı sınar: Phosh kilidi, hoş geldin/merkez pencereleri, parola akışı,
ardından kabuk elle başlatılır. `kabuk=true` (kabukla açılış) Phosh adımlarını atlar, yalnızca parola
yardımcısını ve kabuğu (yeniden başlatarak) sınar; bu kipte 01–04 Phosh ekranları ve tanıtım videosu
girdileri üretilmez.

QEMU sonucu (`pardusm-qemu-sonuc`) içindeki ekranlar **açılıp gözle bakılmalı**:
`01_Kilit ekranı` … `04_Pardus Mobil Merkezi` (Phosh), `05_Kabuk kilit ekranı`,
`06_Kabuk ana ekranı`, `07_Kabuktan açılan uygulama`, `08_Hareketle ana ekrana dönüş`,
`09_Akıllı tahta ve tablet (yatay)`, `10_Akıllı tahta kilit ekranı`; ara ekranlar `a*`, `p*`,
`k*` (kabuk başarısızsa `k0_kabuk-son-ekran.png`).

## 4. Bilinen davranışlar (zor bulunanlar)

- **Kabuk günlükleri:** kabuk oturumu PAM ile `session-N.scope`'a taşınır, süreçlerin stderr'i
  günlüğe ulaşmaz. Kabuk süreçleri syslog'a `pardusm-kabuk` kimliğiyle yazar:
  `journalctl -b -t pardusm-kabuk`. Oturumun stderr'i: `$XDG_RUNTIME_DIR/pardusm-kabuk.log`.
  Durum satırları `PARDUSM-SHELL ready:`, `PARDUSM-LOCK ready:|locked|unlocked|wrong password`,
  `PARDUSM-PANEL ready:`, `PARDUSM-NAV ready:|home:`, `PARDUSM-SHELL layout:`, `PARDUSM-NOTIFY`, `PARDUSM-RECENTS`.
- **QEMU'da GTK4:** 3B hızlandırma yok; GL çizici llvmpipe'a düşüp ilk kareyi dakikalarca
  çizemiyor. `pardusm-cihaz-qemu` oturumda `GSK_RENDERER=cairo` ayarlar (yalnızca QEMU).
- **Phosh kilit ölçütü:** `ScreenSaver.GetActive` ve `LockedHint` Phosh kilidini göstermez;
  ölçüt ekran görüntüsü (aydınlık, sabit, kilit ekranlarından farklı) + `wlrctl`.
- **Kabuk oturumu:** `pardusm-kabuk.service` Phosh ile çakışır (biri başlayınca öteki durur);
  varsayılan kapalı. Telefonda ızgaradaki "Pardus Mobil kabuğu" / "Phosh'a dön" girdileri
  geçiş yapar (polkit kuralı yalnızca bu iki servise izin verir).
- **Halium yolu kapsam dışı (karar `H1.04`, 2026-12-15):** Proje sahibi yalnızca ana hat (mainline)
  Linux yolunu seçti. Eski `halium-miatoll` iskeleti `ANA-PLAN.md` `A3.10` ile temizlenecek;
  ön çalışma arşivi `docs/KADEME4-HALIUM.md` ve `ANA-PLAN.md` `H` bölümünde.

## 5. Şu an (2026-12-15 akşamı) süren işler

| Ne | Çalışma | Bakılacak |
|---|---|---|
| Kabuk 0.4.0 QEMU sınaması | İmaj 49605173048: **kilit (yanlış PIN açmaz, doğru açar), ana ekran (25 uygulama), dokunarak uygulama açma GEÇTİ**; durum çubuğu hazır; **gezinme fırlatması karar üretmedi** | gezinmeye basma/bırakma günlüğü eklendi (GL3.04): yeni QEMU çalışmasında `PARDUSM-GEZINME bırakıldı` satırına bak |
| Kendi sdm845 çekirdeğimiz | Çekirdek 49606637932: **derlendi** (6.12.117-pardusm-sdm845, OnePlus 6 aygıt ağacı var) | telefonda deneme (proje sahibi); imaja seçilebilir çekirdek olarak ekleme (A2.12) |
| Kabuk 0.5.0 + akıllı tahta + gezinme tanısı | İmaj 49611241143: **kilit, ana ekran (25 uyg.), uygulama açma, `loginctl` yeniden kilit GEÇTİ**; 2 kök neden bulundu: (1) `gezinme` `basıldı` geldi ama `phoc` 22 px şeritten çıkınca `wl_pointer.leave` yolladığından `bırakıldı` gelmedi (`GL3.04`); (2) `qemu-tahta.sh`'de `/usr/share/phosh/phoc.ini` `Virtual-1`'i `720x1440` `scale=2`'ye zorladı | Her iki hata düzeltildi (`gezinme.cpp` `QTouchEvent`+`leaveEvent`, `qemu-tahta.sh` `/etc/phosh/phoc.ini` `1920x1080` `scale=1`); İmaj 49621122884 doğrulanıyor |
| x86_64 (amd64) altyapısı: `qemu-amd64` + `amd64-uefi` | Çoklu mimari depo (`arm64 amd64`), `pardusm-cihaz-qemu-amd64`, `pardusm-cihaz-amd64-uefi`, `build.sh` GPT+`systemd-boot` (512 MB ESP), `growpart` genişletme, `qemu-uefi-test.sh` (OVMF) ve `imaj.yml` x86_64 akışı eklendi | `Denetim` ve `imaj.yml` (`cihaz=qemu-amd64` ve `cihaz=amd64-uefi`) çalıştırılıp doğrulanacak |

Derlemeler (Denetim) yeşil: kabuk 0.4.0 ve 0.5.0 Debian 13'te -Werror + clang-tidy temiz,
Pardus 25 arm64 paketi internetsiz derleniyor (Denetim 49605172698, 49606884745).

## 6. Sıradaki işler (öncelik sırasıyla)

1. **Kabuk QEMU:** 49605173048 kilit, ana ekran ve uygulama açmayı doğruladı; gezinme fırlatması
   kaldı (GL3.04). Yeni QEMU çalışması başlat (0.5.0 + tanı günlüğü); kabuk adımı kaldıysa günlükteki
   `(tanı)` dökümünden nedeni bul, düzelt. Sonra 0.5.0 için yeni QEMU çalışması (tahta dahil).
   Hepsi geçince `KABUK-TASARIM.md` G0-G2 ve `ANA-PLAN.md` K1 maddelerini `[x]` yap.
2. **Çekirdek:** 49606637932 derlendi. Sıradaki: imajda seçilebilir çekirdek (`PARDUSM_CEKIRDEK`), paketi
   seçilebilir yapma (A2.12). Telefonda deneme proje sahibinde.
3. **M1, OnePlus 6'da ilk açılış (kritik yol):** proje sahibi cihazda dener; `CIHAZLAR.md`
   test süreci izlenir; bulgular çizelgeye.
4. **Kabuk G1:** bildirim sunucusu (K2.01), hızlı ayarlar (K2.02-K2.03), gelen arama ekranı
   (K2.04), boşta karartma (K2.07). Her biri ayrı süreç ya da mevcut sürece modül; QEMU testi
   eklenerek.
5. **Son uygulamalar ekranı (K3.01)** screencopy ile.
6. **Cihaz tanımı biçimi (CK1.03-CK1.04):** `cihaz.yaml` + üretici.
7. **İmaj tabanlı sistem (`S1.03` kararı sonrası) ve `pardusm-kur` (`E15.01`).**
8. **Çoklu ana hat (mainline) genişleme:** eski Halium iskeletini temizle (`A3.10`), çoklu SoC
   çekirdek matrisini kur (`A3.02`), `U-Boot`/`lk2nd` (`A3.03`) ve `libcamera` SoftISP (`A3.04`)
   çalışmalarına geç; 2. ana hat aile (`sm7225`/`qcm6490` veya `sm8250`).

## 7. Proje sahibinin karar bekleyen konuları

`ANA-PLAN.md` sonundaki "Bekleyen kararlar" (`(K)` maddeleri; `H1.04` 2026-12-15'te ana hat
lehine kapandı): `Y1.01` ad/marka, `S1.03` imaj/güncelleme aracı, `S2.09` depo yayın yeri,
`T1.11` akıllı tahta/ETAP işbirliği, `U1.11` kamera uygulaması, `E11.04` kabuk eklenti politikası
ve gerçek cihaza yazma zamanları.
