// Türkçe metin: arama eşleşmesi, alfabetik sıra, tarih. Metinler UTF-8 std::string.
//
// Genel küçük harf dönüşümleri Türkçe "I/İ" ayrımını bilmez (I → i); kurallar burada,
// yerel ayardan bağımsız.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace kabuk::metin {

std::u32string coz(const std::string &utf8);
std::string kodla(const std::u32string &s);

// Türkçe küçük harf: I → ı, İ → i; Latin-1 ve Türkçe büyük harfler küçülür.
std::string kucult(const std::string &s);

// Arama için sadeleştirme: Türkçe küçük harf, sonra şapkasız/noktasız Latin harfler;
// "isik", "IŞIK" ve "ışık" aynı şeyi bulur.
std::string sadelestir(const std::string &s);

// Sorgu alanlardan birinin içinde geçiyor mu? Boş sorgu her şeye uyar.
bool eslesir(const std::string &sorgu, const std::vector<std::string> &alanlar);

// Türkçe alfabe sırasıyla karşılaştırma anahtarı (ç c'den sonra, ı i'den önce…).
std::vector<std::uint32_t> sira_anahtari(const std::string &s);

// "Salı, 15 Aralık". haftanin_gunu: 1 = pazartesi … 7 = pazar (ISO 8601), ay: 1–12.
std::string tarih(int haftanin_gunu, int gun, int ay);

// "09:05"
std::string saat(int saat, int dakika);

}  // namespace kabuk::metin
