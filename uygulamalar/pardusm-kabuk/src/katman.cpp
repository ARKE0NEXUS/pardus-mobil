#include "katman.h"

#include <LayerShellQt/Window>
#include <QGuiApplication>
#include <QWidget>
#include <QWindow>

#include <cstring>
#include <wayland-client.h>

namespace katman {

namespace {

void kuresel(void *veri, wl_registry *, uint32_t, const char *arayuz, uint32_t)
{
    if (std::strcmp(arayuz, "zwlr_layer_shell_v1") == 0)
        *static_cast<bool *>(veri) = true;
}

void kuresel_gitti(void *, wl_registry *, uint32_t) {}

const wl_registry_listener DINLEYICI = {kuresel, kuresel_gitti};

}  // namespace

bool destekleniyor()
{
    wl_display *ekran = wl_display_connect(nullptr);
    if (!ekran)
        return false;
    bool var = false;
    wl_registry *kayit = wl_display_get_registry(ekran);
    wl_registry_add_listener(kayit, &DINLEYICI, &var);
    wl_display_roundtrip(ekran);
    wl_registry_destroy(kayit);
    wl_display_disconnect(ekran);
    return var;
}

bool kur(QWidget *pencere, Yuzey yuzey)
{
    if (QGuiApplication::platformName() != QLatin1String("wayland") || !destekleniyor())
        return false;
    pencere->winId();  // QWindow oluşsun (henüz gösterilmeden)
    auto *k = LayerShellQt::Window::get(pencere->windowHandle());
    if (!k)
        return false;
    using W = LayerShellQt::Window;
    if (yuzey == Yuzey::AnaEkran) {
        k->setScope(QStringLiteral("pardusm-ana-ekran"));
        k->setLayer(W::LayerBottom);
        k->setAnchors(W::Anchors(W::AnchorTop | W::AnchorBottom | W::AnchorLeft | W::AnchorRight));
        // 0: panellerin ve gezinme çubuğunun ayırdığı bölgelere girmez
        k->setExclusiveZone(0);
        k->setKeyboardInteractivity(W::KeyboardInteractivityOnDemand);
    } else {
        k->setScope(QStringLiteral("pardusm-gezinme"));
        k->setLayer(W::LayerTop);
        k->setAnchors(W::Anchors(W::AnchorBottom | W::AnchorLeft | W::AnchorRight));
        k->setExclusiveZone(pencere->height());
        k->setKeyboardInteractivity(W::KeyboardInteractivityNone);
    }
    return true;
}

}  // namespace katman
