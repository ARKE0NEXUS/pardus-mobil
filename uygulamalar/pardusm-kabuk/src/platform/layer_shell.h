// Wayland wlr-layer-shell integration (via layer-shell-qt) for shell surfaces.
#pragma once

class QWidget;

namespace shell::layer {

enum class SurfaceRole {
    // Full-screen "bottom" layer: normal apps open above; keyboard on demand when search focused.
    Home,
    // Bottom edge "top" layer reserving exclusive zone for gesture navigation.
    Navigation,
    // Top edge "top" layer reserving exclusive zone for the status bar.
    Panel,
    // "Overlay" layer above everything including exclusive zones, gripping exclusive keyboard focus.
    Lock,
    // Floating popup card directly below the status bar without reserving space.
    Notification,
    // Full-screen overlay drawer taking keyboard input when shown.
    Drawer,
    // Full-screen overlay task switcher taking keyboard input when shown.
    Recents,
};

// Queries a transient Wayland display registry to check for zwlr_layer_shell_v1.
bool is_supported();

// Configures `window` as a layer surface prior to show(). Returns false if unavailable (e.g. GNOME desktop).
bool setup(QWidget *window, SurfaceRole role);

// Moves Home surface between LayerTop and LayerBottom for compositors (e.g. phoc) that do not hide minimized windows.
void set_above_windows(QWidget *window, bool above);

}  // namespace shell::layer
