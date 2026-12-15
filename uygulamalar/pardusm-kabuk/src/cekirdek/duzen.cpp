#include "duzen.h"

#include "metin.h"

#include <algorithm>
#include <cctype>
#include <optional>

namespace kabuk::duzen {

namespace {

struct Sabit {
    std::vector<const char *> parcalar;  // kimlikte (küçük harf) geçen parça
    std::size_t renk;
    const char *cizim;  // Pardus Mobil simgesi (24×24, çizgi kalınlığı 1.8)
};

// Ana ekranın başındaki sabit uygulamalar, prototipteki sırayla. Pardus Mobil'in
// varsayılan uygulamaları (pardusm-uygulamalar) bunlara karşılık gelir.
const std::vector<Sabit> &sabitler()
{
    static const std::vector<Sabit> s = {
        {{"org.gnome.calls"}, 0, "M5 4h4l2 5-2.5 1.5a11 11 0 0 0 5 5L15 13l5 2v4a2 2 0 0 1-2 2A16 16 0 0 1 3 6a2 2 0 0 1 2-2z"},  // Telefon
        {{"chatty"}, 1, "M4 5h16v11H9l-5 4z"},  // Mesajlar
        {{"epiphany"}, 2, "M12 3a9 9 0 1 0 0 18a9 9 0 1 0 0-18zM3 12h18M12 3c3 3.5 3 14.5 0 18M12 3c-3 3.5-3 14.5 0 18"},  // Web
        {{"tr.org.pardus.mobil.merkez"}, 3, "M4 7h10M18 7h2M4 17h4M12 17h8M14 5v4M8 15v4"},  // Merkez
        {{"org.gnome.clocks"}, 4, "M12 3a9 9 0 1 0 0 18a9 9 0 1 0 0-18zM12 7v5l3 2"},  // Saat
        {{"portfolio", "org.gnome.nautilus"}, 5, "M3 6h6l2 2h10v11H3z"},  // Dosyalar
        {{"megapixels", "org.gnome.snapshot"}, 6, "M4 8h3l2-3h6l2 3h3v11H4zM12 10a3.5 3.5 0 1 0 0 7a3.5 3.5 0 1 0 0-7z"},  // Kamera
        {{"org.gnome.maps"}, 7, "M9 4l6 2 5-2v14l-5 2-6-2-5 2V6zM9 4v14M15 6v14"},  // Harita
        {{"org.gnome.calendar"}, 8, "M4 6h16v14H4zM4 10h16M8 3v5M16 3v5"},  // Takvim
        {{"amberol"}, 9, "M9 18V6l11-2v12M9 18a3 3 0 1 1-6 0a3 3 0 1 1 6 0zM20 16a3 3 0 1 1-6 0a3 3 0 1 1 6 0z"},  // Müzik
        {{"org.gnome.calculator"}, 10, "M6 3h12v18H6zM9 7h6M9 12h1M14 12h1M9 16h1M14 16h1"},  // Hesap makinesi
        {{"org.gnome.weather"}, 11, "M7 18h10a4 4 0 0 0 0-8a6 6 0 0 0-11.5 2A3 3 0 0 0 7 18z"},  // Hava
    };
    return s;
}

// Sabit sıradaki yer
std::optional<std::size_t> sabit(const std::string &kimlik)
{
    std::string k = kimlik;
    std::transform(k.begin(), k.end(), k.begin(), [](unsigned char c) { return std::tolower(c); });
    const auto &s = sabitler();
    for (std::size_t i = 0; i < s.size(); ++i)
        for (const char *p : s[i].parcalar)
            if (k.find(p) != std::string::npos)
                return i;
    return std::nullopt;
}

}  // namespace

std::size_t renk(const std::string &kimlik)
{
    if (auto s = sabit(kimlik))
        return sabitler()[*s].renk;
    std::uint32_t h = 0x811c9dc5u;  // FNV-1a
    for (unsigned char b : kimlik) {
        h ^= b;
        h *= 0x01000193u;
    }
    return h % RENKLER.size();
}

std::pair<std::size_t, std::vector<std::uint32_t>> sira(const std::string &kimlik, const std::string &ad)
{
    const auto s = sabit(kimlik);
    return {s ? *s : sabitler().size(), metin::sira_anahtari(ad)};
}

std::string cizim(const std::string &kimlik)
{
    const auto s = sabit(kimlik);
    return s ? sabitler()[*s].cizim : std::string();
}

std::vector<std::string> butun_cizimler()
{
    std::vector<std::string> o;
    for (const auto &s : sabitler())
        o.emplace_back(s.cizim);
    o.emplace_back(ARAMA_CIZIMI);
    o.emplace_back(TEMIZLE_CIZIMI);
    for (const char *d : {KABLOSUZ_CIZIMI, KABLOLU_CIZIMI, AG_YOK_CIZIMI, SARJ_CIZIMI, KILIT_CIZIMI, SIL_CIZIMI, ONAY_CIZIMI})
        o.emplace_back(d);
    return o;
}

}  // namespace kabuk::duzen
