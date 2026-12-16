#include "common/painter_utils.h"

#include "core/svg_path.h"

#include <QPainter>
#include <QPen>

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

void draw_glyph(QPainter &painter, const std::string &d, const QRectF &rect, const QColor &color, double stroke_width)
{
    const QPainterPath path = svg_to_painter_path(d);
    if (path.isEmpty())
        return;
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);
    painter.translate(rect.topLeft());
    painter.scale(rect.width() / 24.0, rect.height() / 24.0);
    const QPen pen(color, stroke_width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    painter.setPen(pen);
    painter.setBrush(Qt::NoBrush);
    painter.drawPath(path);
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

void draw_soft_shadow(QPainter &painter, const QRectF &rect, double offset, int layers, int alpha)
{
    painter.save();
    painter.setPen(Qt::NoPen);
    for (int i = layers; i >= 1; --i) {
        const double expand = static_cast<double>(i) * 1.1;
        painter.setBrush(QColor(0, 0, 0, alpha));
        painter.drawPath(squircle_path(rect.adjusted(-expand, offset - expand, expand, offset + expand)));
    }
    painter.restore();
}

}  // namespace shell::gfx
