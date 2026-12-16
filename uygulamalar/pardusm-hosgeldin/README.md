# Pardus Mobile Welcome

First-boot onboarding and security setup wizard (`Rust + GTK4 + libadwaita`,
360 px mobile responsive, GNU `.po` Turkish localization).

| Step | Purpose |
|---|---|
| Welcome | Installed `pardusm-temel` version |
| Connectivity | Wi-Fi & Cellular Settings links |
| Appearance | Dark theme & 125% text scale (`org.gnome.desktop.interface`) |
| Security | Numeric PIN (`pardusm-merkez`) or password; blocks continuing while default password active |
| Disk Encryption | Shown on LUKS-encrypted roots (`docs/SIFRELEME.md`) to remind volume key rotation |
| Finish | Marks wizard seen (`~/.config/pardusm/hosgeldin-goruldu`) |

```sh
pardusm-hosgeldin               # Always opens on step 0
pardusm-hosgeldin --first-boot  # Autostart: opens once, or jumps to security until default password changed
pardusm-hosgeldin --password    # Opens directly on the security step
```

Legacy Turkish CLI aliases (`--ilk-acilis`, `--parola`) remain supported.

## Building

```sh
sudo apt install cargo libgtk-4-dev libadwaita-1-dev
cargo build --release && cargo test
# Offline arm64 Debian package build:
sudo ./scripts/build-apps-chroot.sh out/ pardusm-hosgeldin
```
