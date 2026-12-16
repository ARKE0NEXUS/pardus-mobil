// Kilit ekranı kalıcı hatalı deneme bekleme mantığı (GL1.06): Qt'siz, standart C++17.
// Yanlış PIN denemeleri ve bekleme bitiş zamanı kullanıcı durum dosyasında ($XDG_STATE_HOME)
// saklanır; süreç yeniden başlasa veya cihaz kapatılıp açılsa da kaba kuvvet koruması sıfırlanmaz.
#pragma once

#include <cstdint>
#include <string>

namespace kabuk::kilit {

constexpr int EN_COK_CEZA_SN = 300;  // 5 dk üst sınır

struct CezaDurumu {
    int hata_sayisi = 0;
    std::int64_t bitis_sn = 0;  // epoch saniye; 0 = aktif bekleme yok
};

// 1-2 hata: 0 sn; 3. hata: 5 sn; sonra katlanarak 10, 20, 40, 80, 160, 300 sn
int ceza_suresi_sn(int hata_sayisi);

// Verilen anda kalan bekleme süresi (sn); saat geriye sıçrasa bile EN_COK_CEZA_SN ile sınırlı
int kalan_ceza_sn(const CezaDurumu &d, std::int64_t simdi_sn);

// Yeni yanlış deneme sonrası güncellenmiş durum
CezaDurumu yanlis_deneme_ekle(const CezaDurumu &onceki, std::int64_t simdi_sn);

std::string kodla(const CezaDurumu &d);
CezaDurumu coz(const std::string &metin);

// $XDG_STATE_HOME/pardusm/kilit-ceza.txt veya $HOME/.local/state/pardusm/kilit-ceza.txt
std::string varsayilan_durum_yolu();

CezaDurumu dosyadan_oku(const std::string &yol);
bool dosyaya_yaz(const std::string &yol, const CezaDurumu &d);
void dosyayi_temizle(const std::string &yol);

}  // namespace kabuk::kilit
