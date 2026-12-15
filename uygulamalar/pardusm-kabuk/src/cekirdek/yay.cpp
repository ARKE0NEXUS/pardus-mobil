#include "yay.h"

#include <algorithm>
#include <cmath>

namespace kabuk {

namespace {
// Alt adım sıklığı (Hz) ve en uzun kare (sn): uygulama takılırsa sıçrama olmasın.
constexpr double ALT_ADIM_HZ = 240.0;
constexpr double EN_UZUN_KARE = 0.05;
}  // namespace

bool Yay::ilerlet(Deger &d, double dt, double esik) const
{
    dt = std::clamp(dt, 0.0, EN_UZUN_KARE);
    const double c = 2.0 * std::sqrt(sertlik) * sonum;
    const int n = std::max(1, static_cast<int>(std::ceil(dt * ALT_ADIM_HZ)));
    const double h = dt / n;
    for (int i = 0; i < n; ++i) {
        d.hiz += (sertlik * (d.hedef - d.konum) - c * d.hiz) * h;
        d.konum += d.hiz * h;
    }
    if (std::abs(d.hedef - d.konum) < esik && std::abs(d.hiz) < esik * 10.0) {
        d.konum = d.hedef;
        d.hiz = 0.0;
        return true;
    }
    return false;
}

}  // namespace kabuk
