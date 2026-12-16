#include "son_uygulamalar.h"

#include <algorithm>

namespace kabuk::son {

bool yukari_kapatma_mi(double dy, double vy)
{
    return dy <= -95.0 || (dy <= -45.0 && vy <= -0.55);
}

void SonModel::sabitle(std::uint32_t kimlik, bool sabit)
{
    if (kimlik == 0)
        return;
    if (sabit)
        sabitler_.insert(kimlik);
    else
        sabitler_.erase(kimlik);
}

void SonModel::sabitle_degistir(std::uint32_t kimlik)
{
    sabitle(kimlik, !sabitli_mi(kimlik));
}

bool SonModel::sabitli_mi(std::uint32_t kimlik) const
{
    return sabitler_.find(kimlik) != sabitler_.end();
}

void SonModel::kapananlari_temizle(const PencereListesi &liste)
{
    std::set<std::uint32_t> aciklar;
    for (const auto &p : liste.hepsi())
        aciklar.insert(p.kimlik);
    for (auto it = sabitler_.begin(); it != sabitler_.end();) {
        if (aciklar.find(*it) == aciklar.end())
            it = sabitler_.erase(it);
        else
            ++it;
    }
}

std::vector<Kart> SonModel::kartlar(const PencereListesi &liste) const
{
    std::vector<Kart> sonuc;
    sonuc.reserve(liste.hepsi().size());
    for (const auto &p : liste.hepsi()) {
        sonuc.push_back({
            p.kimlik,
            p.uygulama,
            p.baslik,
            p.etkin && !p.kucuk,
            sabitli_mi(p.kimlik),
            p.son_etkinlik,
        });
    }
    std::stable_sort(sonuc.begin(), sonuc.end(), [](const Kart &a, const Kart &b) {
        if (a.etkin != b.etkin)
            return a.etkin > b.etkin;
        if (a.son_etkinlik != b.son_etkinlik)
            return a.son_etkinlik > b.son_etkinlik;
        return a.kimlik > b.kimlik;
    });
    return sonuc;
}

std::vector<std::uint32_t> SonModel::kapatilacak_tumu(const PencereListesi &liste) const
{
    std::vector<std::uint32_t> sonuc;
    for (const auto &p : liste.hepsi()) {
        if (!sabitli_mi(p.kimlik))
            sonuc.push_back(p.kimlik);
    }
    return sonuc;
}

}  // namespace kabuk::son
