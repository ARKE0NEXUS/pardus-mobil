#include "platform/layer_shell.h"

#include <LayerShellQt/Window>
#include <QGuiApplication>
#include <QMargins>
#include <QWidget>
#include <QWindow>

#include <cstring>
#include <wayland-client.h>

namespace shell::layer {

namespace {

void on_registry_global(void *data, wl_registry *, uint32_t, const char *interface, uint32_t)
{
    if (std::strcmp(interface, "zwlr_layer_shell_v1") == 0)
        *static_cast<bool *>(data) = true;
}

void on_registry_remove(void *, wl_registry *, uint32_t) {}

const wl_registry_listener REGISTRY_LISTENER = {on_registry_global, on_registry_remove};

}  // namespace

bool is_supported()
{
    wl_display *display = wl_display_connect(nullptr);
    if (!display)
        return false;
    bool supported = false;
    wl_registry *registry = wl_display_get_registry(display);
    if (!registry) {
        wl_display_disconnect(display);
        return false;
    }
    wl_registry_add_listener(registry, &REGISTRY_LISTENER, &supported);
    wl_display_roundtrip(display);
    wl_registry_destroy(registry);
    wl_display_disconnect(display);
    return supported;
}

bool setup(QWidget *window, SurfaceRole role)
{
    if (!QGuiApplication::platformName().startsWith(QLatin1String("wayland")) || !is_supported())
        return false;
    window->winId();
    auto *layer_win = LayerShellQt::Window::get(window->windowHandle());
    if (!layer_win)
        return false;

    using W = LayerShellQt::Window;
    const W::Anchors all_edges(W::AnchorTop | W::AnchorBottom | W::AnchorLeft | W::AnchorRight);

    switch (role) {
    case SurfaceRole::Home:
        layer_win->setScope(QStringLiteral("pardusm-home"));
        layer_win->setLayer(W::LayerBottom);
        layer_win->setAnchors(all_edges);
        layer_win->setExclusiveZone(0);
        layer_win->setKeyboardInteractivity(W::KeyboardInteractivityOnDemand);
        break;
    case SurfaceRole::Navigation:
        layer_win->setScope(QStringLiteral("pardusm-nav"));
        layer_win->setLayer(W::LayerTop);
        layer_win->setAnchors(W::Anchors(W::AnchorBottom | W::AnchorLeft | W::AnchorRight));
        layer_win->setExclusiveZone(window->height());
        layer_win->setKeyboardInteractivity(W::KeyboardInteractivityNone);
        break;
    case SurfaceRole::Panel:
        layer_win->setScope(QStringLiteral("pardusm-panel"));
        layer_win->setLayer(W::LayerTop);
        layer_win->setAnchors(W::Anchors(W::AnchorTop | W::AnchorLeft | W::AnchorRight));
        layer_win->setExclusiveZone(window->height());
        layer_win->setKeyboardInteractivity(W::KeyboardInteractivityNone);
        break;
    case SurfaceRole::Lock:
        layer_win->setScope(QStringLiteral("pardusm-lock"));
        layer_win->setLayer(W::LayerOverlay);
        layer_win->setAnchors(all_edges);
        layer_win->setExclusiveZone(-1);
        layer_win->setKeyboardInteractivity(W::KeyboardInteractivityExclusive);
        break;
    case SurfaceRole::Notification:
        layer_win->setScope(QStringLiteral("pardusm-notify"));
        layer_win->setLayer(W::LayerOverlay);
        layer_win->setAnchors(W::Anchors(W::AnchorTop | W::AnchorLeft | W::AnchorRight));
        layer_win->setMargins(QMargins(12, 38, 12, 0));
        layer_win->setExclusiveZone(0);
        layer_win->setKeyboardInteractivity(W::KeyboardInteractivityNone);
        break;
    case SurfaceRole::Drawer:
        layer_win->setScope(QStringLiteral("pardusm-drawer"));
        layer_win->setLayer(W::LayerOverlay);
        layer_win->setAnchors(all_edges);
        layer_win->setExclusiveZone(0);
        layer_win->setKeyboardInteractivity(W::KeyboardInteractivityOnDemand);
        break;
    case SurfaceRole::Recents:
        layer_win->setScope(QStringLiteral("pardusm-recents"));
        layer_win->setLayer(W::LayerOverlay);
        layer_win->setAnchors(all_edges);
        layer_win->setExclusiveZone(0);
        layer_win->setKeyboardInteractivity(W::KeyboardInteractivityOnDemand);
        break;
    }
    return true;
}

void set_above_windows(QWidget *window, bool above)
{
    if (!window || !window->windowHandle())
        return;
    auto *layer_win = LayerShellQt::Window::get(window->windowHandle());
    if (!layer_win)
        return;
    using W = LayerShellQt::Window;
    const W::Layer target = above ? W::LayerTop : W::LayerBottom;
    if (layer_win->layer() == target)
        return;
    const bool visible = window->isVisible();
    if (visible)
        window->hide();
    layer_win->setLayer(target);
    if (visible)
        window->show();
}

}  // namespace shell::layer
