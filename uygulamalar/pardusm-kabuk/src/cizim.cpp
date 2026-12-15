#include "cizim.h"

#include "yol.h"

#include <QPainter>
#include <QPen>

#include <cmath>

namespace cizim {

namespace {
constexpr double PI = 3.14159265358979323846;
}

QPainterPath yol(const std::string &d)
{
    QPainterPath o;
    for (const auto &p : kabuk::yol::coz(d)) {
        switch (p.tur) {
        case kabuk::yol::Parca::Tasi:
            o.moveTo(p.a.x, p.a.y);
            break;
        case kabuk::yol::Parca::Cizgi:
            o.lineTo(p.a.x, p.a.y);
            break;
        case kabuk::yol::Parca::Egri:
            o.cubicTo(p.a.x, p.a.y, p.b.x, p.b.y, p.c.x, p.c.y);
            break;
        case kabuk::yol::Parca::Kapat:
            o.closeSubpath();
            break;
        }
    }
    return o;
}

QPainterPath superelips(const QRectF &r, double n)
{
    QPainterPath o;
    const double a = r.width() / 2.0, b = r.height() / 2.0;
    const QPointF m = r.center();
    constexpr int ADIM = 96;
    for (int i = 0; i < ADIM; ++i) {
        const double t = 2.0 * PI * i / ADIM;
        const double c = std::cos(t), s = std::sin(t);
        const QPointF q(m.x() + a * std::copysign(std::pow(std::abs(c), 2.0 / n), c),
                        m.y() + b * std::copysign(std::pow(std::abs(s), 2.0 / n), s));
        if (i == 0)
            o.moveTo(q);
        else
            o.lineTo(q);
    }
    o.closeSubpath();
    return o;
}

void glif(QPainter &p, const std::string &d, const QRectF &alan, const QColor &renk, double kalinlik)
{
    const QPainterPath y = yol(d);
    if (y.isEmpty())
        return;
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.translate(alan.topLeft());
    p.scale(alan.width() / 24.0, alan.height() / 24.0);
    QPen kalem(renk, kalinlik, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(kalem);
    p.setBrush(Qt::NoBrush);
    p.drawPath(y);
    p.restore();
}

QPixmap glif_resmi(const std::string &d, int boy, qreal dpr, const QColor &renk)
{
    QPixmap px(QSize(boy, boy) * dpr);
    px.setDevicePixelRatio(dpr);
    px.fill(Qt::transparent);
    QPainter p(&px);
    glif(p, d, QRectF(0, 0, boy, boy), renk);
    return px;
}

QPixmap renkle(const QPixmap &kaynak, const QColor &renk)
{
    if (kaynak.isNull())
        return {};
    QPixmap o(kaynak.size());
    o.setDevicePixelRatio(kaynak.devicePixelRatio());
    o.fill(Qt::transparent);
    QPainter p(&o);
    p.drawPixmap(0, 0, kaynak);
    p.setCompositionMode(QPainter::CompositionMode_SourceIn);
    p.fillRect(QRectF(QPointF(0, 0), QSizeF(o.size()) / o.devicePixelRatio()), renk);
    return o;
}

void golge(QPainter &p, const QRectF &r, double kayma, int katman, int alfa)
{
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    for (int i = katman; i >= 1; --i) {
        const double g = i * 0.9;
        p.setBrush(QColor(0, 0, 0, alfa));
        p.drawPath(superelips(r.adjusted(-g, -g + kayma, g, g + kayma)));
    }
    p.restore();
}

}  // namespace cizim
