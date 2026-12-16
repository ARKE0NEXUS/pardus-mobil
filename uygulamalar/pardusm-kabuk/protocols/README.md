# Wayland Protocols

Protocol definitions not packaged in Debian/Pardus 25 (client C stubs are
generated at build time using `wayland-scanner`).

| File | Source | License |
|---|---|---|
| `wlr-foreign-toplevel-management-unstable-v1.xml` | [wlr-protocols](https://gitlab.freedesktop.org/wlroots/wlr-protocols/-/blob/master/unstable/wlr-foreign-toplevel-management-unstable-v1.xml) (2026-12-15, sha256 `a5a03078…e6de15`) | Permission notice at top of XML (HPND-style) |

The navigation bar, home screen, and recent apps view use this protocol to
track open windows, minimize them, bring them to the foreground, and close them.
`phoc` exposes this protocol; our own future compositor will expose it as well.
