// Locale-independent UTF-8 text utilities: Turkish case folding (I -> ı, İ -> i),
// accent-insensitive search, Turkish collation keys, and date/time formatting.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace shell::text {

std::u32string decode_utf8(const std::string &utf8);
std::string encode_utf8(const std::u32string &codepoints);

// Lowercase mapping respecting Turkish dotless/dotted I alongside Latin-1 and Latin Extended-A.
std::string to_lower(const std::string &s);

// Diacritic-folded lowercase string for search: "isik", "IŞIK", and "ışık" all normalize alike.
std::string fold_accents(const std::string &s);

// Returns true if trimmed `query` matches at least one string in `fields` (empty query matches all).
bool matches(const std::string &query, const std::vector<std::string> &fields);

// Collation sort key ordered by Turkish alphabet (c < ç < d ... < ı < i ...).
std::vector<std::uint32_t> sort_key(const std::string &s);

// Formats ISO weekday (1 = Monday .. 7 = Sunday), day (1..31), month (1..12).
// Example: "Salı, 15 Aralık" (Turkish) or "Tuesday, December 15" (English).
std::string format_date(int weekday, int day, int month, bool turkish = false);

// Formats 24-hour clock as "HH:MM".
std::string format_time(int hour, int minute);

}  // namespace shell::text
