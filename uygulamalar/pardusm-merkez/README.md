# Pardus Mobile Center

Phone-first control, security, emergency card, and hardware diagnostics hub
(`Rust + GTK4 + libadwaita`, adaptive down to 360 px width, GNU `.po` i18n).

| Page | Purpose |
|---|---|
| `System` | OS/device/kernel/RAM/storage + lock-screen Emergency & Medical Card editor |
| `Security` | Security posture check (`SY5.18`), firewall & auto-update switches, default-password banner, 6-12 digit PIN updater, LUKS key rotation & passphrase rotation |
| `Updates` | Last automatic security update check, pending APT packages, GNOME Software shortcut |
| `Connection` | USB gadget IP (`172.16.42.1`) and SSH status |
| `Diagnostics` | Hardware & security report from `pardusm-tani` |

## Architecture

- `src/main.rs`: Application entry point and responsive bottom `ViewSwitcherBar`
- `src/i18n.rs`: Compile-time embedded `po/tr.po` gettext loader (`LC_ALL`/`LANG` locale detection)
- `src/system.rs`: GTK-free system probes, posture evaluation, emergency card storage, PIN/LUKS validation, `pkexec` helper wrapper + unit tests
- `src/pages/`: Clean single-page UI modules (`system_page`, `security_page`, `updates_page`, `connectivity_page`, `diagnostics_page`)
- `veri/pardusm-merkez-yardimci`: Privileged PolicyKit helper script (`tr.org.pardus.mobil.merkez.yonet`)

## Building

```sh
sudo apt install cargo libgtk-4-dev libadwaita-1-dev
cargo build --release && cargo test
```

Offline Debian/Pardus 25 arm64 build:

```sh
sudo ./scripts/build-apps-chroot.sh out/ pardusm-merkez
```
