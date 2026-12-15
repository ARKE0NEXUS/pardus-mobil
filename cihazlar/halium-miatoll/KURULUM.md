# Xiaomi miatoll (Halium) kurulumu — TASLAK, DENENMEDİ

> **Uyarı:** Bu yol gerçek bir telefonda **henüz denenmedi**. Adımlar Droidian'ın
> Halium initramfs kaynağından (`initramfs-tools-halium`, droidian dalı) ve
> paket içeriklerinden çıkarıldı (`docs/KADEME4-HALIUM.md`). Telefondaki bütün
> veriler silinir. Denemeden önce Droidian'ın miatoll cihaz sayfasındaki
> Android/vendor yazılım sürümü koşulunu denetleyin.

Kapsanan modeller: Redmi Note 9S, Redmi Note 9 Pro (küresel), Poco M2 Pro
(ortak kod adı `miatoll`).

## Derleme

GitHub Actions → İmaj → `cihaz=halium-miatoll`. İş akışı önce Droidian
paketlerini imza ve SHA256 doğrulamasıyla depoya alır
(`scripts/dis-paket-al.sh config/halium/miatoll.conf`), sonra
`build.sh halium-miatoll` çalışır. Çıktı (`pardusm-halium-miatoll-imajlar.tar.zst`):

| Dosya | Nereye |
|---|---|
| `pardusm-halium-miatoll-boot.img` | `boot` bölümü |
| `pardusm-halium-miatoll-dtbo.img` | `dtbo` bölümü |
| `pardusm-halium-miatoll-vbmeta.img` | `vbmeta` bölümü |
| `pardusm-halium-miatoll-rootfs.img` | userdata bölümünün köküne **`rootfs.img`** adıyla |

boot/dtbo/vbmeta imajları Droidian'ın `linux-bootimage-xiaomi-miatoll`
paketinden değiştirilmeden alınır.

## Kurulum (taslak)

1. Önyükleyici kilidini açın (Xiaomi: Mi Unlock aracı ve hesap bekleme süresi).
2. Telefonu fastboot kipinde bağlayın, imajları yazın:
   ```sh
   fastboot flash boot   pardusm-halium-miatoll-boot.img
   fastboot flash dtbo   pardusm-halium-miatoll-dtbo.img
   fastboot flash vbmeta pardusm-halium-miatoll-vbmeta.img
   ```
3. Kök dosya sistemini userdata'ya koyun. Halium initramfs'i userdata'nın
   kökünde `rootfs.img` arar ("halium" düzeni). Bir kurtarma (recovery)
   ortamında userdata'yı biçimlendirip `adb push pardusm-halium-miatoll-rootfs.img
   /data/rootfs.img` ile kopyalayın.
4. Yeniden başlatın. İlk açılış uzun sürebilir.

## Bilinen açık sorular

- `initramfs-tools-halium` paket kapanışında yok; initramfs'in Droidian'ın
  `boot.img`'ine derleme anında gömüldüğü varsayılıyor. Doğrulanmalı.
- Droidian'ın kendi fastboot imajları LVM düzeni kullanır (VG `droidian`,
  LV `droidian-rootfs`); Pardus Mobil ilk sürümde daha basit "halium"
  düzenini seçti.
- LUKS şifrelemesi Halium cihazlarında desteklenmiyor (`build.sh` reddeder).
