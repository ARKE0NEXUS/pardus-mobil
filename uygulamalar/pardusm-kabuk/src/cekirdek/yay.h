// Sönümlü yay: kabuktaki bütün hareketlerin fiziği.
//
// Etkileşim prototipiyle (docs/KABUK-TASARIM.md) birebir aynı model: sertlik k, sönüm
// oranı z (1 = kritik sönüm), sönüm katsayısı c = 2·√k·z. Parmak bırakıldığında değer
// hedefe, parmağın hızını taşıyarak yayla gider; hareket kesintisiz olur. Tümleme 240 Hz
// alt adımlarla yarı örtük Euler'dir: kare süresi oynasa da sonuç aynı kalır.
#pragma once

namespace kabuk {

// Yayla hareket eden tek bir değer (ölçek, konum, saydamlık…).
struct Deger {
    double konum = 0.0;
    double hiz = 0.0;
    double hedef = 0.0;

    Deger() = default;
    Deger(double k, double h) : konum(k), hedef(h) {}
    bool durgun() const { return konum == hedef && hiz == 0.0; }
};

struct Yay {
    // Prototipteki varsayılan: k = 380, z = 0.82 (≈ %1 taşma, ≈ 0.3 sn yerleşme)
    double sertlik = 380.0;
    double sonum = 0.82;

    // d'yi dt saniye ilerletir. Değer hedefe `esik` kadar yaklaşıp hızı da esik × 10'un
    // altına düşünce hedefe oturtulur ve true (durdu) döner. Eşik: piksel değerleri için
    // 0.4, oranlar (ölçek, saydamlık) için 0.0008 uygundur.
    bool ilerlet(Deger &d, double dt, double esik) const;
};

}  // namespace kabuk
