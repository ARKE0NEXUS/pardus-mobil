#include "common/painter_utils.h"

#include "core/svg_path.h"

#include <QLinearGradient>
#include <QPainter>
#include <QPen>
#include <QRadialGradient>

#include <cmath>

namespace shell::gfx {

namespace {
constexpr double PI = 3.14159265358979323846;
}

QPainterPath svg_to_painter_path(const std::string &d)
{
    QPainterPath path;
    for (const auto &seg : shell::svg::parse(d)) {
        switch (seg.type) {
        case shell::svg::Segment::Move:
            path.moveTo(seg.a.x, seg.a.y);
            break;
        case shell::svg::Segment::Line:
            path.lineTo(seg.a.x, seg.a.y);
            break;
        case shell::svg::Segment::Curve:
            path.cubicTo(seg.a.x, seg.a.y, seg.b.x, seg.b.y, seg.c.x, seg.c.y);
            break;
        case shell::svg::Segment::Close:
            path.closeSubpath();
            break;
        }
    }
    return path;
}

QPainterPath squircle_path(const QRectF &rect, double exponent)
{
    QPainterPath path;
    const double a = rect.width() / 2.0;
    const double b = rect.height() / 2.0;
    const QPointF center = rect.center();
    constexpr int STEPS = 96;
    for (int i = 0; i < STEPS; ++i) {
        const double t = 2.0 * PI * i / STEPS;
        const double cs = std::cos(t);
        const double sn = std::sin(t);
        const QPointF pt(center.x() + a * std::copysign(std::pow(std::abs(cs), 2.0 / exponent), cs),
                         center.y() + b * std::copysign(std::pow(std::abs(sn), 2.0 / exponent), sn));
        if (i == 0)
            path.moveTo(pt);
        else
            path.lineTo(pt);
    }
    path.closeSubpath();
    return path;
}

QPainterPath medallion_path(const QRectF &rect)
{
    QPainterPath path;
    path.addEllipse(rect);
    return path;
}

void draw_glyph(QPainter &painter, const std::string &d, const QRectF &rect, const QColor &color, double stroke_width,
                const QColor &fill)
{
    const QPainterPath path = svg_to_painter_path(d);
    if (path.isEmpty())
        return;
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);
    painter.translate(rect.topLeft());
    painter.scale(rect.width() / 24.0, rect.height() / 24.0);
    if (fill.alpha() > 0) {
        painter.setPen(Qt::NoPen);
        painter.setBrush(fill);
        painter.drawPath(path);
    }
    if (color.alpha() > 0 && stroke_width > 0.0) {
        const QPen pen(color, stroke_width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
        painter.setPen(pen);
        painter.setBrush(Qt::NoBrush);
        painter.drawPath(path);
    }
    painter.restore();
}

QPixmap glyph_pixmap(const std::string &d, int size_px, qreal dpr, const QColor &color)
{
    QPixmap pixmap((QSizeF(size_px, size_px) * dpr).toSize());
    pixmap.setDevicePixelRatio(dpr);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    draw_glyph(painter, d, QRectF(0, 0, size_px, size_px), color);
    return pixmap;
}

QIcon glyph_icon(const char *d, int size_px, const QColor &color)
{
    QIcon icon;
    for (const qreal dpr : {1.0, 2.0, 3.0})
        icon.addPixmap(glyph_pixmap(d, size_px, dpr, color));
    return icon;
}

QPixmap tint_pixmap(const QPixmap &source, const QColor &color)
{
    if (source.isNull())
        return {};
    QPixmap out(source.size());
    out.setDevicePixelRatio(source.devicePixelRatio());
    out.fill(Qt::transparent);
    QPainter painter(&out);
    painter.drawPixmap(0, 0, source);
    painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
    painter.fillRect(QRectF(QPointF(0, 0), QSizeF(out.size()) / out.devicePixelRatio()), color);
    return out;
}

void draw_soft_shadow(QPainter &painter, const QRectF &rect, double offset, int layers, int alpha, const QColor &tint)
{
    painter.save();
    painter.setPen(Qt::NoPen);
    for (int i = layers; i >= 1; --i) {
        const double expand = static_cast<double>(i) * 0.85;
        painter.setBrush(QColor(tint.red(), tint.green(), tint.blue(), alpha));
        painter.drawPath(medallion_path(rect.adjusted(-expand, offset - expand * 0.55, expand, offset + expand)));
    }
    painter.restore();
}

QSizeF virtual_wallpaper_size(double width_px, const QSizeF &hint_size)
{
    const double w = std::max(1.0, width_px);
    if (hint_size.width() > 0.0 && hint_size.height() > 0.0 && std::abs(hint_size.width() - w) < 2.0)
        return {w, std::max(w * 0.5, hint_size.height())};
    if (w > 600.0)
        return {w, std::max(480.0, w * (9.0 / 16.0))};
    return {w, std::max(720.0, w * (20.0 / 9.0))};
}

void paint_wallpaper_slice(QPainter &painter, const QSizeF &screen_size, const QRectF &slice, bool lock_mode)
{
    const double w = std::max(1.0, screen_size.width());
    const double h = std::max(1.0, screen_size.height());
    const QRectF full(0.0, 0.0, w, h);

    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setClipRect(QRectF(0.0, 0.0, slice.width(), slice.height()));
    painter.translate(-slice.topLeft());

    // Luminous Pardus Horizon Prism & Glacier Pearl Wallpaper (distinct geometric elegance)
    QLinearGradient sky(0.0, 0.0, w * 0.4, h);
    if (lock_mode) {
        sky.setColorAt(0.0, QColor(0xD8, 0xEC, 0xFC));
        sky.setColorAt(0.45, QColor(0xB8, 0xDC, 0xFA));
        sky.setColorAt(1.0, QColor(0xEF, 0xF5, 0xFC));
    } else {
        sky.setColorAt(0.0, QColor(0xE8, 0xF3, 0xFD));
        sky.setColorAt(0.45, QColor(0xCB, 0xE5, 0xFB));
        sky.setColorAt(1.0, QColor(0xF4, 0xF8, 0xFD));
    }
    painter.fillRect(full, sky);

    // Asymmetric diagonal azure & turquoise aurora prism bands (original geometric identity)
    QRadialGradient azure(QPointF(0.0, 0.0), 1.0);
    azure.setColorAt(0.0, QColor(0x0E, 0xA5, 0xE9, lock_mode ? 130 : 145));
    azure.setColorAt(0.55, QColor(0x38, 0xBD, 0xF8, 68));
    azure.setColorAt(1.0, QColor(0xFF, 0xFF, 0xFF, 0));
    QBrush b_az(azure);
    QTransform xf_az = QTransform::fromTranslate(0.84 * w, 0.22 * h);
    xf_az.scale(0.95 * w, 0.46 * h);
    b_az.setTransform(xf_az);
    painter.fillRect(full, b_az);

    QRadialGradient turquoise(QPointF(0.0, 0.0), 1.0);
    turquoise.setColorAt(0.0, QColor(0x14, 0xB8, 0xA6, lock_mode ? 78 : 88));
    turquoise.setColorAt(0.65, QColor(0x99, 0xF6, 0xE4, 34));
    turquoise.setColorAt(1.0, QColor(0xFF, 0xFF, 0xFF, 0));
    QBrush b_tq(turquoise);
    QTransform xf_tq = QTransform::fromTranslate(0.14 * w, 0.42 * h);
    xf_tq.scale(0.88 * w, 0.36 * h);
    b_tq.setTransform(xf_tq);
    painter.fillRect(full, b_tq);

    // Soft warm champagne sunlight bloom toward lower horizon
    QRadialGradient horizon(QPointF(0.0, 0.0), 1.0);
    horizon.setColorAt(0.0, QColor(0xFE, 0xF3, 0xC7, lock_mode ? 115 : 135));
    horizon.setColorAt(0.65, QColor(0xF8, 0xFA, 0xFC, 80));
    horizon.setColorAt(1.0, QColor(0xFF, 0xFF, 0xFF, 0));
    QBrush b_sun(horizon);
    QTransform xf_sun = QTransform::fromTranslate(0.20 * w, 0.78 * h);
    xf_sun.scale(0.95 * w, 0.35 * h);
    b_sun.setTransform(xf_sun);
    painter.fillRect(full, b_sun);

    // Sleek crisp translucent geometric faceted planes (distinct from round waves)
    QPainterPath prism1(QPointF(0.0, h * (lock_mode ? 0.34 : 0.31)));
    prism1.lineTo(w * 0.56, h * (lock_mode ? 0.25 : 0.22));
    prism1.lineTo(w, h * (lock_mode ? 0.38 : 0.35));
    prism1.lineTo(w, h);
    prism1.lineTo(0.0, h);
    prism1.closeSubpath();
    QLinearGradient p1g(0.0, h * 0.22, w, h * 0.85);
    p1g.setColorAt(0.0, QColor(0x02, 0x84, 0xC7, lock_mode ? 42 : 48));
    p1g.setColorAt(1.0, QColor(0xBA, 0xE6, 0xFD, 36));
    painter.setPen(Qt::NoPen);
    painter.setBrush(p1g);
    painter.drawPath(prism1);
    painter.setPen(QPen(QColor(255, 255, 255, 165), 1.3));
    painter.drawLine(QPointF(0.0, h * (lock_mode ? 0.34 : 0.31)), QPointF(w * 0.56, h * (lock_mode ? 0.25 : 0.22)));
    painter.drawLine(QPointF(w * 0.56, h * (lock_mode ? 0.25 : 0.22)), QPointF(w, h * (lock_mode ? 0.38 : 0.35)));

    QPainterPath prism2(QPointF(0.0, h * 0.59));
    prism2.lineTo(w * 0.38, h * 0.67);
    prism2.lineTo(w, h * 0.54);
    prism2.lineTo(w, h);
    prism2.lineTo(0.0, h);
    prism2.closeSubpath();
    QLinearGradient p2g(0.0, h * 0.54, 0.0, h);
    p2g.setColorAt(0.0, QColor(255, 255, 255, 138));
    p2g.setColorAt(1.0, QColor(0xEC, 0xF5, 0xFF, 165));
    painter.setPen(Qt::NoPen);
    painter.setBrush(p2g);
    painter.drawPath(prism2);
    painter.setPen(QPen(QColor(255, 255, 255, 210), 1.4));
    painter.drawLine(QPointF(0.0, h * 0.59), QPointF(w * 0.38, h * 0.67));
    painter.drawLine(QPointF(w * 0.38, h * 0.67), QPointF(w, h * 0.54));

    QPainterPath prism3(QPointF(0.0, h * (lock_mode ? 0.72 : 0.75)));
    prism3.lineTo(w * 0.65, h * 0.82);
    prism3.lineTo(w, h * 0.74);
    prism3.lineTo(w, h);
    prism3.lineTo(0.0, h);
    prism3.closeSubpath();
    QLinearGradient p3g(0.0, h * 0.72, 0.0, h);
    p3g.setColorAt(0.0, QColor(255, 255, 255, 168));
    p3g.setColorAt(1.0, QColor(0xF4, 0xF8, 0xFD, 245));
    painter.setPen(Qt::NoPen);
    painter.setBrush(p3g);
    painter.drawPath(prism3);
    painter.setPen(QPen(QColor(255, 255, 255, 235), 1.5));
    painter.drawLine(QPointF(0.0, h * (lock_mode ? 0.72 : 0.75)), QPointF(w * 0.65, h * 0.82));
    painter.drawLine(QPointF(w * 0.65, h * 0.82), QPointF(w, h * 0.74));

    painter.restore();
}

void paint_daylight_wallpaper(QPainter &painter, const QSizeF &size, bool lock_mode)
{
    paint_wallpaper_slice(painter, size, QRectF(QPointF(0.0, 0.0), size), lock_mode);
}

}  // namespace shell::gfx
