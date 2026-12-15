// Açık uygulama pencerelerinin listesi (foreign-toplevel olaylarından), Wayland'den
// bağımsız: açılış sırası, etkin pencere, son kullanılan, yandaki pencere, masaüstü
// dosyasıyla eşleştirme. Gezinme çubuğu ve ana ekran kullanır; birim testlidir.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace kabuk {

struct Pencere {
    std::uint32_t kimlik = 0;
    std::string uygulama;  // app_id
    std::string baslik;
    bool etkin = false;
    bool kucuk = false;            // küçültülmüş
    std::uint64_t son_etkinlik = 0;  // en son etkin olduğu an (sayaç); 0: hiç olmadı
};

class PencereListesi
{
public:
    // Yeni pencere (açılış sırasının sonuna)
    void ekle(std::uint32_t kimlik);
    // Pencerenin bütün bilgisi ("done" olayında)
    void guncelle(std::uint32_t kimlik, const std::string &uygulama, const std::string &baslik, bool etkin,
                  bool kucuk);
    void kaldir(std::uint32_t kimlik);

    const std::vector<Pencere> &hepsi() const { return liste_; }
    // Ekranda görünen (küçültülmemiş) pencereler
    std::vector<std::uint32_t> gorunenler() const;
    // Etkin ve küçültülmemiş pencere
    std::optional<std::uint32_t> etkin() const;
    // En son etkin olan pencere (küçültülmüş de olabilir)
    std::optional<std::uint32_t> son_kullanilan() const;
    // Etkin pencerenin açılış sırasındaki komşusu: yon 1 sonraki, -1 önceki. Etkin pencere
    // yoksa (ana ekran) yön ne olursa olsun son kullanılan.
    std::optional<std::uint32_t> komsu(int yon) const;
    // Masaüstü dosyası kimliği ("org.gnome.Calls.desktop") ya da StartupWMClass ile
    // eşleşen pencere; birden çoksa en son kullanılan.
    std::optional<std::uint32_t> uygulamanin(const std::string &masaustu_kimligi,
                                             const std::string &wm_sinifi = {}) const;

private:
    Pencere *bul(std::uint32_t kimlik);
    std::vector<Pencere> liste_;
    std::uint64_t sayac_ = 0;
};

}  // namespace kabuk
