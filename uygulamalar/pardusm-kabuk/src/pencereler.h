// Açık uygulama pencereleri: wlr-foreign-toplevel-management istemcisi.
// Kendi Wayland bağlantısını açar (Qt'nin iç API'lerine dokunmaz) ve Qt olay döngüsüne
// QSocketNotifier ile bağlanır. Pencereleri listeler, küçültür, öne getirir, kapatır.
#pragma once

#include "pencere_listesi.h"

#include <QObject>

#include <cstdint>
#include <map>
#include <string>

class QSocketNotifier;
struct wl_display;
struct wl_registry;
struct wl_seat;
struct zwlr_foreign_toplevel_manager_v1;
struct zwlr_foreign_toplevel_handle_v1;

class Pencereler : public QObject
{
    Q_OBJECT

public:
    explicit Pencereler(QObject *ebeveyn = nullptr);
    ~Pencereler() override;

    // Compositor pencere yönetimini sunuyor mu
    bool hazir() const { return yonetici_ != nullptr; }
    // Öne getirmek için gereken koltuk (wl_seat) var mı
    bool koltuk_var() const { return koltuk_ != nullptr; }
    const kabuk::PencereListesi &liste() const { return liste_; }

    // Görünen bütün pencereleri küçültür (ana ekrana dönüş); küçültülen sayısı
    int kucult_hepsi();
    // Pencereyi küçültülmüşse geri açar ve öne getirir
    void one_getir(std::uint32_t kimlik);
    void kapat(std::uint32_t kimlik);

Q_SIGNALS:
    void degisti();

private:
    struct Tutamac {
        zwlr_foreign_toplevel_handle_v1 *nesne = nullptr;
        std::uint32_t kimlik = 0;
        std::string uygulama, baslik;
        bool etkin = false, kucuk = false;
    };

    void oku();
    void gonder();
    Tutamac *tutamac(std::uint32_t kimlik);

public:
    // Wayland geri çağrıları (C arayüzü; dosya kapsamındaki dinleyici tabloları kullanır)
    static void kuresel(void *veri, wl_registry *, uint32_t ad, const char *arayuz, uint32_t surum);
    static void kuresel_gitti(void *, wl_registry *, uint32_t);
    static void yeni_pencere(void *veri, zwlr_foreign_toplevel_manager_v1 *, zwlr_foreign_toplevel_handle_v1 *h);
    static void yonetici_bitti(void *veri, zwlr_foreign_toplevel_manager_v1 *);
    static void baslik(void *veri, zwlr_foreign_toplevel_handle_v1 *, const char *b);
    static void uygulama(void *veri, zwlr_foreign_toplevel_handle_v1 *, const char *u);
    static void durum(void *veri, zwlr_foreign_toplevel_handle_v1 *, struct wl_array *d);
    static void tamam(void *veri, zwlr_foreign_toplevel_handle_v1 *h);
    static void kapandi(void *veri, zwlr_foreign_toplevel_handle_v1 *h);

private:

    wl_display *ekran_ = nullptr;
    wl_registry *kayit_ = nullptr;
    wl_seat *koltuk_ = nullptr;
    zwlr_foreign_toplevel_manager_v1 *yonetici_ = nullptr;
    QSocketNotifier *bildirici_ = nullptr;
    std::map<zwlr_foreign_toplevel_handle_v1 *, Tutamac> tutamaclar_;
    std::uint32_t sonraki_kimlik_ = 1;
    kabuk::PencereListesi liste_;
};
