# pardusm-kabuk

The experimental native mobile shell for Pardus Mobile, built as six cooperating Wayland layer-shell client processes separated cleanly from the compositor (`phoc` today, our own compositor next):

- **Home screen** (`pardusm-kabuk`): clock, date, locale-aware app search, adaptive squircle grid, spring launch overlay
- **Navigation bar** (`pardusm-kabuk --nav`): bottom-edge touch/pointer gestures (home, recents, app switch)
- **Status bar** (`pardusm-kabuk --panel`): time, notification/DND badge, NetworkManager link, UPower battery
- **Lock screen** (`pardusm-kabuk --lock`): PAM authentication with persistent lockout backoff, hardware power key, Emergency (112) & Medical Card
- **Notifications & Quick Settings** (`pardusm-kabuk --notifications`): `org.freedesktop.Notifications` server, banners, pull-down quick toggles, perceptual brightness & PipeWire volume
- **Recent apps** (`pardusm-kabuk --recents`): task switcher cards with pinning and swipe-up dismissal

Written in **C++17 + Qt 6 Widgets + LayerShellQt** (no QML / Qt Quick) with Qt Linguist `.ts` internationalization (`translations/pardusm_kabuk_tr.ts`). Architecture reference: [`docs/KABUK-TASARIM.md`](../../docs/KABUK-TASARIM.md).

## Architecture & Directory Layout

- `src/common/`: Cross-cutting infrastructure (D-Bus contract tokens, theme palette & stylesheets, syslog logger, QPainter SVG/squircle helpers, lightweight `.ts` XML translator)
- `src/core/`: Pure standard C++17 logic with **zero Qt/Wayland dependencies** (`spring`, `gesture`, `text_util`, `desktop_entry`, `svg_path`, `layout_catalog`, `window_list`, `notification_store`, `recent_apps_model`, `lock_state`, `emergency_info`, `brightness`, `idle_manager`)
- `src/platform/`: Linux / Wayland / D-Bus adapters (`layer_shell`, `toplevel_tracker`, `pam_auth`, `power_key`, `system_controls`)
- `src/shell/`: Modular Qt Widgets surfaces (`AppIconButton`, `HomeScreen`, `StatusBar`, `NavBar`, `EmergencyPanel`, `LockScreen`, `NotificationPopup`, `QuickSettingsDrawer`, `NotificationManager`, `RecentAppsView`)
- `protocols/`: Wayland protocol XML specifications (`wayland-scanner` generates client stubs at build time)
- `translations/`: Qt Linguist `.ts` catalogs (`pardusm_kabuk_tr.ts`)
- `tests/`: Core unit tests (`core_tests.cpp`), headless Qt widget tests (`ui_tests.cpp`), deterministic fuzz smoke tests & libFuzzer targets (`tests/fuzz/`)

## Building

Offline Debian/Pardus 25 arm64 package build (warnings treated as errors):

```sh
sudo ./scripts/build-apps-chroot.sh out pardusm-kabuk
```

Local development (Debian 13 / Pardus 25 dependencies: `g++ cmake qt6-base-dev qt6-wayland-dev liblayershellqtinterface-dev libwayland-dev libpam0g-dev`):

```sh
cmake -S . -B build -DCMAKE_COMPILE_WARNING_AS_ERROR=ON && cmake --build build
ctest --test-dir build --output-on-failure
```

Core-only build (pure C++17 + ASan/UBSan, no Qt required):

```sh
cmake -S . -B build-core -DSHELL_CORE_ONLY=ON -DSHELL_SANITIZER=ON
cmake --build build-core
ctest --test-dir build-core --output-on-failure
```

## Running on Device

- Switch to Pardus Mobile shell: `sudo systemctl start pardusm-kabuk.service`
- Return to Phosh: `sudo systemctl start phosh.service`
- On a regular desktop compositor without `wlr-layer-shell`, launches as a fullscreen window.
