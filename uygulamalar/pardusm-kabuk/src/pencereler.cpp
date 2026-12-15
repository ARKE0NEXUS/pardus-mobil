#include "pencereler.h"

#include "gunluk.h"

#include "wlr-foreign-toplevel-management-unstable-v1-client-protocol.h"

#include <QSocketNotifier>

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <wayland-client.h>

namespace {

void pencere_cikti(void *, zwlr_foreign_toplevel_handle_v1 *, wl_output *) {}
void pencere_ebeveyn(void *, zwlr_foreign_toplevel_handle_v1 *, zwlr_foreign_toplevel_handle_v1 *) {}

}  // namespace

// Geri çağrı tabloları: alan sırası protokoldeki olay sırasıdır
static const wl_registry_listener KAYIT = {&Pencereler::kuresel, &Pencereler::kuresel_gitti};

static const zwlr_foreign_toplevel_manager_v1_listener YONETICI = {&Pencereler::yeni_pencere,
                                                                   &Pencereler::yonetici_bitti};

static const zwlr_foreign_toplevel_handle_v1_listener TUTAMAC = {
    &Pencereler::baslik,  &Pencereler::uygulama, &pencere_cikti,      &pencere_cikti,
    &Pencereler::durum,   &Pencereler::tamam,    &Pencereler::kapandi, &pencere_ebeveyn,
};

Pencereler::Pencereler(QObject *ebeveyn) : QObject(ebeveyn)
{
    ekran_ = wl_display_connect(nullptr);
    if (!ekran_) {
        gunluk(QStringLiteral("PARDUSM-PENCERELER uyarı: Wayland ekranına bağlanılamadı"));
        return;
    }
    kayit_ = wl_display_get_registry(ekran_);
    wl_registry_add_listener(kayit_, &KAYIT, this);
    wl_display_roundtrip(ekran_);  // küreseller
    wl_display_roundtrip(ekran_);  // açık pencerelerin ilk bilgileri
    bildirici_ = new QSocketNotifier(wl_display_get_fd(ekran_), QSocketNotifier::Read, this);
    connect(bildirici_, &QSocketNotifier::activated, this, &Pencereler::oku);
}

Pencereler::~Pencereler()
{
    if (!ekran_)
        return;
    for (auto &[nesne, t] : tutamaclar_)
        zwlr_foreign_toplevel_handle_v1_destroy(nesne);
    tutamaclar_.clear();
    if (yonetici_) {
        zwlr_foreign_toplevel_manager_v1_stop(yonetici_);
        zwlr_foreign_toplevel_manager_v1_destroy(yonetici_);
    }
    if (koltuk_)
        wl_seat_destroy(koltuk_);
    if (kayit_)
        wl_registry_destroy(kayit_);
    wl_display_flush(ekran_);
    wl_display_disconnect(ekran_);
}

void Pencereler::oku()
{
    if (!ekran_)
        return;
    while (wl_display_prepare_read(ekran_) != 0) {
        if (wl_display_dispatch_pending(ekran_) == -1) {
            gunluk(QStringLiteral("PARDUSM-PENCERELER uyarı: Wayland bağlantısı koptu"));
            bildirici_->setEnabled(false);
            for (auto &[nesne, t] : tutamaclar_) {
                liste_.kaldir(t.kimlik);
                zwlr_foreign_toplevel_handle_v1_destroy(nesne);
            }
            tutamaclar_.clear();
            yonetici_ = nullptr;
            Q_EMIT degisti();
            return;
        }
    }
    if (wl_display_flush(ekran_) == -1 && errno != EAGAIN) {
        wl_display_cancel_read(ekran_);
        gunluk(QStringLiteral("PARDUSM-PENCERELER uyarı: Wayland yazma hatası"));
        bildirici_->setEnabled(false);
        for (auto &[nesne, t] : tutamaclar_) {
            liste_.kaldir(t.kimlik);
            zwlr_foreign_toplevel_handle_v1_destroy(nesne);
        }
        tutamaclar_.clear();
        yonetici_ = nullptr;
        Q_EMIT degisti();
        return;
    }
    if (wl_display_read_events(ekran_) == -1 || wl_display_dispatch_pending(ekran_) == -1) {
        gunluk(QStringLiteral("PARDUSM-PENCERELER uyarı: Wayland bağlantısı koptu"));
        bildirici_->setEnabled(false);
        for (auto &[nesne, t] : tutamaclar_) {
            liste_.kaldir(t.kimlik);
            zwlr_foreign_toplevel_handle_v1_destroy(nesne);
        }
        tutamaclar_.clear();
        yonetici_ = nullptr;
        Q_EMIT degisti();
    }
}

void Pencereler::gonder()
{
    if (!ekran_)
        return;
    if (wl_display_flush(ekran_) == -1 && errno != EAGAIN)
        gunluk(QStringLiteral("PARDUSM-PENCERELER uyarı: Wayland flush başarısız"));
    wl_display_dispatch_pending(ekran_);
}

Pencereler::Tutamac *Pencereler::tutamac(std::uint32_t kimlik)
{
    for (auto &[nesne, t] : tutamaclar_)
        if (t.kimlik == kimlik)
            return &t;
    return nullptr;
}

int Pencereler::kucult_hepsi()
{
    int n = 0;
    for (auto &[nesne, t] : tutamaclar_)
        if (!t.kucuk) {
            zwlr_foreign_toplevel_handle_v1_set_minimized(nesne);
            ++n;
        }
    if (n)
        gonder();
    return n;
}

void Pencereler::one_getir(std::uint32_t kimlik)
{
    Tutamac *t = tutamac(kimlik);
    if (!t)
        return;
    if (t->kucuk)
        zwlr_foreign_toplevel_handle_v1_unset_minimized(t->nesne);
    if (koltuk_)
        zwlr_foreign_toplevel_handle_v1_activate(t->nesne, koltuk_);
    gonder();
}

void Pencereler::kapat(std::uint32_t kimlik)
{
    if (Tutamac *t = tutamac(kimlik)) {
        zwlr_foreign_toplevel_handle_v1_close(t->nesne);
        gonder();
    }
}

void Pencereler::kuresel(void *veri, wl_registry *kayit, uint32_t ad, const char *arayuz, uint32_t surum)
{
    auto *self = static_cast<Pencereler *>(veri);
    if (std::strcmp(arayuz, zwlr_foreign_toplevel_manager_v1_interface.name) == 0 && !self->yonetici_) {
        self->yonetici_ = static_cast<zwlr_foreign_toplevel_manager_v1 *>(
            wl_registry_bind(kayit, ad, &zwlr_foreign_toplevel_manager_v1_interface, std::min(surum, 3u)));
        zwlr_foreign_toplevel_manager_v1_add_listener(self->yonetici_, &YONETICI, self);
    } else if (std::strcmp(arayuz, wl_seat_interface.name) == 0 && !self->koltuk_) {
        self->koltuk_ = static_cast<wl_seat *>(wl_registry_bind(kayit, ad, &wl_seat_interface, 1));
    }
}

void Pencereler::kuresel_gitti(void *, wl_registry *, uint32_t) {}

void Pencereler::yeni_pencere(void *veri, zwlr_foreign_toplevel_manager_v1 *, zwlr_foreign_toplevel_handle_v1 *h)
{
    auto *self = static_cast<Pencereler *>(veri);
    Tutamac t;
    t.nesne = h;
    t.kimlik = self->sonraki_kimlik_++;
    self->tutamaclar_[h] = t;
    self->liste_.ekle(t.kimlik);
    zwlr_foreign_toplevel_handle_v1_add_listener(h, &TUTAMAC, self);
}

void Pencereler::yonetici_bitti(void *veri, zwlr_foreign_toplevel_manager_v1 *)
{
    auto *self = static_cast<Pencereler *>(veri);
    for (auto &[nesne, t] : self->tutamaclar_) {
        self->liste_.kaldir(t.kimlik);
        zwlr_foreign_toplevel_handle_v1_destroy(nesne);
    }
    self->tutamaclar_.clear();
    zwlr_foreign_toplevel_manager_v1_destroy(self->yonetici_);
    self->yonetici_ = nullptr;
    Q_EMIT self->degisti();
}

void Pencereler::baslik(void *veri, zwlr_foreign_toplevel_handle_v1 *h, const char *b)
{
    auto *self = static_cast<Pencereler *>(veri);
    const auto i = self->tutamaclar_.find(h);
    if (i != self->tutamaclar_.end())
        i->second.baslik = b ? b : "";
}

void Pencereler::uygulama(void *veri, zwlr_foreign_toplevel_handle_v1 *h, const char *u)
{
    auto *self = static_cast<Pencereler *>(veri);
    const auto i = self->tutamaclar_.find(h);
    if (i != self->tutamaclar_.end())
        i->second.uygulama = u ? u : "";
}

void Pencereler::durum(void *veri, zwlr_foreign_toplevel_handle_v1 *h, wl_array *d)
{
    auto *self = static_cast<Pencereler *>(veri);
    const auto i = self->tutamaclar_.find(h);
    if (i == self->tutamaclar_.end())
        return;
    Tutamac &t = i->second;
    t.etkin = t.kucuk = false;
    const auto *s = static_cast<const uint32_t *>(d->data);
    for (std::size_t k = 0; k < d->size / sizeof(uint32_t); ++k) {
        if (s[k] == ZWLR_FOREIGN_TOPLEVEL_HANDLE_V1_STATE_ACTIVATED)
            t.etkin = true;
        else if (s[k] == ZWLR_FOREIGN_TOPLEVEL_HANDLE_V1_STATE_MINIMIZED)
            t.kucuk = true;
    }
}

void Pencereler::tamam(void *veri, zwlr_foreign_toplevel_handle_v1 *h)
{
    auto *self = static_cast<Pencereler *>(veri);
    const auto i = self->tutamaclar_.find(h);
    if (i == self->tutamaclar_.end())
        return;
    const Tutamac &t = i->second;
    self->liste_.guncelle(t.kimlik, t.uygulama, t.baslik, t.etkin, t.kucuk);
    Q_EMIT self->degisti();
}

void Pencereler::kapandi(void *veri, zwlr_foreign_toplevel_handle_v1 *h)
{
    auto *self = static_cast<Pencereler *>(veri);
    const auto i = self->tutamaclar_.find(h);
    if (i != self->tutamaclar_.end()) {
        self->liste_.kaldir(i->second.kimlik);
        self->tutamaclar_.erase(i);
    }
    zwlr_foreign_toplevel_handle_v1_destroy(h);
    Q_EMIT self->degisti();
}
