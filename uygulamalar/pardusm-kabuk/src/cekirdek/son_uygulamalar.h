// Son uygulamalar (K3.01) veri modeli ve hareket eşikleri: Qt'siz, standart C++17.
// Açık pencereleri en son kullanılana göre sıralar, sabitlenen (kilitlenen) uygulamaları
// "Tümünü kapat" işleminden korur ve yukarı kaydırarak kapatma eşiğini hesaplar.
#pragma once

#include "pencere_listesi.h"

#include <cstdint>
#include <set>
#include <string>
#include <vector>

namespace kabuk::son {

struct Kart {
    std::uint32_t kimlik = 0;
    std::string uygulama;
    std::string baslik;
    bool etkin = false;
    bool sabitli = false;
    std::uint64_t son_etkinlik = 0;
};

// Kart üzerinde yukarı sürükleme veya hızlı yukarı fırlatma kapatma sayılır mı?
// dy < 0 yukarı doğru yer değiştirme (px), vy < 0 yukarı hız (px/ms).
bool yukari_kapatma_mi(double dy, double vy);

class SonModel
{
public:
    void sabitle(std::uint32_t kimlik, bool sabit);
    void sabitle_degistir(std::uint32_t kimlik);
    bool sabitli_mi(std::uint32_t kimlik) const;

    // Artık açık olmayan pencerelerin sabitleme kayıtlarını temizler
    void kapananlari_temizle(const PencereListesi &liste);

    // En son etkin uygulama başta olacak biçimde son uygulamalar kart listesi
    std::vector<Kart> kartlar(const PencereListesi &liste) const;

    // "Tümünü kapat" eyleminde kapatılacak (sabitli olmayan) pencere kimlikleri
    std::vector<std::uint32_t> kapatilacak_tumu(const PencereListesi &liste) const;

    std::size_t sabitli_sayisi() const { return sabitler_.size(); }

private:
    std::set<std::uint32_t> sabitler_;
};

}  // namespace kabuk::son
