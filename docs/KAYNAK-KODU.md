# Kaynak koduna erişim (GPL uyumu)

Pardus Mobil imajları ve deposu GPL ve benzeri lisanslı ikili paketler içerir.
Bu lisanslar, ikiliyi dağıtan herkesin karşılık gelen kaynak koduna da erişim
sağlamasını ister. Pardus Mobil bunu üç katmanda karşılar.

## 1. Pardus Mobil'in kendi paketleri

`pardusm-*` paketlerinin kaynağı bu depodur (`paketler/`). Paketler betik ve
yapılandırma dosyalarından oluşur; ikili içermez. Her paket
`/usr/share/doc/<paket>/copyright` (GPL-3.0-or-later) ve `changelog.gz`
taşır. Bunları `scripts/paket-derle.sh` üretir, `tests/paket-test.sh` denetler.

## 2. Dış depolardan alınan paketler

`config/dis-paketler*.conf` içindeki paketler (ör. Mobian'ın
`linux-image-6.12-sdm845` çekirdeği) `scripts/dis-paket-al.sh` ile alınır.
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
imajın `kaynak-paketler.txt` dosyasında yazılıdır.

Kaynak indirmeyi geçici olarak kapatmak için (yalnızca yerel deneme):
`PARDUSM_KAYNAK_AL=0 ./scripts/dis-paket-al.sh`. Böyle bir depo dağıtılmamalıdır.

## 3. Pardus / Debian paketleri

İmajdaki diğer bütün paketler Pardus 25 (`yirmibes`) deposundan değiştirilmeden
alınır. Kaynakları aynı depoda `deb-src` olarak yayımlanır:

```sh
echo "deb-src https://depo.pardus.org.tr/pardus yirmibes main contrib non-free non-free-firmware" \
  | sudo tee /etc/apt/sources.list.d/pardus-kaynak.list
sudo apt update && apt-get source <paket>
```

Her imajın çıktı dizininde `kaynak-paketler.txt` bulunur: imaja giren her
kaynak paketin adı ve tam sürümü. Pardus deposu eski sürümleri kaldırırsa
`https://snapshot.debian.org` üzerinden aynı sürüm bulunabilir. Bir imajı
herkese açık dağıtırken, o imajdaki kaynak paketleri en az üç yıl erişilebilir
tutmak dağıtıcının sorumluluğundadır (GPL-2.0 madde 3, GPL-3.0 madde 6).

## Yazılı teklif

Bir Pardus Mobil imajını bu depodaki kaynağa erişim olmadan aldıysanız,
imajdaki herhangi bir GPL lisanslı bileşenin kaynağını proje deposunda bir
konu (issue) açarak isteyebilirsiniz:
`https://github.com/ARKE0NEXUS/pardus-mobil/issues`.
