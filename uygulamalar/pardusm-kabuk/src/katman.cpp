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
    const W::Anchors hepsi(W::AnchorTop | W::AnchorBottom | W::AnchorLeft | W::AnchorRight);
    switch (yuzey) {
    case Yuzey::AnaEkran:
        k->setScope(QStringLiteral("pardusm-ana-ekran"));
        k->setLayer(W::LayerBottom);
        k->setAnchors(hepsi);
        // -1: yarı saydam durum çubuğunun altına da uzanır, zemin orada da görünür
        k->setExclusiveZone(-1);
        k->setKeyboardInteractivity(W::KeyboardInteractivityOnDemand);
        break;
    case Yuzey::Gezinme:
        k->setScope(QStringLiteral("pardusm-gezinme"));
        k->setLayer(W::LayerTop);
        k->setAnchors(W::Anchors(W::AnchorBottom | W::AnchorLeft | W::AnchorRight));
        k->setExclusiveZone(pencere->height());
        k->setKeyboardInteractivity(W::KeyboardInteractivityNone);
        break;
    case Yuzey::Panel:
        k->setScope(QStringLiteral("pardusm-panel"));
        k->setLayer(W::LayerTop);
        k->setAnchors(W::Anchors(W::AnchorTop | W::AnchorLeft | W::AnchorRight));
        k->setExclusiveZone(pencere->height());
        k->setKeyboardInteractivity(W::KeyboardInteractivityNone);
        break;
    case Yuzey::Kilit:
        k->setScope(QStringLiteral("pardusm-kilit"));
        k->setLayer(W::LayerOverlay);
        k->setAnchors(hepsi);
        k->setExclusiveZone(-1);
        k->setKeyboardInteractivity(W::KeyboardInteractivityExclusive);
        break;
    }
    return true;
}

}  // namespace katman
