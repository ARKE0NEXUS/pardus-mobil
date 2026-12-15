#include "hareket.h"

#include <algorithm>
#include <cmath>

namespace kabuk::hareket {

namespace {
constexpr double HIZ_PENCERESI_MS = 90.0;  // hız ölçümünde dikkate alınan son süre
constexpr double IPTAL_ESIGI = 50.0;       // bu kadar yukarı çekilmeyen hareket iptal
constexpr double YANA_ESIK = 30.0;         // yana sayılması için en az yatay yol
constexpr double YANA_ORAN = 1.2;          // ve yatay/dikey oranı
constexpr double FIRLATMA_HIZI = -0.6;     // bundan hızlı yukarı: ana ekran (px/ms)
constexpr double DEGISTIR_YOL_ORANI = 0.2; // ekran genişliğinin bu oranı kadar yol
constexpr double DEGISTIR_HIZI = 0.4;      // ya da bu yatay hız (px/ms)
}  // namespace

bool kenarda_mi(double y, double yukseklik)
{
    return y > yukseklik - KENAR_BOLGESI;
}

Niyet niyet(double dx, double yukari, double vy)
{
    if (std::abs(dx) > YANA_ESIK && std::abs(dx) > yukari * YANA_ORAN)
        return Niyet::Degistir;
    if (yukari < IPTAL_ESIGI)
        return Niyet::Iptal;
    if (vy < FIRLATMA_HIZI)
        return Niyet::AnaEkran;
    return Niyet::SonUygulamalar;
}

double uygulama_olcegi(double yukari, double yukseklik)
{
    if (yukseklik <= 0.0)
        return 1.0;
    const double t = std::clamp(yukari / (yukseklik * 0.55), 0.0, 1.0);
    return 1.0 - 0.42 * t;
}

Iz::Iz(double x, double y, double t) : bas_x_(x), bas_y_(y), son_{{x, y, t}} {}

void Iz::ekle(double x, double y, double t)
{
    son_.push_back({x, y, t});
    while (son_.size() > 2 && t - son_.front().t > HIZ_PENCERESI_MS)
        son_.pop_front();
}

std::pair<double, double> Iz::yol() const
{
    return {son_.back().x - bas_x_, son_.back().y - bas_y_};
}

std::pair<double, double> Iz::hiz() const
{
    const Nokta &a = son_.front();
    const Nokta &b = son_.back();
    const double dt = std::max(1.0, b.t - a.t);
    return {(b.x - a.x) / dt, (b.y - a.y) / dt};
}

Niyet Iz::birak(double genislik, const std::function<bool(int)> &degistirilebilir) const
{
    const auto [dx, dy] = yol();
    const auto [vx, vy] = hiz();
    const Niyet n = niyet(dx, std::max(0.0, -dy), vy);
    if (n != Niyet::Degistir)
        return n;
    const int yon = dx < 0.0 ? 1 : -1;
    const bool yeterli = std::abs(dx) > genislik * DEGISTIR_YOL_ORANI || std::abs(vx) > DEGISTIR_HIZI;
    return (yeterli && degistirilebilir(yon)) ? Niyet::Degistir : Niyet::Iptal;
}

}  // namespace kabuk::hareket
