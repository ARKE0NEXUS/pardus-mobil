# Wayland protokolleri

Pardus 25'te paketlenmemiş protokol tanımları (istemci kodu derlemede `wayland-scanner`
ile üretilir).

| Dosya | Kaynak | Lisans |
|---|---|---|
| `wlr-foreign-toplevel-management-unstable-v1.xml` | [wlr-protocols](https://gitlab.freedesktop.org/wlroots/wlr-protocols/-/blob/master/unstable/wlr-foreign-toplevel-management-unstable-v1.xml) (2026-12-15, sha256 `a5a03078…e6de15`) | dosyanın başındaki izin bildirimi (HPND türü) |

Gezinme çubuğu açık pencereleri bununla listeler, küçültür ve öne getirir. phoc bu
protokolü sunar; kendi compositor'ümüz de sunacak.
