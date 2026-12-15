// Kenar hareketlerinin yorumu: parmak izinden niyet.
//
// Etkileşim prototipindeki kurallar (docs/KABUK-TASARIM.md, "Hareketler"), mantıksal
// piksel ve milisaniye cinsinden. Çizimden ve Wayland'den bağımsızdır: aynı kurallar
// ileride compositor'ün ilettiği kenar olaylarına (pardusm-hareket-v1) uygulanır; birim
// testleri davranışı prototiple aynı tutar.
#pragma once

#include <deque>
#include <functional>
#include <utility>

namespace kabuk::hareket {

// Alt kenar bölgesi (mantıksal px): hareket ancak buradan başlarsa kenar hareketidir.
constexpr double KENAR_BOLGESI = 44.0;

// Uygulama açıkken alt kenardan başlayan hareketin niyeti.
enum class Niyet {
    AnaEkran,        // hızlı yukarı fırlatma
    SonUygulamalar,  // yukarı sürükleyip bırakma
    Degistir,        // yana kaydırma: yandaki uygulama
    Iptal,           // yeterince çekilmedi: uygulamaya dön
};

bool kenarda_mi(double y, double yukseklik);

// Hareket sürerken niyet. dx: yatay yol, yukari: yukarı yol (≥ 0), vy: dikey hız (px/ms).
Niyet niyet(double dx, double yukari, double vy);

// Sürüklenen uygulamanın ölçeği: ekranın %55'i kadar yukarı çekilince 0.58'e iner.
double uygulama_olcegi(double yukari, double yukseklik);

// Parmak izi: başlangıç noktası ve hız için son noktalar (x, y px; t ms).
class Iz {
public:
    Iz(double x, double y, double t);
    void ekle(double x, double y, double t);
    std::pair<double, double> yol() const;  // başlangıca göre (dx, dy)
    std::pair<double, double> hiz() const;  // son 90 ms'deki hız (px/ms)
    // Parmak kalktığında karar. degistirilebilir(yon): o yönde başka uygulama var mı
    // (yon 1 = sonraki, sola kaydırma; -1 = önceki). Yana kaydırma yetersizse iptal.
    Niyet birak(double genislik, const std::function<bool(int)> &degistirilebilir) const;

private:
    struct Nokta {
        double x, y, t;
    };
    double bas_x_, bas_y_;
    std::deque<Nokta> son_;
};

}  // namespace kabuk::hareket
