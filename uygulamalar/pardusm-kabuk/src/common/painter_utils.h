// Shared Qt Widgets 2D drawing helpers built on QPainter.
#pragma once

#include <QColor>
#include <QIcon>
#include <QPainterPath>
#include <QPixmap>
#include <QRectF>

#include <string>

class QPainter;

namespace shell::gfx {

// Converts an SVG path `d` string (24x24 viewport) to QPainterPath, or empty on parse failure.
QPainterPath svg_to_painter_path(const std::string &d);

// Superellipse ("squircle", |x|^n + |y|^n = 1) matching adaptive mobile icon geometry.
QPainterPath squircle_path(const QRectF &rect, double exponent = 5.0);

// Scales a 24x24 SVG path into `rect` and strokes it with round caps/joins.
void draw_glyph(QPainter &painter, const std::string &d, const QRectF &rect, const QColor &color,
                double stroke_width = 1.8);

// Renders a crisp HiDPI pixmap from a 24x24 SVG path.
QPixmap glyph_pixmap(const std::string &d, int size_px, qreal dpr, const QColor &color);

// Builds a multi-scale QIcon (1x, 2x, 3x) from a 24x24 SVG path.
QIcon glyph_icon(const char *d, int size_px, const QColor &color);

// Tints every opaque pixel of `source` with `color` (for symbolic theme icons).
QPixmap tint_pixmap(const QPixmap &source, const QColor &color);

// Draws a soft layered drop shadow below a squircle badge.
void draw_soft_shadow(QPainter &painter, const QRectF &rect, double offset = 4.0, int layers = 7, int alpha = 11);

}  // namespace shell::gfx
