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

// Superellipse ("squircle", |x|^n + |y|^n = 1) matching smooth mobile icon geometry.
QPainterPath squircle_path(const QRectF &rect, double exponent = 4.6);

// Crisp circular glass medallion geometry for Pardus Mobile app medallions.
QPainterPath medallion_path(const QRectF &rect);

// Scales a 24x24 SVG path into `rect` and strokes it (optionally filling interior shapes first).
void draw_glyph(QPainter &painter, const std::string &d, const QRectF &rect, const QColor &color,
                double stroke_width = 1.9, const QColor &fill = Qt::transparent);

// Renders a crisp HiDPI pixmap from a 24x24 SVG path.
QPixmap glyph_pixmap(const std::string &d, int size_px, qreal dpr, const QColor &color);

// Builds a multi-scale QIcon (1x, 2x, 3x) from a 24x24 SVG path.
QIcon glyph_icon(const char *d, int size_px, const QColor &color);

// Tints every opaque pixel of `source` with `color` (for symbolic theme icons).
QPixmap tint_pixmap(const QPixmap &source, const QColor &color);

// Draws a soft layered ambient shadow below a squircle badge.
void draw_soft_shadow(QPainter &painter, const QRectF &rect, double offset = 4.0, int layers = 7, int alpha = 9,
                      const QColor &tint = QColor(0x10, 0x24, 0x30));

// Paints the signature "Aegean Silk & Daylight Porcelain" layered wallpaper without harsh horizontal seams.
void paint_daylight_wallpaper(QPainter &painter, const QSizeF &size, bool lock_mode = false);

// Paints a sub-rectangle slice of a shared virtual full-screen wallpaper so adjacent
// layer-shell surfaces (StatusBar, HomeScreen, NavBar) share a seamless continuous gradient.
void paint_wallpaper_slice(QPainter &painter, const QSizeF &screen_size, const QRectF &slice, bool lock_mode = false);

// Computes a deterministic virtual full-screen wallpaper canvas size from surface width and screen geometry.
QSizeF virtual_wallpaper_size(double width_px, const QSizeF &hint_size);

}  // namespace shell::gfx
