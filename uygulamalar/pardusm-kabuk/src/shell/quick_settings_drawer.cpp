#include "shell/quick_settings_drawer.h"

#include "common/log.h"
#include "common/painter_utils.h"
#include "common/theme.h"
#include "common/translator.h"
#include "core/layout_catalog.h"
#include "platform/bluetooth_manager.h"
#include "platform/system_controls.h"
#include "platform/wifi_manager.h"
#include "shell/bluetooth_panel.h"
#include "shell/camera_panel.h"
#include "shell/wifi_panel.h"

#include <QAction>
#include <QDate>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QLinearGradient>
#include <QLocale>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QScrollArea>
#include <QScroller>
#include <QSignalBlocker>
#include <QSlider>
#include <QStackedWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>

namespace {

enum class QuickArt : std::uint8_t {
    Wifi,
    Mobile,
    Bluetooth,
    Airplane,
    Dnd,
    Torch,
    Theme,
    Hotspot,
    CameraQr,
    Lock,
    Brightness,
    Volume,
    Prev,
    Play,
    Next,
    Cog,
    Clear,
};

// High-craft solid/layered vector glyphs inside a 24x24 unit coordinate box.
void draw_quick_art(QPainter &p, QuickArt art, const QRectF &box, const QColor &fg, bool active = false)
{
    p.save();
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    p.translate(box.topLeft());
    p.scale(box.width() / 24.0, box.height() / 24.0);

    switch (art) {
    case QuickArt::Wifi: {
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(fg, 2.2, Qt::SolidLine, Qt::RoundCap));
        p.drawArc(QRectF(2.5, 5.5, 19.0, 19.0), 42 * 16, 96 * 16);
        p.drawArc(QRectF(5.5, 9.0, 13.0, 13.0), 40 * 16, 100 * 16);
        p.drawArc(QRectF(8.6, 12.6, 6.8, 6.8), 35 * 16, 110 * 16);
        p.setPen(Qt::NoPen);
        p.setBrush(fg);
        p.drawEllipse(QPointF(12.0, 18.2), 1.75, 1.75);
        break;
    }
    case QuickArt::Mobile: {
        p.setPen(Qt::NoPen);
        p.setBrush(fg);
        constexpr std::array<double, 4> bars = {6.0, 9.5, 13.0, 16.5};
        for (int i = 0; i < 4; ++i) {
            const double h = bars[static_cast<std::size_t>(i)];
            p.drawRoundedRect(QRectF(3.5 + i * 4.7, 20.0 - h, 2.9, h), 1.45, 1.45);
        }
        break;
    }
    case QuickArt::Bluetooth: {
        QPainterPath path;
        path.moveTo(7.5, 7.5);
        path.lineTo(16.5, 16.0);
        path.lineTo(12.0, 20.5);
        path.lineTo(12.0, 3.5);
        path.lineTo(16.5, 8.0);
        path.lineTo(7.5, 16.5);
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(fg, 2.25, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPath(path);
        break;
    }
    case QuickArt::Airplane: {
        p.save();
        p.translate(12.0, 12.0);
        p.rotate(-42.0);
        QPainterPath jet;
        jet.moveTo(0.0, -9.2);
        jet.cubicTo(1.5, -9.2, 2.1, -6.5, 2.1, -2.5);
        jet.lineTo(9.2, 2.2);
        jet.lineTo(9.2, 4.4);
        jet.lineTo(2.0, 2.3);
        jet.lineTo(1.6, 6.2);
        jet.lineTo(4.6, 8.2);
        jet.lineTo(4.6, 9.6);
        jet.lineTo(0.0, 8.6);
        jet.lineTo(-4.6, 9.6);
        jet.lineTo(-4.6, 8.2);
        jet.lineTo(-1.6, 6.2);
        jet.lineTo(-2.0, 2.3);
        jet.lineTo(-9.2, 4.4);
        jet.lineTo(-9.2, 2.2);
        jet.lineTo(-2.1, -2.5);
        jet.cubicTo(-2.1, -6.5, -1.5, -9.2, 0.0, -9.2);
        jet.closeSubpath();
        p.setPen(Qt::NoPen);
        p.setBrush(fg);
        p.drawPath(jet);
        p.restore();
        break;
    }
    case QuickArt::Dnd: {
        QPainterPath outer;
        outer.addEllipse(QPointF(11.6, 12.5), 7.4, 7.4);
        QPainterPath cut;
        cut.addEllipse(QPointF(15.2, 9.2), 6.2, 6.2);
        p.setPen(Qt::NoPen);
        p.setBrush(fg);
        p.drawPath(outer.subtracted(cut));
        p.drawEllipse(QPointF(17.8, 5.2), 1.3, 1.3);
        p.drawEllipse(QPointF(19.5, 8.8), 0.9, 0.9);
        break;
    }
    case QuickArt::Torch: {
        p.setPen(Qt::NoPen);
        p.setBrush(fg);
        if (active) {
            QColor beam(fg);
            beam.setAlpha(95);
            QPainterPath rays;
            rays.moveTo(8.5, 6.5);
            rays.lineTo(6.2, 2.4);
            rays.lineTo(17.8, 2.4);
            rays.lineTo(15.5, 6.5);
            rays.closeSubpath();
            p.setBrush(beam);
            p.drawPath(rays);
            p.setBrush(fg);
        }
        QPainterPath torch;
        torch.moveTo(7.4, 7.0);
        torch.lineTo(16.6, 7.0);
        torch.lineTo(14.3, 11.2);
        torch.lineTo(14.3, 19.8);
        torch.cubicTo(14.3, 20.6, 13.7, 21.2, 12.9, 21.2);
        torch.lineTo(11.1, 21.2);
        torch.cubicTo(10.3, 21.2, 9.7, 20.6, 9.7, 19.8);
        torch.lineTo(9.7, 11.2);
        torch.closeSubpath();
        p.drawPath(torch);
        QColor notch(fg.lightness() > 140 ? QColor(0x00, 0x7A, 0xFF) : Qt::white);
        p.setBrush(notch);
        p.drawRoundedRect(QRectF(11.0, 13.2, 2.0, 3.2), 1.0, 1.0);
        break;
    }
    case QuickArt::Theme: {
        p.setPen(QPen(fg, 2.0));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(QPointF(12.0, 12.0), 7.6, 7.6);
        QPainterPath half;
        half.moveTo(12.0, 4.4);
        half.arcTo(QRectF(4.4, 4.4, 15.2, 15.2), 90.0, 180.0);
        half.closeSubpath();
        p.setPen(Qt::NoPen);
        p.setBrush(fg);
        p.drawPath(half);
        break;
    }
    case QuickArt::Hotspot: {
        p.setPen(Qt::NoPen);
        p.setBrush(fg);
        p.drawEllipse(QPointF(12.0, 12.5), 2.1, 2.1);
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(fg, 2.1, Qt::SolidLine, Qt::RoundCap));
        p.drawArc(QRectF(7.2, 7.7, 9.6, 9.6), 130 * 16, 100 * 16);
        p.drawArc(QRectF(7.2, 7.7, 9.6, 9.6), -50 * 16, 100 * 16);
        p.drawArc(QRectF(3.6, 4.1, 16.8, 16.8), 135 * 16, 90 * 16);
        p.drawArc(QRectF(3.6, 4.1, 16.8, 16.8), -45 * 16, 90 * 16);
        break;
    }
    case QuickArt::CameraQr: {
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(fg, 2.1, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPolyline(QPolygonF({{4.0, 8.0}, {4.0, 4.5}, {7.5, 4.5}}));
        p.drawPolyline(QPolygonF({{16.5, 4.5}, {20.0, 4.5}, {20.0, 8.0}}));
        p.drawPolyline(QPolygonF({{4.0, 16.0}, {4.0, 19.5}, {7.5, 19.5}}));
        p.drawPolyline(QPolygonF({{16.5, 19.5}, {20.0, 19.5}, {20.0, 16.0}}));
        p.setPen(Qt::NoPen);
        p.setBrush(fg);
        p.drawRoundedRect(QRectF(7.8, 7.8, 3.4, 3.4), 0.8, 0.8);
        p.drawRoundedRect(QRectF(12.8, 7.8, 3.4, 3.4), 0.8, 0.8);
        p.drawRoundedRect(QRectF(7.8, 12.8, 3.4, 3.4), 0.8, 0.8);
        p.drawRoundedRect(QRectF(13.2, 13.2, 2.6, 2.6), 0.6, 0.6);
        break;
    }
    case QuickArt::Lock: {
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(fg, 2.2, Qt::SolidLine, Qt::RoundCap));
        p.drawArc(QRectF(7.8, 3.6, 8.4, 8.4), 0, 180 * 16);
        p.drawLine(QPointF(7.8, 7.8), QPointF(7.8, 10.6));
        p.drawLine(QPointF(16.2, 7.8), QPointF(16.2, 10.6));
        QPainterPath body;
        body.addRoundedRect(QRectF(5.5, 10.2, 13.0, 10.0), 3.0, 3.0);
        QPainterPath hole;
        hole.addEllipse(QPointF(12.0, 15.2), 1.4, 1.4);
        p.setPen(Qt::NoPen);
        p.setBrush(fg);
        p.drawPath(body.subtracted(hole));
        break;
    }
    case QuickArt::Brightness: {
        p.setPen(Qt::NoPen);
        p.setBrush(fg);
        p.drawEllipse(QPointF(12.0, 12.0), 4.2, 4.2);
        p.setPen(QPen(fg, 2.1, Qt::SolidLine, Qt::RoundCap));
        for (int i = 0; i < 8; ++i) {
            const double ang = i * 0.7853981634;
            p.drawLine(QPointF(12.0 + 6.4 * std::cos(ang), 12.0 + 6.4 * std::sin(ang)),
                       QPointF(12.0 + 9.2 * std::cos(ang), 12.0 + 9.2 * std::sin(ang)));
        }
        break;
    }
    case QuickArt::Volume: {
        QPainterPath spk;
        spk.moveTo(4.0, 9.5);
        spk.lineTo(8.0, 9.5);
        spk.lineTo(13.2, 5.2);
        spk.lineTo(13.2, 18.8);
        spk.lineTo(8.0, 14.5);
        spk.lineTo(4.0, 14.5);
        spk.closeSubpath();
        p.setPen(Qt::NoPen);
        p.setBrush(fg);
        p.drawPath(spk);
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(fg, 2.0, Qt::SolidLine, Qt::RoundCap));
        p.drawArc(QRectF(12.2, 7.8, 5.8, 8.4), -48 * 16, 96 * 16);
        p.drawArc(QRectF(13.2, 5.0, 8.6, 14.0), -52 * 16, 104 * 16);
        break;
    }
    case QuickArt::Prev: {
        p.setPen(Qt::NoPen);
        p.setBrush(fg);
        p.drawRoundedRect(QRectF(5.5, 6.5, 2.3, 11.0), 1.1, 1.1);
        QPainterPath tri;
        tri.moveTo(18.0, 6.5);
        tri.lineTo(9.2, 12.0);
        tri.lineTo(18.0, 17.5);
        tri.closeSubpath();
        p.drawPath(tri);
        break;
    }
    case QuickArt::Play: {
        p.setPen(Qt::NoPen);
        p.setBrush(fg);
        QPainterPath tri;
        tri.moveTo(8.0, 5.5);
        tri.lineTo(18.5, 12.0);
        tri.lineTo(8.0, 18.5);
        tri.closeSubpath();
        p.drawPath(tri);
        break;
    }
    case QuickArt::Next: {
        p.setPen(Qt::NoPen);
        p.setBrush(fg);
        p.drawRoundedRect(QRectF(16.2, 6.5, 2.3, 11.0), 1.1, 1.1);
        QPainterPath tri;
        tri.moveTo(6.0, 6.5);
        tri.lineTo(14.8, 12.0);
        tri.lineTo(6.0, 17.5);
        tri.closeSubpath();
        p.drawPath(tri);
        break;
    }
    case QuickArt::Cog: {
        QPainterPath outer;
        outer.setFillRule(Qt::WindingFill);
        outer.addEllipse(QPointF(12.0, 12.0), 6.2, 6.2);
        for (int i = 0; i < 8; ++i) {
            const double ang = i * 45.0;
            QTransform tr;
            tr.translate(12.0, 12.0);
            tr.rotate(ang);
            QPainterPath tooth;
            tooth.addRoundedRect(QRectF(-1.55, -9.2, 3.1, 4.0), 0.9, 0.9);
            outer = outer.united(tr.map(tooth));
        }
        QPainterPath hole;
        hole.addEllipse(QPointF(12.0, 12.0), 2.7, 2.7);
        p.setPen(Qt::NoPen);
        p.setBrush(fg);
        p.drawPath(outer.subtracted(hole));
        break;
    }
    case QuickArt::Clear: {
        p.setPen(QPen(fg, 2.2, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(6.5, 6.5), QPointF(17.5, 17.5));
        p.drawLine(QPointF(17.5, 6.5), QPointF(6.5, 17.5));
        break;
    }
    }
    p.restore();
}

// Architectural 2-line Command Card (original Pardus Bento card, zero iOS/Xiaomi ovals).
class ArchitecturalToggleCard : public QPushButton
{
public:
    ArchitecturalToggleCard(const QString &title, const QString &accessible_name, QuickArt art,
                            const QColor &active_color, double height_px, QWidget *parent)
        : QPushButton(parent), title_(title), art_(art), active_color_(active_color)
    {
        setAccessibleName(accessible_name);
        setToolTip(accessible_name);
        setCursor(Qt::PointingHandCursor);
        setFixedHeight(qRound(height_px));
    }

    void set_state(bool active, const QString &subtitle)
    {
        if (active_ == active && subtitle_ == subtitle)
            return;
        active_ = active;
        subtitle_ = subtitle;
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
        const QRectF card = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -1.5);

        p.setPen(Qt::NoPen);
        p.setBrush(QColor(15, 23, 42, active_ ? 22 : 12));
        p.drawRoundedRect(card.translated(0.0, 1.5), 14.0, 14.0);

        if (active_) {
            QLinearGradient g(card.topLeft(), card.bottomRight());
            g.setColorAt(0.0, active_color_.lighter(115));
            g.setColorAt(1.0, active_color_);
            p.setPen(QPen(QColor(255, 255, 255, 110), 1.0));
            p.setBrush(isDown() ? QBrush(active_color_.darker(110)) : QBrush(g));
        } else {
            p.setPen(QPen(QColor(15, 23, 42, isEnabled() ? 18 : 10), 1.0));
            p.setBrush(QColor(255, 255, 255, isEnabled() ? (isDown() ? 248 : 232) : 165));
        }
        p.drawRoundedRect(card, 14.0, 14.0);

        const double emblem_sz = card.height() - 16.0;
        const QRectF badge(card.left() + 8.0, card.center().y() - emblem_sz / 2.0, emblem_sz, emblem_sz);
        p.setPen(Qt::NoPen);
        p.setBrush(active_ ? QColor(255, 255, 255, 52)
                           : QColor(active_color_.red(), active_color_.green(), active_color_.blue(),
                                    isEnabled() ? 26 : 12));
        p.drawRoundedRect(badge, 9.0, 9.0);

        const QColor glyph_col = !isEnabled()
                                     ? QColor(0x64, 0x74, 0x8B, 145)
                                     : (active_ ? Qt::white : active_color_);
        const double gsz = emblem_sz * 0.58;
        draw_quick_art(p, art_, QRectF(badge.center().x() - gsz / 2.0, badge.center().y() - gsz / 2.0, gsz, gsz),
                       glyph_col, active_);

        const double tx = badge.right() + 9.0;
        const double tw = card.width() - tx - 14.0;
        QFont tf = font();
        tf.setPixelSize(13);
        tf.setWeight(QFont::Bold);
        p.setFont(tf);
        p.setPen(active_ ? Qt::white : (isEnabled() ? QColor(0x0F, 0x17, 0x2A) : QColor(0x64, 0x74, 0x8B)));
        p.drawText(QRectF(tx, card.top() + 6.0, tw, card.height() * 0.44), Qt::AlignLeft | Qt::AlignVCenter,
                   p.fontMetrics().elidedText(title_, Qt::ElideRight, qRound(tw)));

        QFont sf = font();
        sf.setPixelSize(11);
        sf.setWeight(QFont::Medium);
        p.setFont(sf);
        p.setPen(active_ ? QColor(255, 255, 255, 224) : QColor(0x64, 0x74, 0x8B));
        p.drawText(QRectF(tx, card.top() + card.height() * 0.46, tw, card.height() * 0.42),
                   Qt::AlignLeft | Qt::AlignVCenter,
                   p.fontMetrics().elidedText(subtitle_, Qt::ElideRight, qRound(tw)));

        // Architectural active status indicator bar on right edge
        p.setPen(Qt::NoPen);
        p.setBrush(active_ ? QColor(255, 255, 255, 215) : QColor(15, 23, 42, 24));
        p.drawRoundedRect(QRectF(card.right() - 7.0, card.center().y() - 7.0, 3.0, 14.0), 1.5, 1.5);
    }

private:
    QString title_;
    QString subtitle_;
    QuickArt art_;
    QColor active_color_;
    bool active_ = false;
};

// Chamfered architectural icon button (top bar / media keys / lock utility key).
class ChamferActionButton : public QPushButton
{
public:
    ChamferActionButton(const QString &accessible_name, QuickArt art, const QString &label_text,
                        const QColor &tint, double height_px, double width_px, QWidget *parent)
        : QPushButton(parent), art_(art), label_text_(label_text), tint_(tint)
    {
        setAccessibleName(accessible_name);
        setToolTip(accessible_name);
        setCursor(Qt::PointingHandCursor);
        if (width_px > 0.0)
            setFixedSize(qRound(width_px), qRound(height_px));
        else
            setFixedHeight(qRound(height_px));
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
        const QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -1.5);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(15, 23, 42, 12));
        p.drawRoundedRect(r.translated(0.0, 1.2), 11.0, 11.0);
        p.setPen(QPen(QColor(15, 23, 42, isEnabled() ? 18 : 10), 1.0));
        p.setBrush(QColor(255, 255, 255, isEnabled() ? (isDown() ? 245 : 228) : 165));
        p.drawRoundedRect(r, 11.0, 11.0);

        const QColor fg = isEnabled() ? tint_ : QColor(0x64, 0x74, 0x8B, 145);
        if (label_text_.isEmpty()) {
            const double gsz = std::min(r.width(), r.height()) * 0.48;
            draw_quick_art(p, art_, QRectF(r.center().x() - gsz / 2.0, r.center().y() - gsz / 2.0, gsz, gsz), fg,
                           false);
        } else {
            draw_quick_art(p, art_, QRectF(r.left() + 10.0, r.center().y() - 8.5, 17.0, 17.0), fg, false);
            QFont lf = font();
            lf.setPixelSize(12);
            lf.setWeight(QFont::DemiBold);
            p.setFont(lf);
            p.setPen(isEnabled() ? QColor(0x0F, 0x17, 0x2A) : QColor(0x64, 0x74, 0x8B));
            p.drawText(QRectF(r.left() + 31.0, r.top(), r.width() - 39.0, r.height()),
                       Qt::AlignLeft | Qt::AlignVCenter,
                       p.fontMetrics().elidedText(label_text_, Qt::ElideRight, qRound(r.width() - 40.0)));
        }
    }

private:
    QuickArt art_;
    QString label_text_;
    QColor tint_;
};

// Architectural chamfered toggle switch (replaces iOS pill toggle).
class ChamferSwitchButton : public QPushButton
{
public:
    ChamferSwitchButton(const QString &accessible_name, const QColor &on_color, QWidget *parent)
        : QPushButton(parent), on_color_(on_color)
    {
        setAccessibleName(accessible_name);
        setCursor(Qt::PointingHandCursor);
        setFixedSize(46, 26);
    }

    void set_on(bool on)
    {
        if (on_ == on)
            return;
        on_ = on;
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF r = QRectF(rect()).adjusted(1.0, 1.0, -1.0, -1.0);
        const QColor track = on_ ? (isEnabled() ? on_color_
                                                : QColor(on_color_.red(), on_color_.green(), on_color_.blue(), 110))
                                 : QColor(0x13, 0x22, 0x2B, isEnabled() ? 34 : 16);
        p.setPen(Qt::NoPen);
        p.setBrush(track);
        p.drawRoundedRect(r, 8.0, 8.0);

        const double knob_sz = r.height() - 4.0;
        const double kx = on_ ? (r.right() - knob_sz - 2.0) : (r.left() + 2.0);
        const QRectF knob(kx, r.top() + 2.0, knob_sz, knob_sz);
        p.setBrush(QColor(15, 23, 42, 30));
        p.drawRoundedRect(knob.translated(0.0, 1.0), 6.0, 6.0);
        p.setBrush(isEnabled() ? Qt::white : QColor(255, 255, 255, 195));
        p.drawRoundedRect(knob, 6.0, 6.0);
    }

private:
    QColor on_color_;
    bool on_ = false;
};

class ChamferBadgeIcon : public QWidget
{
public:
    ChamferBadgeIcon(const char *glyph, const QColor &tint, QWidget *parent)
        : QWidget(parent), glyph_(glyph), tint_(tint)
    {
        setFixedSize(28, 28);
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF r(0.0, 0.0, width(), height());
        QLinearGradient bg(r.topLeft(), r.bottomRight());
        bg.setColorAt(0.0, tint_.lighter(115));
        bg.setColorAt(1.0, tint_);
        p.setPen(Qt::NoPen);
        p.setBrush(bg);
        p.drawRoundedRect(r, 8.0, 8.0);
        if (glyph_)
            shell::gfx::draw_glyph(p, glyph_, QRectF(5.5, 5.5, 17.0, 17.0), Qt::white, 2.0);
    }

private:
    const char *glyph_ = nullptr;
    QColor tint_;
};

// Full-width Horizontal Precision Rail Slider with percentage telemetry (replaces vertical Xiaomi bars).
class PrecisionHSlider : public QSlider
{
public:
    PrecisionHSlider(QuickArt art, const QString &label, const QColor &fill_color, QWidget *parent)
        : QSlider(Qt::Horizontal, parent), art_(art), label_(label), fill_color_(fill_color)
    {
        setFixedHeight(34);
        setCursor(Qt::PointingHandCursor);
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
        const QRectF bounds = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -1.5);
        QPainterPath clip;
        clip.addRoundedRect(bounds, 11.0, 11.0);

        p.setPen(Qt::NoPen);
        p.setBrush(QColor(15, 23, 42, 12));
        p.drawRoundedRect(bounds.translated(0.0, 1.2), 11.0, 11.0);

        p.save();
        p.setClipPath(clip);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(255, 255, 255, 224));
        p.drawRect(bounds);

        const int span = std::max(1, maximum() - minimum());
        const double frac = std::clamp(static_cast<double>(value() - minimum()) / static_cast<double>(span), 0.0, 1.0);
        const double fill_w = bounds.width() * frac;
        if (fill_w > 1.0) {
            QLinearGradient g(bounds.left(), 0.0, bounds.left() + fill_w, 0.0);
            g.setColorAt(0.0, fill_color_.lighter(115));
            g.setColorAt(1.0, fill_color_);
            p.setBrush(isEnabled() ? QBrush(g) : QBrush(QColor(fill_color_.red(), fill_color_.green(), fill_color_.blue(), 135)));
            p.drawRect(QRectF(bounds.left(), bounds.top(), fill_w, bounds.height()));
        }
        p.restore();

        p.setPen(QPen(QColor(15, 23, 42, 18), 1.0));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(bounds, 11.0, 11.0);

        const QColor fg_left = (frac >= 0.14) ? Qt::white : fill_color_;
        draw_quick_art(p, art_, QRectF(bounds.left() + 10.0, bounds.center().y() - 8.5, 17.0, 17.0), fg_left, true);

        QFont lf = font();
        lf.setPixelSize(12);
        lf.setWeight(QFont::DemiBold);
        p.setFont(lf);
        p.setPen((frac >= 0.28) ? Qt::white : QColor(0x0F, 0x17, 0x2A));
        p.drawText(QRectF(bounds.left() + 33.0, bounds.top(), 110.0, bounds.height()),
                   Qt::AlignLeft | Qt::AlignVCenter, label_);

        QFont pf = font();
        pf.setPixelSize(12);
        pf.setWeight(QFont::Bold);
        p.setFont(pf);
        p.setPen((frac >= 0.88) ? Qt::white : QColor(0x47, 0x55, 0x69));
        p.drawText(QRectF(bounds.right() - 52.0, bounds.top(), 42.0, bounds.height()),
                   Qt::AlignRight | Qt::AlignVCenter, QStringLiteral("%1%").arg(value()));
    }

    void mousePressEvent(QMouseEvent *ev) override
    {
        if (isEnabled() && ev->button() == Qt::LeftButton) {
            setSliderDown(true);
            set_value_from_x(ev->position().x());
            ev->accept();
            return;
        }
        QSlider::mousePressEvent(ev);
    }

    void mouseMoveEvent(QMouseEvent *ev) override
    {
        if (isSliderDown()) {
            set_value_from_x(ev->position().x());
            ev->accept();
            return;
        }
        QSlider::mouseMoveEvent(ev);
    }

    void mouseReleaseEvent(QMouseEvent *ev) override
    {
        if (ev->button() == Qt::LeftButton && isSliderDown()) {
            set_value_from_x(ev->position().x());
            setSliderDown(false);
            Q_EMIT sliderReleased();
            ev->accept();
            return;
        }
        QSlider::mouseReleaseEvent(ev);
    }

private:
    void set_value_from_x(double x)
    {
        const double w = std::max(1.0, static_cast<double>(width()));
        const double frac = std::clamp(x / w, 0.0, 1.0);
        setValue(minimum() + qRound(frac * static_cast<double>(maximum() - minimum())));
    }

    QuickArt art_;
    QString label_;
    QColor fill_color_;
};

class CompactMediaStrip : public QFrame
{
public:
    CompactMediaStrip(SystemControls *controls, const QString &title, const QString &subtitle, QWidget *parent)
        : QFrame(parent)
    {
        setObjectName(QStringLiteral("mediaCard"));
        setFixedHeight(40);
        setStyleSheet(QStringLiteral(
            "QFrame#mediaCard { background: rgba(255,255,255,230); border: 1px solid rgba(15,23,42,16);"
            " border-radius: 12px; }"));
        auto *row = new QHBoxLayout(this);
        row->setContentsMargins(12, 4, 8, 4);
        row->setSpacing(6);

        auto *info = new QLabel(QStringLiteral("%1 · %2").arg(title, subtitle), this);
        info->setStyleSheet(QStringLiteral("color: #0F172A; font-size: 12px; font-weight: 600; border: none; background: transparent;"));
        row->addWidget(info, 1);

        const auto add_media_btn = [&](QuickArt art, const QString &acc, const QString &cmd) {
            auto *btn = new ChamferActionButton(acc, art, QString(), QColor(0x0F, 0x17, 0x2A), 28.0, 28.0, this);
            QObject::connect(btn, &QPushButton::clicked, btn, [controls, cmd] { controls->media_control(cmd); });
            return btn;
        };
        row->addWidget(add_media_btn(QuickArt::Prev, QuickSettingsDrawer::tr("Previous track"),
                                     QStringLiteral("previous")));
        row->addWidget(add_media_btn(QuickArt::Play, QuickSettingsDrawer::tr("Play or pause media"),
                                     QStringLiteral("play-pause")));
        row->addWidget(add_media_btn(QuickArt::Next, QuickSettingsDrawer::tr("Next track"), QStringLiteral("next")));
    }
};

class BannerChevronButton : public QPushButton
{
public:
    BannerChevronButton(const QString &title, const QString &acc, QuickArt art, QWidget *parent)
        : QPushButton(parent), title_(title), art_(art)
    {
        setAccessibleName(acc);
        setCursor(Qt::PointingHandCursor);
        setFixedHeight(36);
    }

    void set_banner_text(const QString &title, const QString &badge)
    {
        if (title_ == title && badge_ == badge)
            return;
        title_ = title;
        badge_ = badge;
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
        const QRectF card = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -1.5);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(15, 23, 42, 12));
        p.drawRoundedRect(card.translated(0.0, 1.2), 11.0, 11.0);
        p.setPen(QPen(QColor(15, 23, 42, isEnabled() ? 18 : 10), 1.0));
        p.setBrush(QColor(255, 255, 255, isEnabled() ? (isDown() ? 245 : 228) : 165));
        p.drawRoundedRect(card, 11.0, 11.0);

        draw_quick_art(p, art_, QRectF(card.left() + 10.0, card.center().y() - 8.5, 17.0, 17.0),
                       isEnabled() ? QColor(0x02, 0x84, 0xC7) : QColor(0x64, 0x74, 0x8B), true);

        QFont tf = font();
        tf.setPixelSize(12);
        tf.setWeight(QFont::DemiBold);
        p.setFont(tf);
        p.setPen(isEnabled() ? QColor(0x0F, 0x17, 0x2A) : QColor(0x64, 0x74, 0x8B));
        const QString combined = badge_.isEmpty() ? title_ : QStringLiteral("%1 · %2").arg(title_, badge_);
        p.drawText(QRectF(32.0, card.top(), card.width() - 50.0, card.height()), Qt::AlignLeft | Qt::AlignVCenter,
                   p.fontMetrics().elidedText(combined, Qt::ElideRight, qRound(card.width() - 52.0)));

        QFont cf = font();
        cf.setPixelSize(15);
        cf.setWeight(QFont::Medium);
        p.setFont(cf);
        p.setPen(QColor(0x64, 0x74, 0x8B));
        p.drawText(QRectF(card.right() - 20.0, card.top(), 12.0, card.height()), Qt::AlignCenter,
                   QStringLiteral("›"));
    }

private:
    QString title_;
    QString badge_;
    QuickArt art_;
};

QFrame *make_settings_card(QWidget *parent)
{
    auto *card = new QFrame(parent);
    card->setObjectName(QStringLiteral("pardusSettingsCard"));
    card->setStyleSheet(QStringLiteral(
        "QFrame#pardusSettingsCard { background: #FFFFFF; border: 1px solid rgba(15,23,42,16);"
        " border-radius: 14px; }"));
    return card;
}

QFrame *make_divider(QWidget *parent)
{
    auto *line = new QFrame(parent);
    line->setFixedHeight(1);
    line->setStyleSheet(QStringLiteral("background: rgba(19,34,43,13); margin-left: 52px;"));
    return line;
}

}  // namespace

QuickSettingsDrawer::QuickSettingsDrawer(QWidget *parent)
    : QWidget(parent),
      controls_(new SystemControls(this)),
      bt_(new BluetoothManager(this)),
      wifi_mgr_(new WifiManager(this))
{
    setWindowTitle(tr("Pardus Mobile quick settings and notifications"));
    setAccessibleName(tr("Quick settings and notification drawer"));
    setAttribute(Qt::WA_TranslucentBackground);
    resize(390, 780);

    auto *outer = new QHBoxLayout(this);
    outer->setContentsMargins(14, 12, 14, 10);
    outer->addStretch(1);

    stack_ = new QStackedWidget(this);
    stack_->setMaximumWidth(540);
    stack_->setMinimumWidth(320);

    auto *column = new QWidget(stack_);
    main_page_ = column;
    auto *root = new QVBoxLayout(column);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(7);
    stack_->addWidget(column);

    bt_panel_ = new BluetoothPanel(bt_, stack_);
    stack_->addWidget(bt_panel_);

    wifi_panel_ = new WifiPanel(wifi_mgr_, stack_);
    stack_->addWidget(wifi_panel_);

    camera_panel_ = new CameraPanel(false, stack_);
    stack_->addWidget(camera_panel_);

    settings_page_ = build_settings_page(stack_);
    stack_->addWidget(settings_page_);
    stack_->setCurrentWidget(main_page_);

    outer->addWidget(stack_, 10);
    outer->addStretch(1);

    // Top Header: Editorial date left + chamfered square Preferences & Close keys right
    auto *top_row = new QHBoxLayout;
    top_row->setSpacing(7);
    const QDate today = QDate::currentDate();
    const QLocale loc = shell::i18n::is_turkish_locale() ? QLocale(QLocale::Turkish) : QLocale::c();
    date_label_ = new QLabel(loc.toString(today, QStringLiteral("d MMMM · ddd")), column);
    date_label_->setStyleSheet(QStringLiteral("color: #0F172A; font-size: 16.5px; font-weight: 700;"));

    top_settings_btn_ = new ChamferActionButton(tr("Open all settings"), QuickArt::Cog, QString(),
                                              QColor(0x02, 0x84, 0xC7), 32.0, 32.0, column);
    connect(top_settings_btn_, &QPushButton::clicked, this, &QuickSettingsDrawer::show_settings_page);

    auto *close_btn = new ChamferActionButton(tr("Close drawer"), QuickArt::Clear, QString(),
                                            QColor(0x0F, 0x17, 0x2A), 32.0, 32.0, column);
    connect(close_btn, &QPushButton::clicked, this, &QuickSettingsDrawer::close_requested);

    top_row->addWidget(date_label_, 1);
    top_row->addWidget(top_settings_btn_);
    top_row->addWidget(close_btn);
    root->addLayout(top_row);

    // Row 1: Primary Network Command Pair (Wi-Fi Cobalt + Mobile Turquoise)
    auto *hero_row = new QHBoxLayout;
    hero_row->setSpacing(7);
    wifi_btn_ = new ArchitecturalToggleCard(tr("Wi-Fi"), tr("Toggle Wi-Fi"), QuickArt::Wifi,
                                            QColor(0x02, 0x84, 0xC7), 50.0, column);
    wwan_btn_ = new ArchitecturalToggleCard(tr("Mobile data"), tr("Toggle mobile data"), QuickArt::Mobile,
                                            QColor(0x0D, 0x94, 0x88), 50.0, column);
    hero_row->addWidget(wifi_btn_, 1);
    hero_row->addWidget(wwan_btn_, 1);
    root->addLayout(hero_row);

    // Row 2: Original 2x3 Architectural Quick Toggle Matrix (crisp status subtitle + vector badge)
    auto *tile_grid = new QGridLayout;
    tile_grid->setContentsMargins(0, 0, 0, 0);
    tile_grid->setHorizontalSpacing(7);
    tile_grid->setVerticalSpacing(6);

    bt_btn_ = new ArchitecturalToggleCard(tr("Bluetooth"), tr("Toggle Bluetooth"), QuickArt::Bluetooth,
                                          QColor(0x02, 0x84, 0xC7), 44.0, column);
    airplane_btn_ = new ArchitecturalToggleCard(tr("Airplane"), tr("Toggle airplane mode"), QuickArt::Airplane,
                                                QColor(0xF5, 0x9E, 0x0B), 44.0, column);
    dnd_btn_ = new ArchitecturalToggleCard(tr("Silent"), tr("Toggle do not disturb mode"), QuickArt::Dnd,
                                           QColor(0x63, 0x66, 0xF1), 44.0, column);
    torch_btn_ = new ArchitecturalToggleCard(tr("Torch"), tr("Toggle flashlight"), QuickArt::Torch,
                                             QColor(0xF5, 0x9E, 0x0B), 44.0, column);
    theme_btn_ = new ArchitecturalToggleCard(tr("Dark"), tr("Toggle dark theme"), QuickArt::Theme,
                                             QColor(0x0F, 0x17, 0x2A), 44.0, column);
    hotspot_btn_ = new ArchitecturalToggleCard(tr("Hotspot"), tr("Open hotspot settings"), QuickArt::Hotspot,
                                               QColor(0x02, 0x84, 0xC7), 44.0, column);

    tile_grid->addWidget(bt_btn_, 0, 0);
    tile_grid->addWidget(airplane_btn_, 0, 1);
    tile_grid->addWidget(dnd_btn_, 1, 0);
    tile_grid->addWidget(torch_btn_, 1, 1);
    tile_grid->addWidget(theme_btn_, 2, 0);
    tile_grid->addWidget(hotspot_btn_, 2, 1);
    root->addLayout(tile_grid);

    // Row 3: Full-width Bluetooth Devices Banner + Compact Camera/QR & Lock Icon Keys (zero truncation)
    auto *util_row = new QHBoxLayout;
    util_row->setSpacing(6);
    bt_more_btn_ = new BannerChevronButton(tr("Bluetooth devices"), tr("Open Bluetooth devices"),
                                           QuickArt::Bluetooth, column);
    connect(bt_more_btn_, &QPushButton::clicked, this, &QuickSettingsDrawer::show_bluetooth_page);
    camera_btn_ = new ChamferActionButton(tr("Open camera and QR scanner"), QuickArt::CameraQr, QString(),
                                          QColor(0x02, 0x84, 0xC7), 36.0, 42.0, column);
    lock_orb_btn_ = new ChamferActionButton(tr("Lock device screen"), QuickArt::Lock, QString(),
                                            QColor(0xEF, 0x44, 0x44), 36.0, 42.0, column);
    util_row->addWidget(bt_more_btn_, 1);
    util_row->addWidget(camera_btn_);
    util_row->addWidget(lock_orb_btn_);
    root->addLayout(util_row);

    // Row 4: Full-Width Horizontal Precision Level Sliders (no Xiaomi vertical boxes)
    brightness_slider_ = new PrecisionHSlider(QuickArt::Brightness, tr("Brightness"),
                                              QColor(0xF5, 0x9E, 0x0B), column);
    brightness_slider_->setRange(5, 100);
    brightness_slider_->setAccessibleName(tr("Screen brightness"));
    if (controls_->has_brightness()) {
        brightness_slider_->setValue(controls_->current_brightness_percent());
        connect(brightness_slider_, &QSlider::valueChanged, this, [this](int v) {
            controls_->set_brightness(v);
            if (s_brightness_slider_ && !s_brightness_slider_->isSliderDown()) {
                const QSignalBlocker b(s_brightness_slider_);
                s_brightness_slider_->setValue(v);
            }
        });
    } else {
        brightness_slider_->setValue(74);
        brightness_slider_->setEnabled(false);
        brightness_slider_->setToolTip(tr("Hardware brightness unavailable on this device"));
    }
    root->addWidget(brightness_slider_);

    volume_slider_ = new PrecisionHSlider(QuickArt::Volume, tr("Volume"), QColor(0x02, 0x84, 0xC7), column);
    volume_slider_->setRange(0, 100);
    volume_slider_->setValue(70);
    volume_slider_->setAccessibleName(tr("Audio volume"));
    connect(volume_slider_, &QSlider::sliderReleased, this, [this] { controls_->set_volume(volume_slider_->value()); });
    connect(volume_slider_, &QSlider::valueChanged, this, [this](int v) {
        if (s_volume_slider_ && !s_volume_slider_->isSliderDown()) {
            const QSignalBlocker b(s_volume_slider_);
            s_volume_slider_->setValue(v);
        }
    });
    root->addWidget(volume_slider_);

    // Row 5: Compact Single-Row Media Transport Bar
    auto *media_card = new CompactMediaStrip(controls_, tr("Media"), tr("Not playing"), column);
    root->addWidget(media_card);

    connect(bt_panel_, &BluetoothPanel::back_requested, this, &QuickSettingsDrawer::show_main_page);
    connect(bt_panel_, &BluetoothPanel::attention_requested, this, [this] {
        show_bluetooth_page();
        Q_EMIT attention_requested();
    });
    connect(wifi_panel_, &WifiPanel::back_requested, this, &QuickSettingsDrawer::show_settings_page);
    connect(camera_panel_, &CameraPanel::back_requested, this, &QuickSettingsDrawer::show_main_page);
    connect(camera_panel_, &CameraPanel::wifi_qr_connect_requested, this,
            [this](const shell::wifi::WifiConnectSpec &spec) {
                if (locked_)
                    return;
                wifi_mgr_->connect_network(spec);
                show_wifi_page(false);
            });
    connect(wifi_mgr_, &WifiManager::state_changed, this, [this] {
        wifi_on_ = wifi_mgr_->enabled();
        style_tile(wifi_btn_, wifi_on_);
        sync_settings_page();
    });
    connect(bt_, &BluetoothManager::adapter_changed, this, &QuickSettingsDrawer::update_bluetooth_tile);
    connect(bt_, &BluetoothManager::devices_changed, this, &QuickSettingsDrawer::update_bluetooth_tile);
    connect(bt_, &BluetoothManager::low_battery_warning, this, [](const QString &name, int pct) {
        shell::log_line(QStringLiteral("bluetooth: low battery %1 (%2%)").arg(name).arg(pct));
    });
    bt_->enable_agent();

    connect(wifi_btn_, &QPushButton::clicked, this, &QuickSettingsDrawer::toggle_wifi);
    connect(wwan_btn_, &QPushButton::clicked, this, &QuickSettingsDrawer::toggle_wwan);
    connect(bt_btn_, &QPushButton::clicked, this, &QuickSettingsDrawer::toggle_bluetooth);
    connect(airplane_btn_, &QPushButton::clicked, this, &QuickSettingsDrawer::toggle_airplane);
    connect(dnd_btn_, &QPushButton::clicked, this, &QuickSettingsDrawer::toggle_dnd);
    connect(theme_btn_, &QPushButton::clicked, this, &QuickSettingsDrawer::toggle_theme);
    connect(torch_btn_, &QPushButton::clicked, this, &QuickSettingsDrawer::toggle_flashlight);
    connect(hotspot_btn_, &QPushButton::clicked, this, [this] { show_wifi_page(true); });
    connect(camera_btn_, &QPushButton::clicked, this, &QuickSettingsDrawer::show_camera_page);
    connect(lock_orb_btn_, &QPushButton::clicked, this, [this] {
        Q_EMIT close_requested();
        controls_->request_lock();
    });

    if (!controls_->has_flashlight())
        torch_btn_->setEnabled(false);

    connect(controls_, &SystemControls::wifi_state_changed, this, [this](bool enabled) {
        wifi_on_ = enabled;
        style_tile(wifi_btn_, wifi_on_);
        sync_settings_page();
    });
    connect(controls_, &SystemControls::wwan_state_changed, this, [this](bool enabled) {
        wwan_on_ = enabled;
        style_tile(wwan_btn_, wwan_on_);
        sync_settings_page();
    });
    connect(controls_, &SystemControls::volume_state_changed, this, [this](int percent, bool /*muted*/) {
        if (!volume_slider_->isSliderDown()) {
            const QSignalBlocker blocker(volume_slider_);
            volume_slider_->setValue(percent);
        }
        if (s_volume_slider_ && !s_volume_slider_->isSliderDown()) {
            const QSignalBlocker blocker(s_volume_slider_);
            s_volume_slider_->setValue(percent);
        }
    });

    auto *notif_row = new QHBoxLayout;
    notifications_header_ = new QLabel(tr("Notifications"), column);
    notifications_header_->setStyleSheet(QStringLiteral("color: #0F172A; font-size: 15px; font-weight: 700;"));
    clear_all_btn_ = new QPushButton(tr("Clear all"), column);
    clear_all_btn_->setAccessibleName(tr("Clear all notifications"));
    clear_all_btn_->setMinimumHeight(28);
    clear_all_btn_->setStyleSheet(QStringLiteral(
        "QPushButton { color: #0F172A; background: rgba(255,255,255,230);"
        " border: 1px solid rgba(15,23,42,16); border-radius: 14px;"
        " padding: 3px 12px; font-size: 12px; font-weight: 600; }"
        "QPushButton:pressed { background: #E2E8F0; }"));
    connect(clear_all_btn_, &QPushButton::clicked, this, &QuickSettingsDrawer::clear_all_requested);
    notif_row->addWidget(notifications_header_, 1);
    notif_row->addWidget(clear_all_btn_);
    root->addLayout(notif_row);

    scroll_area_ = new QScrollArea(column);
    scroll_area_->setFrameShape(QFrame::NoFrame);
    scroll_area_->setWidgetResizable(true);
    scroll_area_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll_area_->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll_area_->setAutoFillBackground(false);
    scroll_area_->viewport()->setAutoFillBackground(false);
    scroll_area_->setStyleSheet(QStringLiteral("QScrollArea { background: transparent; border: none; }"));
    scroll_area_->viewport()->setStyleSheet(QStringLiteral("background: transparent;"));

    list_container_ = new QWidget(scroll_area_);
    list_container_->setAutoFillBackground(false);
    list_container_->setStyleSheet(QStringLiteral("background: transparent;"));
    list_layout_ = new QVBoxLayout(list_container_);
    list_layout_->setContentsMargins(0, 0, 0, 0);
    list_layout_->setSpacing(8);
    scroll_area_->setWidget(list_container_);
    root->addWidget(scroll_area_, 1);

    style_tile(wifi_btn_, wifi_on_);
    style_tile(wwan_btn_, wwan_on_);
    update_bluetooth_tile();
    style_tile(airplane_btn_, airplane_on_);
    style_tile(dnd_btn_, dnd_on_);
    style_tile(theme_btn_, dark_theme_);
    style_tile(torch_btn_, torch_on_);
    style_tile(hotspot_btn_, wifi_mgr_->hotspot_active());
    sync_settings_page();
}

QWidget *QuickSettingsDrawer::build_settings_page(QWidget *parent)
{
    searchable_settings_.clear();
    settings_cards_.clear();

    auto *page = new QWidget(parent);
    auto *root = new QVBoxLayout(page);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(8);

    auto *nav = new QHBoxLayout;
    auto *back_btn = new QPushButton(tr("‹ Controls"), page);
    back_btn->setAccessibleName(tr("Back to quick settings"));
    back_btn->setCursor(Qt::PointingHandCursor);
    back_btn->setMinimumHeight(32);
    back_btn->setStyleSheet(QStringLiteral(
        "QPushButton { color: #0284C7; background: #FFFFFF; border: 1px solid rgba(15,23,42,16);"
        " border-radius: 10px; padding: 4px 12px; font-size: 13.5px; font-weight: 600; }"
        "QPushButton:pressed { background: #E0F2FE; }"));
    connect(back_btn, &QPushButton::clicked, this, &QuickSettingsDrawer::show_main_page);

    auto *done_btn = new QPushButton(QStringLiteral("×"), page);
    done_btn->setAccessibleName(tr("Close settings"));
    done_btn->setFixedSize(32, 32);
    done_btn->setCursor(Qt::PointingHandCursor);
    done_btn->setStyleSheet(shell::theme::round_close_style(10));
    connect(done_btn, &QPushButton::clicked, this, &QuickSettingsDrawer::close_requested);
    nav->addWidget(back_btn);
    nav->addStretch(1);
    nav->addWidget(done_btn);
    root->addLayout(nav);

    auto *title = new QLabel(tr("Settings"), page);
    title->setStyleSheet(QStringLiteral(
        "color: #0F172A; font-size: 25px; font-weight: 700; letter-spacing: -0.3px; padding-left: 2px;"));
    root->addWidget(title);

    settings_search_ = new QLineEdit(page);
    settings_search_->setPlaceholderText(tr("Search settings"));
    settings_search_->setAccessibleName(tr("Search settings"));
    settings_search_->setFixedHeight(38);
    settings_search_->setStyleSheet(shell::theme::search_field_style());
    QPalette spal = settings_search_->palette();
    spal.setColor(QPalette::PlaceholderText, QColor(0x64, 0x74, 0x8B));
    settings_search_->setPalette(spal);
    settings_search_->addAction(shell::gfx::glyph_icon(shell::layout::SEARCH_GLYPH, 16, QColor(0x64, 0x74, 0x8B)),
                                QLineEdit::LeadingPosition);
    auto *clear_act = settings_search_->addAction(
        shell::gfx::glyph_icon(shell::layout::CLEAR_GLYPH, 14, QColor(0x64, 0x74, 0x8B)), QLineEdit::TrailingPosition);
    clear_act->setVisible(false);
    connect(clear_act, &QAction::triggered, settings_search_, &QLineEdit::clear);
    connect(settings_search_, &QLineEdit::textChanged, this, [this, clear_act](const QString &txt) {
        clear_act->setVisible(!txt.isEmpty());
        filter_settings(txt);
    });
    root->addWidget(settings_search_);

    auto *scroll = new QScrollArea(page);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setAutoFillBackground(false);
    scroll->viewport()->setAutoFillBackground(false);
    scroll->setStyleSheet(QStringLiteral("QScrollArea { background: transparent; border: none; }"));
    scroll->viewport()->setStyleSheet(QStringLiteral("background: transparent;"));
    QScroller::grabGesture(scroll->viewport(), QScroller::TouchGesture);

    auto *body = new QWidget(scroll);
    body->setStyleSheet(QStringLiteral("background: transparent;"));
    auto *col = new QVBoxLayout(body);
    col->setContentsMargins(0, 6, 0, 14);
    col->setSpacing(12);

    const auto add_switch_row = [this](QFrame *card, QVBoxLayout *box, const char *glyph, const QColor &tint,
                                       const QString &name, const QString &acc, const QColor &on_col, bool divider) {
        QFrame *div = nullptr;
        if (divider) {
            div = make_divider(card);
            box->addWidget(div);
        }
        auto *wrap = new QWidget(card);
        auto *row = new QHBoxLayout(wrap);
        row->setContentsMargins(14, 9, 14, 9);
        row->setSpacing(12);
        row->addWidget(new ChamferBadgeIcon(glyph, tint, wrap));
        auto *lbl = new QLabel(name, wrap);
        lbl->setStyleSheet(QStringLiteral("color: #0F172A; font-size: 14.5px; font-weight: 500;"));
        auto *sw = new ChamferSwitchButton(acc, on_col, wrap);
        row->addWidget(lbl, 1);
        row->addWidget(sw);
        box->addWidget(wrap);
        searchable_settings_.push_back({wrap, card, div, name.toLower()});
        return sw;
    };

    const auto add_link_row = [this](QFrame *card, QVBoxLayout *box, const char *glyph, const QColor &tint,
                                     const QString &name, const QString &acc, const QString &initial_val,
                                     QLabel **val_out, bool divider) {
        QFrame *div = nullptr;
        if (divider) {
            div = make_divider(card);
            box->addWidget(div);
        }
        auto *wrap = new QWidget(card);
        auto *row = new QHBoxLayout(wrap);
        row->setContentsMargins(14, 9, 14, 9);
        row->setSpacing(12);
        row->addWidget(new ChamferBadgeIcon(glyph, tint, wrap));
        auto *btn = new QPushButton(name, wrap);
        btn->setAccessibleName(acc);
        btn->setCursor(Qt::PointingHandCursor);
        btn->setStyleSheet(QStringLiteral(
            "QPushButton { text-align: left; border: none; background: transparent;"
            " color: #0F172A; font-size: 14.5px; font-weight: 500; padding: 4px 0; }"
            "QPushButton:pressed { color: #0284C7; }"));
        row->addWidget(btn, 1);
        auto *val_lbl = new QLabel(initial_val, wrap);
        val_lbl->setStyleSheet(QStringLiteral("color: #64748B; font-size: 13px; font-weight: 400;"));
        row->addWidget(val_lbl);
        if (val_out)
            *val_out = val_lbl;
        auto *chev = new QLabel(QStringLiteral("›"), wrap);
        chev->setStyleSheet(QStringLiteral("color: #94A3B8; font-size: 18px; font-weight: 500; padding-left: 2px;"));
        row->addWidget(chev);
        box->addWidget(wrap);
        searchable_settings_.push_back({wrap, card, div, name.toLower()});
        return btn;
    };

    // Card 1: Device & System Status (pure white card blocks separated by clean whitespace)
    auto *info_card = make_settings_card(body);
    settings_cards_.push_back(info_card);
    auto *info_box = new QVBoxLayout(info_card);
    info_box->setContentsMargins(0, 2, 0, 2);
    info_box->setSpacing(0);
    auto *about_btn = add_link_row(info_card, info_box, shell::layout::PHONE_INFO_GLYPH, QColor(0x64, 0x74, 0x8B),
                                   tr("About phone"), tr("Open system information"), tr("Mainline 6.12"),
                                   nullptr, false);
    auto *updater_btn = add_link_row(info_card, info_box, shell::layout::UPDATE_ARROW_GLYPH, QColor(0x25, 0x63, 0xEB),
                                     tr("System updates"), tr("Check system updates"), tr("Up to date"),
                                     nullptr, true);
    auto *sec_btn = add_link_row(info_card, info_box, shell::layout::SHIELD_GLYPH, QColor(0x16, 0xA3, 0x4A),
                                 tr("Security & lock"), tr("Open security settings"), QString(), nullptr, true);
    connect(about_btn, &QPushButton::clicked, this, [this] {
        controls_->open_app(QStringLiteral("/usr/bin/pardusm-merkez"));
        Q_EMIT close_requested();
    });
    connect(updater_btn, &QPushButton::clicked, this, [this] {
        controls_->open_app(QStringLiteral("/usr/bin/pardusm-merkez"));
        Q_EMIT close_requested();
    });
    connect(sec_btn, &QPushButton::clicked, this, [this] {
        controls_->open_app(QStringLiteral("/usr/bin/pardusm-merkez"));
        Q_EMIT close_requested();
    });
    col->addWidget(info_card);

    // Card 2: Connectivity
    auto *net_card = make_settings_card(body);
    settings_cards_.push_back(net_card);
    auto *net_box = new QVBoxLayout(net_card);
    net_box->setContentsMargins(0, 2, 0, 2);
    net_box->setSpacing(0);
    s_wifi_btn_ = add_link_row(net_card, net_box, shell::layout::WIFI_GLYPH, QColor(0x02, 0x84, 0xC7),
                               tr("Wi-Fi"), tr("Wi-Fi network settings"), tr("On"), &s_wifi_val_, false);
    s_bt_status_btn_ = add_link_row(net_card, net_box, shell::layout::BLUETOOTH_GLYPH, QColor(0x02, 0x84, 0xC7),
                                    tr("Bluetooth"), tr("Bluetooth devices settings"), tr("Off"), &s_bt_val_, true);
    s_wwan_btn_ = add_switch_row(net_card, net_box, shell::layout::CELLULAR_GLYPH, QColor(0x0D, 0x94, 0x88),
                                 tr("Mobile data"), tr("Mobile data switch"), QColor(0x0D, 0x94, 0x88), true);
    s_hotspot_btn_ = add_link_row(net_card, net_box, shell::layout::HOTSPOT_GLYPH, QColor(0x02, 0x84, 0xC7),
                                  tr("Personal hotspot"), tr("Open hotspot settings"), tr("Off"), &s_hotspot_val_,
                                  true);
    s_airplane_btn_ = add_switch_row(net_card, net_box, shell::layout::AIRPLANE_GLYPH, QColor(0xF5, 0x9E, 0x0B),
                                     tr("Airplane mode"), tr("Airplane mode switch"), QColor(0xF5, 0x9E, 0x0B), true);
    connect(s_wifi_btn_, &QPushButton::clicked, this, [this] { show_wifi_page(false); });
    connect(s_bt_status_btn_, &QPushButton::clicked, this, &QuickSettingsDrawer::show_bluetooth_page);
    connect(s_wwan_btn_, &QPushButton::clicked, this, &QuickSettingsDrawer::toggle_wwan);
    connect(s_hotspot_btn_, &QPushButton::clicked, this, [this] { show_wifi_page(true); });
    connect(s_airplane_btn_, &QPushButton::clicked, this, &QuickSettingsDrawer::toggle_airplane);
    col->addWidget(net_card);

    // Card 3: Display, Audio & Modes
    auto *disp_card = make_settings_card(body);
    settings_cards_.push_back(disp_card);
    auto *disp_box = new QVBoxLayout(disp_card);
    disp_box->setContentsMargins(0, 2, 0, 2);
    disp_box->setSpacing(0);

    const auto add_slider_row = [this, disp_card, disp_box](const char *glyph, const QColor &tint,
                                                            const QString &label, const QString &acc, int min_v,
                                                            int init_v, bool enabled, bool divider) {
        QFrame *div = nullptr;
        if (divider) {
            div = make_divider(disp_card);
            disp_box->addWidget(div);
        }
        auto *wrap = new QWidget(disp_card);
        auto *row = new QHBoxLayout(wrap);
        row->setContentsMargins(14, 9, 14, 9);
        row->setSpacing(12);
        row->addWidget(new ChamferBadgeIcon(glyph, tint, wrap));
        auto *lbl = new QLabel(label, wrap);
        lbl->setFixedWidth(74);
        lbl->setStyleSheet(QStringLiteral("color: #0F172A; font-size: 13.5px; font-weight: 500;"));
        auto *slider = new QSlider(Qt::Horizontal, wrap);
        slider->setRange(min_v, 100);
        slider->setValue(init_v);
        slider->setEnabled(enabled);
        slider->setAccessibleName(acc);
        slider->setStyleSheet(shell::theme::slider_style());
        row->addWidget(lbl);
        row->addWidget(slider, 1);
        disp_box->addWidget(wrap);
        searchable_settings_.push_back({wrap, disp_card, div, label.toLower()});
        return slider;
    };

    s_brightness_slider_ = add_slider_row(shell::layout::SUN_GLYPH, QColor(0xE8, 0x8B, 0x16), tr("Brightness"),
                                          tr("Settings screen brightness"), 5,
                                          controls_->has_brightness() ? controls_->current_brightness_percent() : 74,
                                          controls_->has_brightness(), false);
    if (controls_->has_brightness()) {
        connect(s_brightness_slider_, &QSlider::valueChanged, this, [this](int v) {
            controls_->set_brightness(v);
            const QSignalBlocker b(brightness_slider_);
            brightness_slider_->setValue(v);
        });
    }

    s_volume_slider_ = add_slider_row(shell::layout::SPEAKER_GLYPH, QColor(0xEF, 0x44, 0x44), tr("Volume"),
                                      tr("Settings audio volume"), 0, 70, true, true);
    connect(s_volume_slider_, &QSlider::sliderReleased, this, [this] {
        controls_->set_volume(s_volume_slider_->value());
    });
    connect(s_volume_slider_, &QSlider::valueChanged, this, [this](int v) {
        const QSignalBlocker b(volume_slider_);
        volume_slider_->setValue(v);
    });

    s_theme_btn_ = add_switch_row(disp_card, disp_box, shell::layout::THEME_GLYPH, QColor(0x1E, 0x29, 0x3B),
                                  tr("Dark theme"), tr("Dark theme switch"), QColor(0x02, 0x84, 0xC7), true);
    s_dnd_btn_ = add_switch_row(disp_card, disp_box, shell::layout::MOON_GLYPH, QColor(0x5E, 0x5C, 0xE6),
                                tr("Do not disturb"), tr("Do not disturb switch"), QColor(0x5E, 0x5C, 0xE6), true);
    s_torch_btn_ = add_switch_row(disp_card, disp_box, shell::layout::TORCH_GLYPH, QColor(0xF5, 0x9E, 0x0B),
                                  tr("Flashlight"), tr("Flashlight switch"), QColor(0xF5, 0x9E, 0x0B), true);
    if (!controls_->has_flashlight())
        s_torch_btn_->setEnabled(false);

    connect(s_theme_btn_, &QPushButton::clicked, this, &QuickSettingsDrawer::toggle_theme);
    connect(s_dnd_btn_, &QPushButton::clicked, this, &QuickSettingsDrawer::toggle_dnd);
    connect(s_torch_btn_, &QPushButton::clicked, this, &QuickSettingsDrawer::toggle_flashlight);
    col->addWidget(disp_card);

    // Card 4: Camera, Tools & Screen Lock
    auto *sys_card = make_settings_card(body);
    settings_cards_.push_back(sys_card);
    auto *sys_box = new QVBoxLayout(sys_card);
    sys_box->setContentsMargins(0, 2, 0, 2);
    sys_box->setSpacing(0);

    auto *cam_btn = add_link_row(sys_card, sys_box, shell::layout::QR_SCAN_GLYPH, QColor(0x5E, 0x5C, 0xE6),
                                 tr("Camera & QR scanner"), tr("Open camera and QR scanner"), QString(), nullptr, false);
    auto *center_btn = add_link_row(sys_card, sys_box, shell::layout::SETTINGS_GLYPH, QColor(0x02, 0x84, 0xC7),
                                    tr("Pardus Mobile Center"), tr("Open Pardus Mobile Center"), QString(), nullptr,
                                    true);
    auto *gnome_btn = add_link_row(sys_card, sys_box, shell::layout::WIRED_GLYPH, QColor(0x47, 0x55, 0x69),
                                   tr("System Settings"), tr("Open system settings"), QString(), nullptr, true);
    auto *lock_btn = add_link_row(sys_card, sys_box, shell::layout::LOCK_GLYPH, QColor(0xDC, 0x26, 0x26),
                                  tr("Lock Screen Now"), tr("Lock device screen"), QString(), nullptr, true);

    connect(cam_btn, &QPushButton::clicked, this, &QuickSettingsDrawer::show_camera_page);
    connect(center_btn, &QPushButton::clicked, this, [this] {
        controls_->open_app(QStringLiteral("/usr/bin/pardusm-merkez"));
        Q_EMIT close_requested();
    });
    connect(gnome_btn, &QPushButton::clicked, this, [this] {
        controls_->open_app(QStringLiteral("gnome-control-center"));
        Q_EMIT close_requested();
    });
    connect(lock_btn, &QPushButton::clicked, this, [this] {
        Q_EMIT close_requested();
        controls_->request_lock();
    });
    col->addWidget(sys_card);
    col->addStretch(1);

    scroll->setWidget(body);
    root->addWidget(scroll, 1);
    return page;
}

void QuickSettingsDrawer::filter_settings(const QString &query)
{
    const QString needle = query.trimmed().toLower();
    for (QFrame *card : settings_cards_)
        card->setVisible(needle.isEmpty());

    for (const auto &item : searchable_settings_) {
        const bool match = needle.isEmpty() || item.keywords.contains(needle);
        item.row->setVisible(match);
        if (item.divider)
            item.divider->setVisible(match && needle.isEmpty());
        if (match && item.card)
            item.card->setVisible(true);
    }
}

void QuickSettingsDrawer::style_tile(QPushButton *btn, bool active)
{
    if (btn == wifi_btn_) {
        const QString sub = !active ? tr("Off")
                                    : (!wifi_mgr_->active_ssid().isEmpty() ? wifi_mgr_->active_ssid() : tr("Connected"));
        static_cast<ArchitecturalToggleCard *>(btn)->set_state(active, sub);
        return;
    }
    if (btn == wwan_btn_) {
        static_cast<ArchitecturalToggleCard *>(btn)->set_state(active, active ? tr("On") : tr("Off"));
        return;
    }
    if (btn == hotspot_btn_) {
        const QString sub = wifi_mgr_->hotspot_active() ? wifi_mgr_->hotspot_ssid() : (active ? tr("On") : tr("Off"));
        static_cast<ArchitecturalToggleCard *>(btn)->set_state(active, sub);
        return;
    }
    if (auto *card = dynamic_cast<ArchitecturalToggleCard *>(btn)) {
        card->set_state(active, active ? tr("On") : tr("Off"));
        return;
    }
    if (auto *sw = dynamic_cast<ChamferSwitchButton *>(btn)) {
        sw->set_on(active);
        return;
    }
    if (btn)
        btn->setStyleSheet(shell::theme::quick_tile_style(active));
}

void QuickSettingsDrawer::set_locked(bool locked)
{
    locked_ = locked;
    const bool unlocked = !locked_;
    bt_->set_locked(locked_);
    wifi_mgr_->set_locked(locked_);
    camera_panel_->set_locked_mode(locked_);
    if (locked_)
        show_main_page();
    wifi_btn_->setEnabled(unlocked);
    wwan_btn_->setEnabled(unlocked);
    bt_btn_->setEnabled(unlocked);
    bt_more_btn_->setEnabled(unlocked);
    top_settings_btn_->setEnabled(unlocked);
    hotspot_btn_->setEnabled(unlocked);
    airplane_btn_->setEnabled(unlocked);
    bt_more_btn_->setAccessibleName(unlocked ? tr("Open Bluetooth devices")
                                             : tr("Bluetooth devices (unlock first)"));
    wifi_btn_->setAccessibleName(unlocked ? tr("Toggle Wi-Fi") : tr("Wi-Fi (unlock first)"));
    wwan_btn_->setAccessibleName(unlocked ? tr("Toggle mobile data") : tr("Mobile data (unlock first)"));
    bt_btn_->setAccessibleName(unlocked ? tr("Toggle Bluetooth") : tr("Bluetooth (unlock first)"));
    airplane_btn_->setAccessibleName(unlocked ? tr("Toggle airplane mode") : tr("Airplane mode (unlock first)"));
    sync_settings_page();
}

bool QuickSettingsDrawer::sensitive_controls_enabled() const
{
    return wifi_btn_->isEnabled() && wwan_btn_->isEnabled() && bt_btn_->isEnabled() && bt_more_btn_->isEnabled()
           && airplane_btn_->isEnabled();
}

void QuickSettingsDrawer::show_bluetooth_page()
{
    if (locked_)
        return;
    stack_->setCurrentWidget(bt_panel_);
    update();
}

void QuickSettingsDrawer::show_wifi_page(bool hotspot)
{
    if (locked_)
        return;
    stack_->setCurrentWidget(wifi_panel_);
    if (hotspot)
        wifi_panel_->focus_hotspot();
    update();
}

void QuickSettingsDrawer::show_camera_page()
{
    camera_panel_->set_locked_mode(locked_);
    stack_->setCurrentWidget(camera_panel_);
    update();
}

void QuickSettingsDrawer::show_settings_page()
{
    if (locked_)
        return;
    sync_settings_page();
    stack_->setCurrentWidget(settings_page_);
    update();
}

void QuickSettingsDrawer::show_main_page()
{
    stack_->setCurrentWidget(main_page_);
    update();
}

bool QuickSettingsDrawer::bluetooth_page_visible() const
{
    return stack_->currentWidget() == bt_panel_;
}

bool QuickSettingsDrawer::wifi_page_visible() const
{
    return stack_->currentWidget() == wifi_panel_;
}

bool QuickSettingsDrawer::camera_page_visible() const
{
    return stack_->currentWidget() == camera_panel_;
}

bool QuickSettingsDrawer::settings_page_visible() const
{
    return stack_->currentWidget() == settings_page_;
}

void QuickSettingsDrawer::update_bluetooth_tile()
{
    const bool on = bt_->powered();
    QString banner_title = tr("Bluetooth devices");
    QString banner_badge = on ? tr("On") : QString();
    if (!bt_->has_adapter()) {
        bt_btn_->setToolTip(tr("Bluetooth\nunavailable"));
        banner_badge.clear();
    } else if (on) {
        bt_btn_->setToolTip(tr("Bluetooth: On"));
        for (const auto &d : bt_->devices().paired()) {
            if (d.connected) {
                QString name = QString::fromStdString(shell::bt::display_name(d));
                if (name.size() > 18)
                    name = name.left(17) + QStringLiteral("…");
                banner_title = name;
                banner_badge = d.battery >= 0 ? QStringLiteral("%1%").arg(d.battery) : tr("Connected");
                break;
            }
        }
    } else {
        bt_btn_->setToolTip(tr("Bluetooth: Off"));
    }
    static_cast<BannerChevronButton *>(bt_more_btn_)->set_banner_text(banner_title, banner_badge);
    style_tile(bt_btn_, on);
    sync_settings_page();
}

void QuickSettingsDrawer::sync_settings_page()
{
    const bool unlocked = !locked_;
    if (s_wifi_btn_)
        s_wifi_btn_->setEnabled(unlocked);
    if (s_wifi_val_) {
        const QString w_txt = !wifi_on_ ? tr("Off")
                                       : (!wifi_mgr_->active_ssid().isEmpty() ? wifi_mgr_->active_ssid() : tr("On"));
        s_wifi_val_->setText(w_txt);
    }
    if (s_hotspot_val_) {
        s_hotspot_val_->setText(wifi_mgr_->hotspot_active() ? wifi_mgr_->hotspot_ssid() : tr("Off"));
    }
    if (s_wwan_btn_) {
        s_wwan_btn_->setEnabled(unlocked);
        style_tile(s_wwan_btn_, wwan_on_);
    }
    if (s_airplane_btn_) {
        s_airplane_btn_->setEnabled(unlocked);
        style_tile(s_airplane_btn_, airplane_on_);
    }
    if (s_bt_status_btn_)
        s_bt_status_btn_->setEnabled(unlocked);
    if (s_bt_val_)
        s_bt_val_->setText(bt_->powered() ? tr("On") : tr("Off"));
    if (s_hotspot_btn_)
        s_hotspot_btn_->setEnabled(unlocked);
    if (s_dnd_btn_)
        style_tile(s_dnd_btn_, dnd_on_);
    if (s_theme_btn_)
        style_tile(s_theme_btn_, dark_theme_);
    if (s_torch_btn_) {
        s_torch_btn_->setEnabled(controls_->has_flashlight());
        style_tile(s_torch_btn_, torch_on_);
    }
}

void QuickSettingsDrawer::refresh_system_states()
{
    controls_->refresh_states();
    if (brightness_slider_ && controls_->has_brightness() && !brightness_slider_->isSliderDown()) {
        const int pct = controls_->current_brightness_percent();
        const QSignalBlocker blocker(brightness_slider_);
        brightness_slider_->setValue(pct);
        if (s_brightness_slider_ && !s_brightness_slider_->isSliderDown()) {
            const QSignalBlocker b2(s_brightness_slider_);
            s_brightness_slider_->setValue(pct);
        }
    }
}

void QuickSettingsDrawer::toggle_wifi()
{
    if (locked_)
        return;
    wifi_on_ = !wifi_on_;
    style_tile(wifi_btn_, wifi_on_);
    controls_->set_wifi(wifi_on_);
    sync_settings_page();
}

void QuickSettingsDrawer::toggle_wwan()
{
    if (locked_)
        return;
    wwan_on_ = !wwan_on_;
    style_tile(wwan_btn_, wwan_on_);
    controls_->set_wwan(wwan_on_);
    sync_settings_page();
}

void QuickSettingsDrawer::toggle_bluetooth()
{
    if (locked_)
        return;
    if (!bt_->has_adapter()) {
        show_bluetooth_page();
        return;
    }
    bt_->set_powered(!bt_->powered());
}

void QuickSettingsDrawer::toggle_airplane()
{
    if (locked_)
        return;
    airplane_on_ = !airplane_on_;
    style_tile(airplane_btn_, airplane_on_);
    controls_->set_airplane_mode(airplane_on_);
    if (airplane_on_) {
        bt_->set_powered(false);
        wifi_on_ = false;
        wwan_on_ = false;
        style_tile(wifi_btn_, false);
        style_tile(wwan_btn_, false);
    }
    sync_settings_page();
}

void QuickSettingsDrawer::toggle_dnd()
{
    dnd_on_ = !dnd_on_;
    style_tile(dnd_btn_, dnd_on_);
    sync_settings_page();
    Q_EMIT dnd_toggled(dnd_on_);
}

void QuickSettingsDrawer::toggle_theme()
{
    dark_theme_ = !dark_theme_;
    style_tile(theme_btn_, dark_theme_);
    controls_->set_dark_theme(dark_theme_);
    sync_settings_page();
}

void QuickSettingsDrawer::toggle_flashlight()
{
    if (!controls_->has_flashlight())
        return;
    torch_on_ = !torch_on_;
    style_tile(torch_btn_, torch_on_);
    controls_->set_flashlight(torch_on_);
    sync_settings_page();
}

void QuickSettingsDrawer::update_notifications(const std::vector<shell::notify::Notification> &items, bool dnd)
{
    dnd_on_ = dnd;
    style_tile(dnd_btn_, dnd_on_);
    sync_settings_page();
    notifications_header_->setText(items.empty() ? tr("Notifications")
                                                 : tr("Notifications (%1)").arg(items.size()));
    clear_all_btn_->setVisible(!items.empty());

    shell::theme::clear_layout(list_layout_);
    if (items.empty()) {
        auto *empty = new QLabel(tr("No notifications"), list_container_);
        empty->setAlignment(Qt::AlignHCenter);
        empty->setStyleSheet(QStringLiteral("color: #475569; font-size: 13.5px; padding: 14px 0;"));
        list_layout_->addWidget(empty);
        list_layout_->addStretch(1);
        return;
    }

    for (const auto &item : items) {
        auto *card = new QFrame(list_container_);
        card->setObjectName(QStringLiteral("notifCard"));
        const bool critical = (item.urgency == shell::notify::Urgency::Critical);
        card->setStyleSheet(shell::theme::notification_card_style(critical));
        auto *card_layout = new QVBoxLayout(card);
        card_layout->setContentsMargins(14, 10, 12, 10);
        card_layout->setSpacing(4);

        auto *top = new QHBoxLayout;
        auto *app_lbl = new QLabel(QString::fromStdString(item.app_name), card);
        app_lbl->setStyleSheet(QStringLiteral("color: #007AFF; font-size: 12px; font-weight: 700; border: none;"));
        auto *del_btn = new QPushButton(QStringLiteral("×"), card);
        del_btn->setAccessibleName(tr("Remove notification"));
        del_btn->setFixedSize(28, 28);
        del_btn->setStyleSheet(shell::theme::round_close_style(14));
        const std::uint32_t id = item.id;
        connect(del_btn, &QPushButton::clicked, this, [this, id] { Q_EMIT dismiss_notification(id); });
        top->addWidget(app_lbl, 1);
        top->addWidget(del_btn);
        card_layout->addLayout(top);

        const bool redact = locked_ && !critical;
        auto *sum_lbl = new QLabel(
            redact ? tr("Content hidden on lock screen") : QString::fromStdString(item.summary), card);
        sum_lbl->setWordWrap(true);
        sum_lbl->setStyleSheet(QStringLiteral("color: #13222B; font-size: 14px; font-weight: 600; border: none;"));
        card_layout->addWidget(sum_lbl);

        if (!redact && !item.body.empty()) {
            auto *body_lbl = new QLabel(QString::fromStdString(item.body), card);
            body_lbl->setWordWrap(true);
            body_lbl->setStyleSheet(QStringLiteral("color: #445D6B; font-size: 13px; border: none;"));
            card_layout->addWidget(body_lbl);
        }

        if (!redact && !item.actions.empty()) {
            auto *actions_row = new QHBoxLayout;
            actions_row->setSpacing(8);
            for (const auto &action : item.actions) {
                const QString label = QString::fromStdString(action.label);
                auto *act_btn = new QPushButton(label, card);
                act_btn->setAccessibleName(label);
                act_btn->setMinimumHeight(32);
                act_btn->setStyleSheet(shell::theme::action_button_style(12));
                const QString key = QString::fromStdString(action.key);
                connect(act_btn, &QPushButton::clicked, this, [this, id, key] { Q_EMIT action_invoked(id, key); });
                actions_row->addWidget(act_btn);
            }
            actions_row->addStretch(1);
            card_layout->addLayout(actions_row);
        }
        list_layout_->addWidget(card);
    }
    list_layout_->addStretch(1);
}

void QuickSettingsDrawer::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    shell::gfx::paint_daylight_wallpaper(painter, size(), false);
    if (stack_->currentWidget() != main_page_) {
        QLinearGradient sub_veil(0.0, 0.0, 0.0, height());
        sub_veil.setColorAt(0.0, QColor(0xF3, 0xF7, 0xFC, 210));
        sub_veil.setColorAt(0.11, QColor(0xF6, 0xF7, 0xF9, 248));
        sub_veil.setColorAt(1.0, QColor(0xF6, 0xF7, 0xF9, 255));
        painter.fillRect(rect(), sub_veil);
        return;
    }
    QLinearGradient veil(0.0, 0.0, 0.0, height());
    veil.setColorAt(0.0, QColor(0xF3, 0xF7, 0xFE, 192));
    veil.setColorAt(1.0, QColor(0xEB, 0xF1, 0xFB, 224));
    painter.fillRect(rect(), veil);
}

void QuickSettingsDrawer::keyPressEvent(QKeyEvent *ev)
{
    if (ev->key() == Qt::Key_Escape) {
        if (wifi_page_visible())
            show_settings_page();
        else if (bluetooth_page_visible() || settings_page_visible() || camera_page_visible())
            show_main_page();
        else
            Q_EMIT close_requested();
        return;
    }
    QWidget::keyPressEvent(ev);
}

void QuickSettingsDrawer::hideEvent(QHideEvent *ev)
{
    if (!bt_panel_->prompt_visible())
        show_main_page();
    QWidget::hideEvent(ev);
}
