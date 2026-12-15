#include "pencere_listesi.h"

#include <algorithm>
#include <cctype>

namespace kabuk {

namespace {

std::string kucuk_harf(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

}  // namespace

Pencere *PencereListesi::bul(std::uint32_t kimlik)
{
    const auto i = std::find_if(liste_.begin(), liste_.end(), [&](const Pencere &p) { return p.kimlik == kimlik; });
    return i == liste_.end() ? nullptr : &*i;
}

void PencereListesi::ekle(std::uint32_t kimlik)
{
    if (bul(kimlik))
        return;
    Pencere p;
    p.kimlik = kimlik;
    liste_.push_back(p);
}

void PencereListesi::guncelle(std::uint32_t kimlik, const std::string &uygulama, const std::string &baslik,
                              bool etkin, bool kucuk)
{
    Pencere *p = bul(kimlik);
    if (!p) {
        ekle(kimlik);
        p = bul(kimlik);
    }
    p->uygulama = uygulama;
    p->baslik = baslik;
    if (etkin && !p->etkin)
        p->son_etkinlik = ++sayac_;
    p->etkin = etkin;
    p->kucuk = kucuk;
}

void PencereListesi::kaldir(std::uint32_t kimlik)
{
    liste_.erase(std::remove_if(liste_.begin(), liste_.end(), [&](const Pencere &p) { return p.kimlik == kimlik; }),
                 liste_.end());
}

std::vector<std::uint32_t> PencereListesi::gorunenler() const
{
    std::vector<std::uint32_t> o;
    for (const auto &p : liste_)
        if (!p.kucuk)
            o.push_back(p.kimlik);
    return o;
}

std::optional<std::uint32_t> PencereListesi::etkin() const
{
    for (const auto &p : liste_)
        if (p.etkin && !p.kucuk)
            return p.kimlik;
    return std::nullopt;
}

std::optional<std::uint32_t> PencereListesi::son_kullanilan() const
{
    const Pencere *en = nullptr;
    for (const auto &p : liste_)
        if (!en || p.son_etkinlik > en->son_etkinlik)
            en = &p;
    return en ? std::optional<std::uint32_t>(en->kimlik) : std::nullopt;
}

std::optional<std::uint32_t> PencereListesi::komsu(int yon) const
{
    const auto e = etkin();
    if (!e)
        return son_kullanilan();
    const auto i = std::find_if(liste_.begin(), liste_.end(), [&](const Pencere &p) { return p.kimlik == *e; });
    const auto sira = static_cast<long>(i - liste_.begin()) + (yon >= 0 ? 1 : -1);
    if (sira < 0 || sira >= static_cast<long>(liste_.size()))
        return std::nullopt;
    return liste_[static_cast<std::size_t>(sira)].kimlik;
}

std::optional<std::uint32_t> PencereListesi::uygulamanin(const std::string &masaustu_kimligi,
                                                         const std::string &wm_sinifi) const
{
    std::string k = kucuk_harf(masaustu_kimligi);
    const std::string son = ".desktop";
    if (k.size() > son.size() && k.compare(k.size() - son.size(), son.size(), son) == 0)
        k.resize(k.size() - son.size());
    const std::string w = kucuk_harf(wm_sinifi);
    const Pencere *en = nullptr;
    for (const auto &p : liste_) {
        std::string u = kucuk_harf(p.uygulama);
        if (u.size() > son.size() && u.compare(u.size() - son.size(), son.size(), son) == 0)
            u.resize(u.size() - son.size());
        if (u.empty() || (u != k && (w.empty() || u != w)))
            continue;
        if (!en || p.son_etkinlik > en->son_etkinlik)
            en = &p;
    }
    return en ? std::optional<std::uint32_t>(en->kimlik) : std::nullopt;
}

}  // namespace kabuk
