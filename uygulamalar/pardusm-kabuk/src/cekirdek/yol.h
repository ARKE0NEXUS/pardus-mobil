// SVG yol ("path d") çözücü: Pardus Mobil simge çizimleri vektör olarak saklanır ve her
// ölçekte keskin çizilir. Komutlar: M L H V C S Q T A Z (büyük harf mutlak, küçük harf
// göreli; yineleyen argümanlar). Q/T ve A (eliptik yay) kübik Bézier'e çevrilir; sonuç
// yalnızca dört parça türünden oluşur, çizici tarafı basit kalır. Bağımlılıksızdır.
#pragma once

#include <string>
#include <vector>

namespace kabuk::yol {

struct Nokta {
    double x = 0.0, y = 0.0;
};

struct Parca {
    enum Tur { Tasi, Cizgi, Egri, Kapat };
    Tur tur;
    Nokta a;  // Tasi/Cizgi: hedef; Egri: 1. denetim noktası
    Nokta b;  // Egri: 2. denetim noktası
    Nokta c;  // Egri: bitiş
};

// Çözülemeyen (hatalı) yolda boş liste döner.
std::vector<Parca> coz(const std::string &d);

}  // namespace kabuk::yol
