#include "katman.h"

#include <LayerShellQt/Window>
#include <QGuiApplication>
#include <QMargins>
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
    if (!kayit) {
        wl_display_disconnect(ekran);
        return false;
    }
    wl_registry_add_listener(kayit, &DINLEYICI, &var);
    wl_display_roundtrip(ekran);
    wl_registry_destroy(kayit);
    wl_display_disconnect(ekran);
    return var;
}

bool kur(QWidget *pencere, Yuzey yuzey)
{
    if (!QGuiApplication::platformName().startsWith(QLatin1String("wayland")) || !destekleniyor())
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
        // 0: durum ve gezinme çubuğunun ayırdığı alanların arasında kalır; LayerTop'a
        // çıkıldığında çubukları örtmez ve pencere boyutu değişmez
        k->setExclusiveZone(0);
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
    case Yuzey::Bildirim:
        k->setScope(QStringLiteral("pardusm-bildirim"));
        k->setLayer(W::LayerOverlay);
        k->setAnchors(W::Anchors(W::AnchorTop | W::AnchorLeft | W::AnchorRight));
        k->setMargins(QMargins(12, 38, 12, 0));
        k->setExclusiveZone(0);
        k->setKeyboardInteractivity(W::KeyboardInteractivityNone);
        break;
    case Yuzey::Cekmece:
        k->setScope(QStringLiteral("pardusm-cekmece"));
        k->setLayer(W::LayerOverlay);
        k->setAnchors(hepsi);
        k->setExclusiveZone(0);
        k->setKeyboardInteractivity(W::KeyboardInteractivityOnDemand);
        break;
    case Yuzey::Son:
        k->setScope(QStringLiteral("pardusm-son"));
        k->setLayer(W::LayerOverlay);
        k->setAnchors(hepsi);
        k->setExclusiveZone(0);
        k->setKeyboardInteractivity(W::KeyboardInteractivityOnDemand);
        break;
    }
    return true;
}

void one_al(QWidget *pencere, bool ustte)
{
    if (!pencere || !pencere->windowHandle())
        return;
    auto *k = LayerShellQt::Window::get(pencere->windowHandle());
    if (!k)
        return;
    using W = LayerShellQt::Window;
    const W::Layer hedef = ustte ? W::LayerTop : W::LayerBottom;
    if (k->layer() == hedef)
        return;
    // phoc canlı set_layer değişimini her zaman yeniden çizime yansıtmadığından yüzeyi
    // yeni katmanla yeniden eşlemek bütün compositor'lerde deterministik sonuç verir
    const bool gorunur = pencere->isVisible();
    if (gorunur)
        pencere->hide();
    k->setLayer(hedef);
    if (gorunur)
        pencere->show();
}

}  // namespace katman
