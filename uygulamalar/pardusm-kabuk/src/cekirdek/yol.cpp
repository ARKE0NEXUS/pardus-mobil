#include "yol.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cmath>
#include <optional>

namespace kabuk::yol {

namespace {

constexpr double PI = 3.14159265358979323846;

class Okuyucu
{
public:
    explicit Okuyucu(const std::string &d) : d_(d) {}

    void bosluk()
    {
        while (i_ < d_.size() && (std::isspace(static_cast<unsigned char>(d_[i_])) || d_[i_] == ','))
            ++i_;
    }
    bool bitti()
    {
        bosluk();
        return i_ >= d_.size();
    }
    bool komut_mu()
    {
        bosluk();
        return i_ < d_.size() && std::isalpha(static_cast<unsigned char>(d_[i_])) && d_[i_] != 'e' &&
               d_[i_] != 'E';
    }
    char komut() { return d_[i_++]; }

    std::optional<double> sayi()
    {
        bosluk();
        const std::size_t bas = i_;
        if (i_ < d_.size() && (d_[i_] == '+' || d_[i_] == '-'))
            ++i_;
        bool rakam = false, nokta = false;
        while (i_ < d_.size()) {
            const char c = d_[i_];
            if (std::isdigit(static_cast<unsigned char>(c))) {
                rakam = true;
            } else if (c == '.' && !nokta) {
                nokta = true;
            } else {
                break;
            }
            ++i_;
        }
        if (!rakam) {
            i_ = bas;
            return std::nullopt;
        }
        if (i_ < d_.size() && (d_[i_] == 'e' || d_[i_] == 'E')) {
            std::size_t j = i_ + 1;
            if (j < d_.size() && (d_[j] == '+' || d_[j] == '-'))
                ++j;
            if (j < d_.size() && std::isdigit(static_cast<unsigned char>(d_[j]))) {
                while (j < d_.size() && std::isdigit(static_cast<unsigned char>(d_[j])))
                    ++j;
                i_ = j;
            }
        }
        // Yerelden (LC_NUMERIC=tr_TR.UTF-8) bağımsız ondalık ayrıştırma (std::from_chars '+' almaz)
        const std::size_t say_bas = d_[bas] == '+' ? bas + 1 : bas;
        double deger = 0.0;
        const auto [son, hata] = std::from_chars(d_.data() + say_bas, d_.data() + i_, deger);
        if (hata != std::errc{} || son != d_.data() + i_) {
            i_ = bas;
            return std::nullopt;
        }
        return deger;
    }

    // Yay bayrağı: tek '0' ya da '1' (ayraçsız yazılabilir: "a3 3 0 1 1-6 0")
    std::optional<bool> bayrak()
    {
        bosluk();
        if (i_ < d_.size() && (d_[i_] == '0' || d_[i_] == '1'))
            return d_[i_++] == '1';
        return std::nullopt;
    }

private:
    const std::string &d_;
    std::size_t i_ = 0;
};

double aci(double ux, double uy, double vx, double vy)
{
    return std::atan2(ux * vy - uy * vx, ux * vx + uy * vy);
}

// SVG eliptik yayı (uç nokta biçimi) kübik Bézier parçalarına çevirir.
void yay(const Nokta &p0, double rx, double ry, double derece, bool buyuk, bool saat_yonu, const Nokta &p1,
         std::vector<Parca> &o)
{
    if (p0.x == p1.x && p0.y == p1.y)
        return;
    rx = std::abs(rx);
    ry = std::abs(ry);
    if (rx == 0.0 || ry == 0.0) {
        o.push_back({Parca::Cizgi, p1, {}, {}});
        return;
    }
    const double phi = derece * PI / 180.0, cs = std::cos(phi), sn = std::sin(phi);
    const double dx2 = (p0.x - p1.x) / 2.0, dy2 = (p0.y - p1.y) / 2.0;
    const double x1 = cs * dx2 + sn * dy2, y1 = -sn * dx2 + cs * dy2;
    const double l = (x1 * x1) / (rx * rx) + (y1 * y1) / (ry * ry);
    if (l > 1.0) {
        rx *= std::sqrt(l);
        ry *= std::sqrt(l);
    }
    const double pay = rx * rx * ry * ry - rx * rx * y1 * y1 - ry * ry * x1 * x1;
    const double payda = rx * rx * y1 * y1 + ry * ry * x1 * x1;
    double k = payda == 0.0 ? 0.0 : std::sqrt(std::max(0.0, pay / payda));
    if (buyuk == saat_yonu)
        k = -k;
    const double cxp = k * rx * y1 / ry, cyp = -k * ry * x1 / rx;
    const double cx = cs * cxp - sn * cyp + (p0.x + p1.x) / 2.0;
    const double cy = sn * cxp + cs * cyp + (p0.y + p1.y) / 2.0;
    const double t1 = aci(1.0, 0.0, (x1 - cxp) / rx, (y1 - cyp) / ry);
    double dt = aci((x1 - cxp) / rx, (y1 - cyp) / ry, (-x1 - cxp) / rx, (-y1 - cyp) / ry);
    if (!saat_yonu && dt > 0)
        dt -= 2 * PI;
    else if (saat_yonu && dt < 0)
        dt += 2 * PI;

    const int n = std::max(1, static_cast<int>(std::ceil(std::abs(dt) / (PI / 2) - 1e-9)));
    const double d = dt / n, t = 4.0 / 3.0 * std::tan(d / 4.0);
    auto eslem = [&](double x, double y) { return Nokta{cx + rx * x * cs - ry * y * sn, cy + rx * x * sn + ry * y * cs}; };
    for (int i = 0; i < n; ++i) {
        const double a1 = t1 + i * d, a2 = a1 + d;
        const Nokta k1 = eslem(std::cos(a1) - t * std::sin(a1), std::sin(a1) + t * std::cos(a1));
        const Nokta k2 = eslem(std::cos(a2) + t * std::sin(a2), std::sin(a2) - t * std::cos(a2));
        const Nokta son = (i == n - 1) ? p1 : eslem(std::cos(a2), std::sin(a2));
        o.push_back({Parca::Egri, k1, k2, son});
    }
}

}  // namespace

std::vector<Parca> coz(const std::string &d)
{
    std::vector<Parca> o;
    Okuyucu r(d);
    Nokta su, bas, son_k;  // şimdiki nokta, alt yolun başı, son denetim noktası
    char onceki = 0;
    char k = 0;
    while (!r.bitti()) {
        if (r.komut_mu())
            k = r.komut();
        else if (k == 0)
            return {};
        const bool goreli = std::islower(static_cast<unsigned char>(k));
        const double ox = goreli ? su.x : 0.0, oy = goreli ? su.y : 0.0;
        auto iki = [&](Nokta &n) {
            auto x = r.sayi();
            auto y = r.sayi();
            if (!x || !y)
                return false;
            n = {*x + ox, *y + oy};
            return true;
        };
        const char K = static_cast<char>(std::toupper(static_cast<unsigned char>(k)));
        switch (K) {
        case 'M': {
            Nokta n;
            if (!iki(n))
                return {};
            o.push_back({Parca::Tasi, n, {}, {}});
            su = bas = n;
            k = goreli ? 'l' : 'L';  // ardından gelen çiftler çizgidir
            break;
        }
        case 'L': {
            Nokta n;
            if (!iki(n))
                return {};
            o.push_back({Parca::Cizgi, n, {}, {}});
            su = n;
            break;
        }
        case 'H': {
            auto x = r.sayi();
            if (!x)
                return {};
            su.x = *x + ox;
            o.push_back({Parca::Cizgi, su, {}, {}});
            break;
        }
        case 'V': {
            auto y = r.sayi();
            if (!y)
                return {};
            su.y = *y + oy;
            o.push_back({Parca::Cizgi, su, {}, {}});
            break;
        }
        case 'C': {
            Nokta a, b, c;
            if (!iki(a) || !iki(b) || !iki(c))
                return {};
            o.push_back({Parca::Egri, a, b, c});
            son_k = b;
            su = c;
            break;
        }
        case 'S': {
            Nokta b, c;
            if (!iki(b) || !iki(c))
                return {};
            const bool yansit = onceki == 'C' || onceki == 'S';
            const Nokta a = yansit ? Nokta{2 * su.x - son_k.x, 2 * su.y - son_k.y} : su;
            o.push_back({Parca::Egri, a, b, c});
            son_k = b;
            su = c;
            break;
        }
        case 'Q':
        case 'T': {
            Nokta q, c;
            if (K == 'Q') {
                if (!iki(q) || !iki(c))
                    return {};
            } else {
                if (!iki(c))
                    return {};
                const bool yansit = onceki == 'Q' || onceki == 'T';
                q = yansit ? Nokta{2 * su.x - son_k.x, 2 * su.y - son_k.y} : su;
            }
            // İkinci dereceden → kübik
            o.push_back({Parca::Egri,
                         {su.x + 2.0 / 3.0 * (q.x - su.x), su.y + 2.0 / 3.0 * (q.y - su.y)},
                         {c.x + 2.0 / 3.0 * (q.x - c.x), c.y + 2.0 / 3.0 * (q.y - c.y)},
                         c});
            son_k = q;
            su = c;
            break;
        }
        case 'A': {
            auto rx = r.sayi(), ry = r.sayi(), der = r.sayi();
            auto buyuk = r.bayrak(), yon = r.bayrak();
            Nokta c;
            if (!rx || !ry || !der || !buyuk || !yon || !iki(c))
                return {};
            yay(su, *rx, *ry, *der, *buyuk, *yon, c, o);
            su = c;
            break;
        }
        case 'Z':
            o.push_back({Parca::Kapat, {}, {}, {}});
            su = bas;
            k = 0;  // Z argüman almaz: ardından komutsuz sayı gelirse hata
            break;
        default:
            return {};
        }
        onceki = K;
    }
    return o;
}

}  // namespace kabuk::yol
