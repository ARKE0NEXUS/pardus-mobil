# Pardus Mobil Hoş Geldin

İlk girişte bir kez açılan tanıtım ve ilk ayarlar uygulaması (Rust + GTK4 +
libadwaita; 0.2'ye kadar Python'du). 360 px genişliğe uyar.

| Sayfa | İçerik |
|---|---|
| Hoş geldin | Sürüm (`pardusm-temel`) |
| Bağlantı | Wi-Fi ve Mobil Ağ ayarları |
| Görünüm | Koyu tema, büyük yazı (`org.gnome.desktop.interface`) |
| Güvenlik | Rakamlı PIN (Pardus Mobil Merkezi) ya da parola (GNOME Ayarlar). Varsayılan parola değişmeden ileri geçilemez |
| Disk Şifrelemesi | Yalnızca kök dosya sistemi LUKS üzerindeyse (`docs/SIFRELEME.md`). Birim anahtarı durumu (`/var/lib/pardusm/disk-anahtari-yenilendi`) ve Pardus Mobil Merkezi'ni açan düğme; isteğe bağlı |
| Hazırsınız | — |

```
pardusm-hosgeldin                Her zaman açılır
pardusm-hosgeldin --ilk-acilis   Görülmediyse açılır (autostart); görüldü ama parola
                                 hâlâ varsayılansa parola sayfasında açılır
pardusm-hosgeldin --parola       Parola sayfasında açılır
```

Varsayılan parola durumu `/run/pardusm/varsayilan-parola` işaretinden okunur
(pardusm-ayarlar → `pardusm-parola-denetle`). Görüldü işareti:
`~/.config/pardusm/hosgeldin-goruldu`.

## Derleme

```sh
sudo apt install cargo libgtk-4-dev libadwaita-1-dev
cargo build --release && cargo test
# arm64 paketi (Pardus 25 chroot'u, internetsiz):
sudo ./scripts/uygulama-chroot-derle.sh cikti/ pardusm-hosgeldin
```
