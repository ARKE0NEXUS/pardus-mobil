// Bildirim deposu ve politika mantığı (K2.01): Qt'siz, yalnızca standart C++.
// org.freedesktop.Notifications 1.2 belirtimiyle uyumlu: aciliyet, değiştirme
// (replaces_id), kalıcılık, eylem çiftleri, rahatsız etme istisnası (kritik / AFAD).
#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace kabuk::bildirim {

enum class Aciliyet : std::uint8_t {
    Dusuk = 0,
    Normal = 1,
    Kritik = 2,
};

struct Eylem {
    std::string anahtar;
    std::string etiket;
};

struct Bildirim {
    std::uint32_t kimlik = 0;
    std::string uygulama;
    std::string simge;
    std::string baslik;
    std::string govde;
    std::vector<Eylem> eylemler;
    Aciliyet aciliyet = Aciliyet::Normal;
    std::int32_t sure_ms = -1;  // <0 sunucu varsayılanı, 0 kalıcı, >0 ms
    std::int64_t zaman_ms = 0;
    bool kalici = false;
};

// org.freedesktop.Notifications düz ["anahtar0", "etiket0", ...] dizisini çiftler
std::vector<Eylem> eylemleri_coz(const std::vector<std::string> &ciftler);

// Aciliyet baytını güvenli biçimde Aciliyet'e çevirir (0/1/2 dışı -> Normal)
Aciliyet aciliyet_coz(int deger);

class BildirimKutusu
{
public:
    static constexpr std::size_t EN_COK = 50;
    static constexpr int VARSAYILAN_SURE_MS = 5000;
    static constexpr int EN_AZ_SURE_MS = 1500;
    static constexpr int EN_COK_SURE_MS = 30000;

    // Yeni bildirim ekler veya degistir_id eşleşirse günceller; atanan kimliği döner.
    std::uint32_t ekle(Bildirim b, std::uint32_t degistir_id = 0);

    // Kimlikli bildirimi kaldırır; bulunduysa true döner.
    bool kapat(std::uint32_t kimlik);

    // Bildirimleri temizler; kalicilar_dahil=false iken kalıcı/kritik olanlar korunur.
    std::size_t tumunu_temizle(bool kalicilar_dahil = false);

    void rahatsiz_etme(bool acik) { rahatsiz_etme_ = acik; }
    bool rahatsiz_etme() const { return rahatsiz_etme_; }

    // Rahatsız etme açıkken yalnızca kritik (acil/AFAD) bildirimler balon gösterir.
    bool balon_goster(const Bildirim &b) const;

    // Balonun ekranda kalma süresi (0 = elle kapatılana dek kalır).
    int zaman_asimi_ms(const Bildirim &b) const;

    std::optional<Bildirim> bul(std::uint32_t kimlik) const;

    // En son bildirim gönderen uygulama başa gelecek biçimde benzersiz uygulama adları.
    std::vector<std::string> uygulamalar() const;

    const std::vector<Bildirim> &hepsi() const { return liste_; }
    std::size_t sayi() const { return liste_.size(); }

private:
    std::uint32_t yeni_kimlik();
    void siniri_uygula();

    std::vector<Bildirim> liste_;
    std::uint32_t sonraki_id_ = 1;
    bool rahatsiz_etme_ = false;
};

}  // namespace kabuk::bildirim
