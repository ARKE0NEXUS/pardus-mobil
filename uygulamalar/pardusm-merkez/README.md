# Pardus Mobil Merkezi

Pardus Mobil'e özgü durum ve ayarlar için telefon öncelikli uygulama
(Rust + GTK4 + libadwaita). 360 px genişliğe uyar.

| Sayfa | İçerik |
|---|---|
| Sistem | Sürüm, cihaz modeli, çekirdek, bellek, depolama |
| Güncelleme | Son otomatik güvenlik güncellemesi, bekleyen güncelleme sayısı, GNOME Yazılım kısayolu |
| Güvenlik | Güvenlik duvarı ve otomatik güvenlik güncellemeleri (anahtarlar), varsayılan parola uyarısı, rakamlı kilit ekranı PIN'i (6-12 rakam, pkexec + chpasswd); şifreli imajlarda disk birim anahtarını yenileme (`cryptsetup reencrypt`) ve disk parolasını değiştirme |
| Bağlantı | USB ağı durumu ve SSH bilgisi |
| Tanı | `pardusm-tani` raporu |

Yetki gerektiren işlemleri yalnızca sabit bir işlem listesi kabul eden
`/usr/libexec/pardusm-merkez-yardimci` yapar. `pkexec` ve polkit kuralı
(`tr.org.pardus.mobil.merkez.yonet`, `auth_admin_keep`) ile çağrılır.

## Derleme

```sh
sudo apt install cargo libgtk-4-dev libadwaita-1-dev
cargo build --release && cargo test
```

Crate sürümleri (gtk4 0.9, libadwaita 0.7) Debian 13 / Pardus 25 deposundaki
`librust-gtk4-dev` ve `librust-libadwaita-dev` ile uyumludur. arm64 paketi bu
sayede derleme chroot'unda internetsiz (crates.io'ya çıkmadan) derlenir:

```sh
sudo ./scripts/uygulama-chroot-derle.sh cikti/ pardusm-merkez
```

Dağıtılan arm64 paketi bu yolla üretilir (İmaj iş akışı). Ayrıca GitHub Actions
her gönderimde crates.io sürümleriyle derler, birim testlerini ve clippy'yi çalıştırır.

## Kurulacak dosyalar

| Kaynak | Hedef |
|---|---|
| `target/release/pardusm-merkez` | `/usr/bin/pardusm-merkez` |
| `veri/pardusm-merkez-yardimci` | `/usr/libexec/pardusm-merkez-yardimci` (0755) |
| `veri/tr.org.pardus.mobil.merkez.policy` | `/usr/share/polkit-1/actions/` |
| `veri/tr.org.pardus.mobil.Merkez.desktop` | `/usr/share/applications/` |
