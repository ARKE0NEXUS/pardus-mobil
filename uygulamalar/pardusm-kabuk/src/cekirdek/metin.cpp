#include "metin.h"

#include <algorithm>
#include <cstdio>

namespace kabuk::metin {

std::u32string coz(const std::string &utf8)
{
    std::u32string o;
    o.reserve(utf8.size());
    for (std::size_t i = 0; i < utf8.size();) {
        const auto b = static_cast<unsigned char>(utf8[i]);
        int n = 0;
        char32_t c = 0;
        if (b < 0x80) {
            c = b;
            n = 1;
        } else if ((b & 0xE0) == 0xC0) {
            c = b & 0x1F;
            n = 2;
        } else if ((b & 0xF0) == 0xE0) {
            c = b & 0x0F;
            n = 3;
        } else if ((b & 0xF8) == 0xF0) {
            c = b & 0x07;
            n = 4;
        } else {
            o.push_back(U'�');
            ++i;
            continue;
        }
        if (i + n > utf8.size()) {
            o.push_back(U'�');
            break;
        }
        bool gecerli = true;
        for (int k = 1; k < n; ++k) {
            const auto d = static_cast<unsigned char>(utf8[i + k]);
            if ((d & 0xC0) != 0x80) {
                gecerli = false;
                break;
            }
            c = (c << 6) | (d & 0x3F);
        }
        if (!gecerli) {
            o.push_back(U'�');
            ++i;
            continue;
        }
        o.push_back(c);
        i += n;
    }
    return o;
}

std::string kodla(const std::u32string &s)
{
    std::string o;
    o.reserve(s.size());
    for (char32_t c : s) {
        if (c < 0x80) {
            o.push_back(static_cast<char>(c));
        } else if (c < 0x800) {
            o.push_back(static_cast<char>(0xC0 | (c >> 6)));
            o.push_back(static_cast<char>(0x80 | (c & 0x3F)));
        } else if (c < 0x10000) {
            o.push_back(static_cast<char>(0xE0 | (c >> 12)));
            o.push_back(static_cast<char>(0x80 | ((c >> 6) & 0x3F)));
            o.push_back(static_cast<char>(0x80 | (c & 0x3F)));
        } else {
            o.push_back(static_cast<char>(0xF0 | (c >> 18)));
            o.push_back(static_cast<char>(0x80 | ((c >> 12) & 0x3F)));
            o.push_back(static_cast<char>(0x80 | ((c >> 6) & 0x3F)));
            o.push_back(static_cast<char>(0x80 | (c & 0x3F)));
        }
    }
    return o;
}

namespace {

char32_t kucuk(char32_t c)
{
    if (c == U'I')
        return U'ı';
    if (c == U'İ')
        return U'i';
    if (c >= U'A' && c <= U'Z')
        return c + 32;
    // Latin-1 büyük harfler (× hariç): À..Þ → à..þ
    if (c >= 0xC0 && c <= 0xDE && c != 0xD7)
        return c + 32;
    // Latin Genişletilmiş-A: büyük/küçük çiftler ardışık (Ğ/ğ 11E/11F, Ş/ş 15E/15F …);
    // 100–137 ve 14A–177'de büyük harf çift, 139–148 ve 179–17E'de tek kod noktasında
    if ((c >= 0x100 && c <= 0x137) || (c >= 0x14A && c <= 0x177))
        return (c % 2 == 0) ? c + 1 : c;
    if ((c >= 0x139 && c <= 0x148) || (c >= 0x179 && c <= 0x17E))
        return (c % 2 == 1) ? c + 1 : c;
    if (c == 0x178)  // Ÿ
        return 0xFF;
    return c;
}

char32_t sapkasiz(char32_t c)
{
    switch (c) {
    case U'ç': return U'c';
    case U'ğ': return U'g';
    case U'ı': return U'i';
    case U'ö': return U'o';
    case U'ş': return U's';
    case U'ü': return U'u';
    case U'â': return U'a';
    case U'î': return U'i';
    case U'û': return U'u';
    default: return c;
    }
}

const std::u32string ALFABE = U"abcçdefgğhıijklmnoöprsştuüvwxyz";

}  // namespace

std::string kucult(const std::string &s)
{
    std::u32string u = coz(s);
    std::transform(u.begin(), u.end(), u.begin(), kucuk);
    return kodla(u);
}

std::string sadelestir(const std::string &s)
{
    std::u32string u = coz(s);
    std::transform(u.begin(), u.end(), u.begin(), [](char32_t c) { return sapkasiz(kucuk(c)); });
    return kodla(u);
}

namespace {
std::string kirp(const std::string &s)
{
    const auto bas = s.find_first_not_of(" \t\n\r");
    if (bas == std::string::npos)
        return {};
    const auto son = s.find_last_not_of(" \t\n\r");
    return s.substr(bas, son - bas + 1);
}
}  // namespace

bool eslesir(const std::string &sorgu, const std::vector<std::string> &alanlar)
{
    const std::string q = sadelestir(kirp(sorgu));
    if (q.empty())
        return true;
    return std::any_of(alanlar.begin(), alanlar.end(),
                       [&](const std::string &a) { return sadelestir(a).find(q) != std::string::npos; });
}

std::vector<std::uint32_t> sira_anahtari(const std::string &s)
{
    std::vector<std::uint32_t> o;
    for (char32_t c : coz(kucult(s))) {
        const auto yer = ALFABE.find(c);
        if (yer != std::u32string::npos)
            o.push_back(0x1000 + static_cast<std::uint32_t>(yer));
        else if (c >= U'0' && c <= U'9')
            o.push_back(static_cast<std::uint32_t>(c));
        else
            o.push_back(0x2000 + static_cast<std::uint32_t>(c));
    }
    return o;
}

std::string tarih(int haftanin_gunu, int gun, int ay)
{
    static const char *const GUNLER[] = {"Pazartesi", "Salı", "Çarşamba", "Perşembe",
                                         "Cuma", "Cumartesi", "Pazar"};
    static const char *const AYLAR[] = {"Ocak", "Şubat", "Mart", "Nisan", "Mayıs", "Haziran",
                                        "Temmuz", "Ağustos", "Eylül", "Ekim", "Kasım", "Aralık"};
    const int g = std::clamp(haftanin_gunu, 1, 7) - 1;
    const int a = std::clamp(ay, 1, 12) - 1;
    return std::string(GUNLER[g]) + ", " + std::to_string(gun) + " " + AYLAR[a];
}

std::string saat(int s, int d)
{
    char b[8];
    std::snprintf(b, sizeof b, "%02d:%02d", s % 100, d % 100);
    return b;
}

}  // namespace kabuk::metin
