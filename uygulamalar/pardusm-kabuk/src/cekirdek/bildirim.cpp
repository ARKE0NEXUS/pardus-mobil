#include "bildirim.h"

#include <algorithm>
#include <utility>

namespace kabuk::bildirim {

std::vector<Eylem> eylemleri_coz(const std::vector<std::string> &ciftler)
{
    std::vector<Eylem> sonuc;
    const std::size_t adet = ciftler.size() / 2;
    sonuc.reserve(adet);
    for (std::size_t i = 0; i < adet; ++i) {
        const std::string &anahtar = ciftler[i * 2];
        const std::string &etiket = ciftler[i * 2 + 1];
        if (!anahtar.empty() && !etiket.empty())
            sonuc.push_back({anahtar, etiket});
    }
    return sonuc;
}

Aciliyet aciliyet_coz(int deger)
{
    if (deger == 0)
        return Aciliyet::Dusuk;
    if (deger == 2)
        return Aciliyet::Kritik;
    return Aciliyet::Normal;
}

std::uint32_t BildirimKutusu::yeni_kimlik()
{
    std::uint32_t id = sonraki_id_++;
    if (id == 0)
        id = sonraki_id_++;
    return id;
}

void BildirimKutusu::siniri_uygula()
{
    while (liste_.size() > EN_COK) {
        // Önce en eski kritik/kalıcı olmayanı sil; hepsi kalıcıysa en eskiyi sil
        bool silindi = false;
        for (auto it = liste_.end(); it != liste_.begin();) {
            --it;
            if (!it->kalici && it->aciliyet != Aciliyet::Kritik) {
                liste_.erase(it);
                silindi = true;
                break;
            }
        }
        if (!silindi)
            liste_.pop_back();
    }
}

std::uint32_t BildirimKutusu::ekle(Bildirim b, std::uint32_t degistir_id)
{
    if (b.uygulama.empty())
        b.uygulama = "Sistem";
    if (degistir_id != 0) {
        for (auto it = liste_.begin(); it != liste_.end(); ++it) {
            if (it->kimlik == degistir_id) {
                b.kimlik = degistir_id;
                liste_.erase(it);
                liste_.insert(liste_.begin(), std::move(b));
                return degistir_id;
            }
        }
    }
    const std::uint32_t id = yeni_kimlik();
    b.kimlik = id;
    liste_.insert(liste_.begin(), std::move(b));
    siniri_uygula();
    return id;
}

bool BildirimKutusu::kapat(std::uint32_t kimlik)
{
    const auto it = std::find_if(liste_.begin(), liste_.end(),
                                 [kimlik](const Bildirim &b) { return b.kimlik == kimlik; });
    if (it == liste_.end())
        return false;
    liste_.erase(it);
    return true;
}

std::size_t BildirimKutusu::tumunu_temizle(bool kalicilar_dahil)
{
    const std::size_t once = liste_.size();
    if (kalicilar_dahil) {
        liste_.clear();
        return once;
    }
    liste_.erase(std::remove_if(liste_.begin(), liste_.end(),
                                [](const Bildirim &b) {
                                    return !b.kalici && b.aciliyet != Aciliyet::Kritik;
                                }),
                 liste_.end());
    return once - liste_.size();
}

bool BildirimKutusu::balon_goster(const Bildirim &b) const
{
    if (b.aciliyet == Aciliyet::Kritik)
        return true;
    return !rahatsiz_etme_;
}

int BildirimKutusu::zaman_asimi_ms(const Bildirim &b) const
{
    if (b.kalici || b.aciliyet == Aciliyet::Kritik || b.sure_ms == 0)
        return 0;
    if (b.sure_ms < 0)
        return VARSAYILAN_SURE_MS;
    return std::clamp(static_cast<int>(b.sure_ms), EN_AZ_SURE_MS, EN_COK_SURE_MS);
}

std::optional<Bildirim> BildirimKutusu::bul(std::uint32_t kimlik) const
{
    const auto it = std::find_if(liste_.begin(), liste_.end(),
                                 [kimlik](const Bildirim &b) { return b.kimlik == kimlik; });
    if (it == liste_.end())
        return std::nullopt;
    return *it;
}

std::vector<std::string> BildirimKutusu::uygulamalar() const
{
    std::vector<std::string> sonuc;
    for (const auto &b : liste_) {
        if (std::find(sonuc.begin(), sonuc.end(), b.uygulama) == sonuc.end())
            sonuc.push_back(b.uygulama);
    }
    return sonuc;
}

}  // namespace kabuk::bildirim
