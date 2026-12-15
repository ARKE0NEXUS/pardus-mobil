// Ana ekran düzeni: uygulama sırası ve simge renkleri (etkileşim prototipinden).
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace kabuk::duzen {

// Simge zemin renkleri: prototipteki on iki uygulamanın renkleri.
constexpr std::array<const char *, 12> RENKLER = {
    "#2F7F68", "#297F8C", "#3A6FB0", "#326D75", "#7A62B0", "#9A661C",
    "#55626A", "#3B8A55", "#B5473F", "#A3416F", "#5F6E74", "#2F7DB5",
};

// Uygulamanın renk sırası (RENKLER içinde): sabitler kendi renginde, ötekiler kimliğin
// özetiyle (her açılışta aynı renk). kimlik: masaüstü dosyası kimliği.
std::size_t renk(const std::string &kimlik);

// Izgara sırası için anahtar: önce sabitler (prototip sırasıyla), sonra ötekiler Türkçe
// alfabe sırasıyla.
std::pair<std::size_t, std::vector<std::uint32_t>> sira(const std::string &kimlik, const std::string &ad);

// Pardus Mobil'in kendi simge çizimi (SVG yolu, 24×24 alan, 1.8 kalınlıkta çizgi):
// varsayılan uygulamalar için; yoksa boş (temanın simgesi kullanılır).
std::string cizim(const std::string &kimlik);

// Arayüz çizimleri: arama büyüteci ve temizle (×)
constexpr const char *ARAMA_CIZIMI = "M11 4a7 7 0 1 0 0 14a7 7 0 1 0 0-14zM20 20l-4-4";
constexpr const char *TEMIZLE_CIZIMI = "M7 7l10 10M17 7L7 17";

// Bütün çizimler (testler için)
std::vector<std::string> butun_cizimler();

}  // namespace kabuk::duzen
