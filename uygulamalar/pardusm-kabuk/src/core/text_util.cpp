#include "core/text_util.h"

#include <algorithm>
#include <cstdio>

namespace shell::text {

std::u32string decode_utf8(const std::string &utf8)
{
    std::u32string out;
    out.reserve(utf8.size());
    for (std::size_t i = 0; i < utf8.size();) {
        const auto lead = static_cast<unsigned char>(utf8[i]);
        int seq_len = 0;
        char32_t cp = 0;
        if (lead < 0x80) {
            cp = lead;
            seq_len = 1;
        } else if ((lead & 0xE0) == 0xC0) {
            cp = lead & 0x1F;
            seq_len = 2;
        } else if ((lead & 0xF0) == 0xE0) {
            cp = lead & 0x0F;
            seq_len = 3;
        } else if ((lead & 0xF8) == 0xF0) {
            cp = lead & 0x07;
            seq_len = 4;
        } else {
            out.push_back(U'\xFFFD');
            ++i;
            continue;
        }
        if (i + static_cast<std::size_t>(seq_len) > utf8.size()) {
            out.push_back(U'\xFFFD');
            break;
        }
        bool valid = true;
        for (int k = 1; k < seq_len; ++k) {
            const auto cont = static_cast<unsigned char>(utf8[i + static_cast<std::size_t>(k)]);
            if ((cont & 0xC0) != 0x80) {
                valid = false;
                break;
            }
            cp = (cp << 6) | (cont & 0x3F);
        }
        if (!valid) {
            out.push_back(U'\xFFFD');
            ++i;
            continue;
        }
        out.push_back(cp);
        i += static_cast<std::size_t>(seq_len);
    }
    return out;
}

std::string encode_utf8(const std::u32string &codepoints)
{
    std::string out;
    out.reserve(codepoints.size());
    for (const char32_t cp : codepoints) {
        if (cp < 0x80) {
            out.push_back(static_cast<char>(cp));
        } else if (cp < 0x800) {
            out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else if (cp < 0x10000) {
            out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else {
            out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        }
    }
    return out;
}

namespace {

char32_t lower_codepoint(char32_t cp)
{
    if (cp == U'I')
        return U'\x0131';  // ı
    if (cp == U'\x0130')   // İ
        return U'i';
    if (cp >= U'A' && cp <= U'Z')
        return cp + 32;
    // Latin-1 uppercase letters (excluding multiplication sign U+00D7)
    if (cp >= 0xC0 && cp <= 0xDE && cp != 0xD7)
        return cp + 32;
    // Latin Extended-A alternating upper/lower pairs (Ğ/ğ, Ş/ş, etc.)
    if ((cp >= 0x100 && cp <= 0x137) || (cp >= 0x14A && cp <= 0x177))
        return (cp % 2 == 0) ? cp + 1 : cp;
    if ((cp >= 0x139 && cp <= 0x148) || (cp >= 0x179 && cp <= 0x17E))
        return (cp % 2 == 1) ? cp + 1 : cp;
    if (cp == 0x178)  // Ÿ -> ÿ
        return 0xFF;
    return cp;
}

char32_t strip_diacritic(char32_t cp)
{
    switch (cp) {
    case U'\x00E7': return U'c';  // ç
    case U'\x011F': return U'g';  // ğ
    case U'\x0131': return U'i';  // ı
    case U'\x00F6': return U'o';  // ö
    case U'\x015F': return U's';  // ş
    case U'\x00FC': return U'u';  // ü
    case U'\x00E2': return U'a';  // â
    case U'\x00EE': return U'i';  // î
    case U'\x00FB': return U'u';  // û
    default: return cp;
    }
}

std::string trim_ascii_whitespace(const std::string &s)
{
    const auto start = s.find_first_not_of(" \t\n\r");
    if (start == std::string::npos)
        return {};
    const auto end = s.find_last_not_of(" \t\n\r");
    return s.substr(start, end - start + 1);
}

const std::u32string &turkish_alphabet()
{
    static const std::u32string alphabet = U"abcçdefgğhıijklmnoöprsştuüvwxyz";
    return alphabet;
}

}  // namespace

std::string to_lower(const std::string &s)
{
    std::u32string cps = decode_utf8(s);
    std::transform(cps.begin(), cps.end(), cps.begin(), lower_codepoint);
    return encode_utf8(cps);
}

std::string fold_accents(const std::string &s)
{
    std::u32string cps = decode_utf8(s);
    std::transform(cps.begin(), cps.end(), cps.begin(),
                   [](char32_t cp) { return strip_diacritic(lower_codepoint(cp)); });
    return encode_utf8(cps);
}

bool matches(const std::string &query, const std::vector<std::string> &fields)
{
    const std::string needle = fold_accents(trim_ascii_whitespace(query));
    if (needle.empty())
        return true;
    return std::any_of(fields.begin(), fields.end(),
                       [&](const std::string &field) { return fold_accents(field).find(needle) != std::string::npos; });
}

std::vector<std::uint32_t> sort_key(const std::string &s)
{
    const auto &alphabet = turkish_alphabet();
    std::vector<std::uint32_t> key;
    for (const char32_t cp : decode_utf8(to_lower(s))) {
        const auto pos = alphabet.find(cp);
        if (pos != std::u32string::npos)
            key.push_back(0x1000 + static_cast<std::uint32_t>(pos));
        else if (cp >= U'0' && cp <= U'9')
            key.push_back(static_cast<std::uint32_t>(cp));
        else
            key.push_back(0x2000 + static_cast<std::uint32_t>(cp));
    }
    return key;
}

std::string format_date(int weekday, int day, int month, bool turkish)
{
    const int wd = std::clamp(weekday, 1, 7) - 1;
    const int m = std::clamp(month, 1, 12) - 1;
    if (turkish) {
        static const char *const TR_DAYS[] = {"Pazartesi", "Salı", "Çarşamba", "Perşembe",
                                              "Cuma", "Cumartesi", "Pazar"};
        static const char *const TR_MONTHS[] = {"Ocak", "Şubat", "Mart", "Nisan", "Mayıs", "Haziran",
                                                "Temmuz", "Ağustos", "Eylül", "Ekim", "Kasım", "Aralık"};
        return std::string(TR_DAYS[wd]) + ", " + std::to_string(day) + " " + TR_MONTHS[m];
    }
    static const char *const EN_DAYS[] = {"Monday", "Tuesday", "Wednesday", "Thursday",
                                          "Friday", "Saturday", "Sunday"};
    static const char *const EN_MONTHS[] = {"January", "February", "March", "April", "May", "June",
                                            "July", "August", "September", "October", "November", "December"};
    return std::string(EN_DAYS[wd]) + ", " + EN_MONTHS[m] + " " + std::to_string(day);
}

std::string format_time(int hour, int minute)
{
    char buf[8];
    std::snprintf(buf, sizeof buf, "%02d:%02d", hour % 100, minute % 100);
    return buf;
}

}  // namespace shell::text
