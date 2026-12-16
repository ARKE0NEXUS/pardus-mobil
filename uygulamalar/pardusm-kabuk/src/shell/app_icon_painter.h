// Hand-crafted multi-layer vector icon compositor for Pardus Mobile app tiles and switcher cards.
#pragma once

#include <QColor>
#include <QIcon>
#include <QPixmap>
#include <QRectF>
#include <QString>

#include <string>

class QPainter;

namespace shell::icons {

// Returns true if `desktop_id` has a bespoke multi-layer vector illustration.
bool has_bespoke_icon(const std::string &desktop_id);

// Renders a crisp squircle icon face (without outer drop shadow) at `edge_px` x `edge_px`.
// Uses curated multi-layer art for shipped/core apps, full-color theme icons when available,
// alpha-verified symbolic glyphs, or a refined ceramic monogram fallback.
QPixmap render_tile_face(const std::string &desktop_id, const QString &title, const QIcon &theme_icon,
                         bool symbolic_theme, const QColor &accent, double edge_px, qreal dpr);

// Paints just the sculpted app artwork into `tile` (already sized square).
void paint_bespoke_artwork(QPainter &painter, const QRectF &tile, const std::string &desktop_id, const QString &title,
                           const QColor &accent);

}  // namespace shell::icons
