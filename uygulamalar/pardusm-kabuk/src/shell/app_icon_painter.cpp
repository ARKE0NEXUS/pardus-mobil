#include "shell/app_icon_painter.h"

#include "common/painter_utils.h"
#include "common/theme.h"
#include "common/translator.h"

#include <QDate>
#include <QFont>
#include <QImage>
#include <QLinearGradient>
#include <QLocale>
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <vector>

namespace shell::icons {

namespace {

constexpr double PI = 3.14159265358979323846;

QString lower_ascii(const std::string &s)
{
    QString out = QString::fromStdString(s);
    return out.toLower();
}

void draw_glaze_rim(QPainter &p, const QRectF &tile, bool light_surface)
{
    QLinearGradient rim(tile.topLeft(), tile.bottomLeft());
    if (light_surface) {
        rim.setColorAt(0.0, QColor(255, 255, 255, 250));
        rim.setColorAt(0.65, QColor(15, 23, 42, 22));
        rim.setColorAt(1.0, QColor(15, 23, 42, 44));
    } else {
        rim.setColorAt(0.0, QColor(255, 255, 255, 165));
        rim.setColorAt(0.5, QColor(255, 255, 255, 28));
        rim.setColorAt(1.0, QColor(0, 0, 0, 40));
    }
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QBrush(rim), 1.3));
    p.drawPath(shell::gfx::medallion_path(tile.adjusted(0.65, 0.65, -0.65, -0.65)));
}

void fill_unit_tile(QPainter &p, const QColor &top_c, const QColor &bot_c, bool top_sheen = true)
{
    QLinearGradient bg(-12, -12, 85, 112);
    bg.setColorAt(0.0, top_c);
    bg.setColorAt(1.0, bot_c);
    p.setPen(Qt::NoPen);
    p.setBrush(bg);
    p.drawRect(-15, -15, 130, 130);

    if (top_sheen) {
        QRadialGradient bloom(QPointF(24, 14), 84);
        bloom.setColorAt(0.0, QColor(255, 255, 255, 68));
        bloom.setColorAt(0.55, QColor(255, 255, 255, 16));
        bloom.setColorAt(1.0, QColor(255, 255, 255, 0));
        p.setBrush(bloom);
        p.drawRect(-15, -15, 130, 130);

        QLinearGradient shade(0, 62, 0, 115);
        shade.setColorAt(0.0, QColor(0, 0, 0, 0));
        shade.setColorAt(1.0, QColor(0, 0, 0, 26));
        p.setBrush(shade);
        p.drawRect(-15, -15, 130, 130);
    }
}

void icon_calls(QPainter &p)
{
    fill_unit_tile(p, QColor(0x34, 0xD3, 0x99), QColor(0x05, 0x96, 0x69));

    // Soft glass acoustic arcs upper-right
    p.setBrush(Qt::NoBrush);
    for (int i = 0; i < 2; ++i) {
        const double r = 13.0 + i * 9.5;
        p.setPen(QPen(QColor(255, 255, 255, 185 - i * 55), 3.6, Qt::SolidLine, Qt::RoundCap));
        p.drawArc(QRectF(56.0 - r, 44.0 - r, 2.0 * r, 2.0 * r), 12 * 16, 68 * 16);
    }

    QPainterPath handset;
    handset.moveTo(27.0, 25.5);
    handset.cubicTo(22.0, 27.5, 20.5, 34.5, 22.5, 41.5);
    handset.cubicTo(26.5, 56.5, 43.5, 73.5, 58.5, 77.5);
    handset.cubicTo(65.5, 79.5, 72.5, 78.0, 74.5, 73.0);
    handset.lineTo(77.5, 65.5);
    handset.cubicTo(78.5, 62.5, 77.0, 59.5, 74.0, 58.0);
    handset.lineTo(63.5, 53.5);
    handset.cubicTo(60.5, 52.5, 57.5, 53.5, 56.0, 56.0);
    handset.lineTo(52.5, 60.5);
    handset.cubicTo(45.5, 57.0, 42.5, 54.0, 39.5, 47.5);
    handset.lineTo(44.0, 44.0);
    handset.cubicTo(46.5, 42.5, 47.5, 39.5, 46.5, 36.5);
    handset.lineTo(42.0, 26.0);
    handset.cubicTo(40.5, 23.0, 37.5, 21.5, 34.5, 22.5);
    handset.closeSubpath();

    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0, 42, 22, 48));
    p.drawPath(handset.translated(0.0, 3.2));
    QLinearGradient hg(22, 22, 76, 78);
    hg.setColorAt(0.0, Qt::white);
    hg.setColorAt(1.0, QColor(0xDC, 0xFC, 0xEC));
    p.setBrush(hg);
    p.drawPath(handset);
}

void icon_messages(QPainter &p)
{
    fill_unit_tile(p, QColor(0x2D, 0xD4, 0xBF), QColor(0x0F, 0x76, 0x6E));

    // Translucent secondary chat bubble layer behind
    QPainterPath back;
    back.addRoundedRect(QRectF(29.0, 20.0, 51.0, 34.0), 16.0, 16.0);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(255, 255, 255, 92));
    p.drawPath(back);

    // Sculpted foreground pearl chat bubble
    QPainterPath bubble;
    bubble.addRoundedRect(QRectF(18.0, 28.0, 62.0, 42.0), 19.0, 19.0);
    QPainterPath tail;
    tail.moveTo(28.0, 65.0);
    tail.cubicTo(27.0, 74.0, 21.0, 79.0, 17.0, 81.0);
    tail.cubicTo(26.0, 80.5, 36.0, 76.0, 41.0, 68.0);
    tail.closeSubpath();
    bubble = bubble.united(tail);

    p.setBrush(QColor(0, 46, 38, 46));
    p.drawPath(bubble.translated(0.0, 3.2));
    QLinearGradient bg_b(18, 28, 76, 74);
    bg_b.setColorAt(0.0, Qt::white);
    bg_b.setColorAt(1.0, QColor(0xE0, 0xF9, 0xF5));
    p.setBrush(bg_b);
    p.drawPath(bubble);

    p.setBrush(QColor(0x0F, 0x76, 0x6E));
    for (int i = 0; i < 3; ++i)
        p.drawEllipse(QPointF(37.0 + i * 12.0, 49.0), 3.8, 3.8);
}

void icon_web(QPainter &p)
{
    fill_unit_tile(p, QColor(0x38, 0xBD, 0xF8), QColor(0x00, 0x55, 0xD4));

    // Precision outer translucent compass rim + azure inner dial
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(255, 255, 255, 42));
    p.drawEllipse(QPointF(50, 50), 39.5, 39.5);
    p.setPen(QPen(QColor(255, 255, 255, 228), 2.2));
    QRadialGradient dial(QPointF(50, 44), 36);
    dial.setColorAt(0.0, QColor(0x38, 0xA8, 0xFA));
    dial.setColorAt(1.0, QColor(0x0D, 0x52, 0xBD));
    p.setBrush(dial);
    p.drawEllipse(QPointF(50, 50), 34, 34);

    for (int i = 0; i < 24; ++i) {
        const double ang = i * (2.0 * PI / 24.0);
        const bool major = (i % 6 == 0);
        const double r1 = major ? 25.0 : 28.5;
        const double r2 = 31.8;
        p.setPen(QPen(QColor(255, 255, 255, major ? 240 : 120), major ? 2.2 : 1.1, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(50 + r1 * std::cos(ang), 50 + r1 * std::sin(ang)),
                   QPointF(50 + r2 * std::cos(ang), 50 + r2 * std::sin(ang)));
    }

    // Diamond compass needle with coral north + ivory south + brass cap
    p.save();
    p.translate(50.0, 50.0);
    p.rotate(42.0);
    QPainterPath north;
    north.moveTo(0.0, -25.0);
    north.lineTo(8.0, 0.0);
    north.lineTo(-8.0, 0.0);
    north.closeSubpath();
    QPainterPath south;
    south.moveTo(0.0, 25.0);
    south.lineTo(8.0, 0.0);
    south.lineTo(-8.0, 0.0);
    south.closeSubpath();

    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0, 20, 60, 58));
    p.drawPath(north.translated(0, 2.8));
    p.drawPath(south.translated(0, 2.8));

    QLinearGradient ng(-8, -25, 8, 0);
    ng.setColorAt(0.0, QColor(0xFF, 0x5A, 0x48));
    ng.setColorAt(1.0, QColor(0xDC, 0x26, 0x26));
    p.setBrush(ng);
    p.drawPath(north);
    QLinearGradient sg(-8, 0, 8, 25);
    sg.setColorAt(0.0, Qt::white);
    sg.setColorAt(1.0, QColor(0xDC, 0xEA, 0xFA));
    p.setBrush(sg);
    p.drawPath(south);
    p.setBrush(QColor(0xCB, 0xD5, 0xE1));
    p.drawEllipse(QPointF(0, 0), 3.6, 3.6);
    p.restore();
}

void icon_pardus_center(QPainter &p)
{
    // Royal Cobalt-Sapphire hub with frosted inner plate and precision anodized sliders
    fill_unit_tile(p, QColor(0x25, 0x63, 0xEB), QColor(0x1E, 0x3A, 0x8A));

    p.setPen(Qt::NoPen);
    p.setBrush(QColor(10, 20, 65, 58));
    p.drawRoundedRect(QRectF(17.0, 19.5, 66.0, 66.0), 19.0, 19.0);
    QLinearGradient plate(17, 16, 83, 82);
    plate.setColorAt(0.0, QColor(255, 255, 255, 56));
    plate.setColorAt(1.0, QColor(255, 255, 255, 22));
    p.setBrush(plate);
    p.setPen(QPen(QColor(255, 255, 255, 130), 1.4));
    p.drawRoundedRect(QRectF(17.0, 17.0, 66.0, 66.0), 19.0, 19.0);

    // Three layered precision control tracks with glowing pearl thumbs
    p.setPen(Qt::NoPen);
    const std::array<double, 3> ys = {34.0, 50.0, 66.0};
    const std::array<double, 3> kx = {60.0, 39.0, 58.0};
    for (std::size_t i = 0; i < 3; ++i) {
        const double y = ys[i];
        p.setBrush(QColor(15, 23, 42, 70));
        p.drawRoundedRect(QRectF(25.0, y - 3.5, 50.0, 7.0), 3.5, 3.5);
        p.setBrush(QColor(255, 255, 255, 232));
        p.drawRoundedRect(QRectF(25.0, y - 3.5, kx[i] - 25.0, 7.0), 3.5, 3.5);
        p.setBrush(QColor(15, 23, 42, 55));
        p.drawEllipse(QPointF(kx[i], y + 1.5), 7.8, 7.8);
        p.setBrush(Qt::white);
        p.drawEllipse(QPointF(kx[i], y), 7.4, 7.4);
        p.setBrush(QColor(0x38, 0xBD, 0xF8));
        p.drawEllipse(QPointF(kx[i], y), 2.5, 2.5);
    }
}

void icon_pardus_welcome(QPainter &p)
{
    fill_unit_tile(p, QColor(0x38, 0xBD, 0xF8), QColor(0x02, 0x63, 0xC8));

    // Sleek sculpted glass phone chassis with aurora inner glow + verified emerald crest
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0, 28, 72, 50));
    p.drawRoundedRect(QRectF(27.0, 17.5, 44.0, 68.0), 11.5, 11.5);
    QLinearGradient phone(27, 15, 71, 83);
    phone.setColorAt(0.0, Qt::white);
    phone.setColorAt(1.0, QColor(0xE2, 0xEE, 0xFA));
    p.setBrush(phone);
    p.drawRoundedRect(QRectF(27.0, 15.0, 44.0, 68.0), 11.5, 11.5);

    QLinearGradient scr(31.5, 20.5, 66.5, 73.5);
    scr.setColorAt(0.0, QColor(0x1D, 0x4E, 0xD8));
    scr.setColorAt(1.0, QColor(0x0F, 0x17, 0x2A));
    p.setBrush(scr);
    p.drawRoundedRect(QRectF(31.5, 20.5, 35.0, 53.0), 7.5, 7.5);
    p.setBrush(QColor(0x38, 0xBD, 0xF8, 85));
    p.drawEllipse(QPointF(42.0, 34.0), 11.0, 11.0);

    // Floating emerald verified badge with crisp white halo
    p.setBrush(QColor(0, 30, 20, 46));
    p.drawEllipse(QPointF(65.0, 65.5), 18.5, 18.5);
    p.setBrush(Qt::white);
    p.drawEllipse(QPointF(65.0, 63.0), 18.5, 18.5);
    QLinearGradient badge(50, 48, 80, 78);
    badge.setColorAt(0.0, QColor(0x34, 0xD3, 0x99));
    badge.setColorAt(1.0, QColor(0x16, 0xA3, 0x4A));
    p.setBrush(badge);
    p.drawEllipse(QPointF(65.0, 63.0), 15.5, 15.5);
    QPainterPath check;
    check.moveTo(57.5, 63.0);
    check.lineTo(62.8, 68.2);
    check.lineTo(73.2, 57.5);
    p.setPen(QPen(Qt::white, 3.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);
    p.drawPath(check);
}

void icon_clocks(QPainter &p)
{
    // Satin titanium frame + dark sapphire outer bezel ring + porcelain chronograph dial
    fill_unit_tile(p, QColor(0xF8, 0xFA, 0xFC), QColor(0xDF, 0xE6, 0xEE), false);

    p.setPen(Qt::NoPen);
    p.setBrush(QColor(15, 23, 42, 40));
    p.drawEllipse(QPointF(50, 52.5), 40.5, 40.5);
    QLinearGradient bezel(50, 10, 50, 90);
    bezel.setColorAt(0.0, QColor(0x33, 0x41, 0x55));
    bezel.setColorAt(1.0, QColor(0x0F, 0x17, 0x2A));
    p.setBrush(bezel);
    p.drawEllipse(QPointF(50, 50), 40.5, 40.5);

    QLinearGradient dial(0, 15, 0, 85);
    dial.setColorAt(0.0, Qt::white);
    dial.setColorAt(1.0, QColor(0xEB, 0xF0, 0xF6));
    p.setBrush(dial);
    p.drawEllipse(QPointF(50, 50), 34.5, 34.5);

    for (int i = 0; i < 12; ++i) {
        const double ang = (i * 30.0 - 90.0) * PI / 180.0;
        const bool q = (i % 3 == 0);
        const double r1 = q ? 23.0 : 27.5;
        const double r2 = 31.2;
        p.setPen(QPen(q ? QColor(0x0F, 0x17, 0x2A) : QColor(0x94, 0xA3, 0xB8), q ? 3.0 : 1.5, Qt::SolidLine,
                      Qt::RoundCap));
        p.drawLine(QPointF(50.0 + r1 * std::cos(ang), 50.0 + r1 * std::sin(ang)),
                   QPointF(50.0 + r2 * std::cos(ang), 50.0 + r2 * std::sin(ang)));
    }

    p.setPen(QPen(QColor(15, 23, 42, 42), 4.4, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(QPointF(50, 51.5), QPointF(36.0, 42.5));
    p.setPen(QPen(QColor(0x0F, 0x17, 0x2A), 4.2, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(QPointF(50, 50), QPointF(36.0, 41.0));
    p.setPen(QPen(QColor(0x0F, 0x17, 0x2A), 3.0, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(QPointF(50, 50), QPointF(68.5, 35.0));
    p.setPen(QPen(QColor(0xEF, 0x44, 0x44), 2.0, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(QPointF(50, 43), QPointF(50.0, 76.0));
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0xEF, 0x44, 0x44));
    p.drawEllipse(QPointF(50, 50), 3.6, 3.6);
    p.setBrush(Qt::white);
    p.drawEllipse(QPointF(50, 50), 1.4, 1.4);
}

void icon_files(QPainter &p)
{
    fill_unit_tile(p, Qt::white, QColor(0xEE, 0xF2, 0xF7), false);

    // Rich dark-amber rear folder pocket + layered ruled sheet peeking + translucent golden flap
    QPainterPath back;
    back.moveTo(15, 30);
    back.cubicTo(15, 24, 19, 21, 24, 21);
    back.lineTo(40, 21);
    back.cubicTo(43, 21, 46, 23, 48, 26);
    back.lineTo(52, 30);
    back.lineTo(76, 30);
    back.cubicTo(81, 30, 85, 33, 85, 38);
    back.lineTo(85, 72);
    back.cubicTo(85, 77, 81, 81, 76, 81);
    back.lineTo(24, 81);
    back.cubicTo(19, 81, 15, 77, 15, 72);
    back.closeSubpath();

    QLinearGradient back_g(0, 21, 0, 80);
    back_g.setColorAt(0.0, QColor(0xF5, 0x9E, 0x0B));
    back_g.setColorAt(1.0, QColor(0xB4, 0x53, 0x09));
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(15, 23, 42, 34));
    p.drawPath(back.translated(0, 2.5));
    p.setBrush(back_g);
    p.drawPath(back);

    // White document sheet peeking with crisp azure accent bar
    p.setBrush(Qt::white);
    p.drawRoundedRect(QRectF(21.5, 30.0, 57.0, 22.0), 4.5, 4.5);
    p.setBrush(QColor(0x00, 0x7A, 0xFF, 165));
    p.drawRoundedRect(QRectF(27.0, 34.5, 24.0, 3.0), 1.5, 1.5);

    QLinearGradient flap(0, 36, 0, 81);
    flap.setColorAt(0.0, QColor(0xFD, 0xE0, 0x47));
    flap.setColorAt(0.45, QColor(0xFB, 0xBF, 0x24));
    flap.setColorAt(1.0, QColor(0xF5, 0x9E, 0x0B));
    p.setBrush(QColor(110, 54, 4, 42));
    p.drawRoundedRect(QRectF(15.0, 41.0, 70.0, 41.0), 10.5, 10.5);
    p.setBrush(flap);
    p.drawRoundedRect(QRectF(15.0, 38.5, 70.0, 42.5), 10.5, 10.5);

    p.setPen(QPen(QColor(255, 255, 255, 185), 1.6));
    p.drawLine(QPointF(21.0, 40.5), QPointF(79.0, 40.5));
}

void icon_camera(QPainter &p)
{
    fill_unit_tile(p, QColor(0xF8, 0xFA, 0xFC), QColor(0xDC, 0xE3, 0xEC), false);

    // Sculpted two-tone rangefinder camera casing
    QPainterPath body;
    body.moveTo(18, 30);
    body.lineTo(35, 30);
    body.lineTo(40, 22);
    body.lineTo(60, 22);
    body.lineTo(65, 30);
    body.lineTo(82, 30);
    body.cubicTo(86, 30, 89, 33, 89, 37);
    body.lineTo(89, 73);
    body.cubicTo(89, 77, 86, 80, 82, 80);
    body.lineTo(18, 80);
    body.cubicTo(14, 80, 11, 77, 11, 73);
    body.lineTo(11, 37);
    body.cubicTo(11, 33, 14, 30, 18, 30);
    body.closeSubpath();

    p.setPen(Qt::NoPen);
    p.setBrush(QColor(15, 23, 42, 42));
    p.drawPath(body.translated(0, 2.8));

    QLinearGradient chassis(0, 22, 0, 80);
    chassis.setColorAt(0.0, QColor(0x33, 0x41, 0x55));
    chassis.setColorAt(1.0, QColor(0x11, 0x18, 0x27));
    p.setBrush(chassis);
    p.drawPath(body);

    // Subtle anodized metallic top chamfer
    p.save();
    p.setClipPath(body);
    QLinearGradient top_bar(0, 22, 0, 41);
    top_bar.setColorAt(0.0, QColor(0xCB, 0xD5, 0xE1));
    top_bar.setColorAt(1.0, QColor(0x94, 0xA3, 0xB8));
    p.setBrush(top_bar);
    p.drawRect(0, 20, 100, 19);
    p.restore();

    // Brushed metallic stepped lens ring
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(10, 15, 28, 80));
    p.drawEllipse(QPointF(50, 56), 20.5, 20.5);
    QLinearGradient bezel(30, 34, 70, 76);
    bezel.setColorAt(0.0, QColor(0xF1, 0xF5, 0xF9));
    bezel.setColorAt(1.0, QColor(0x64, 0x74, 0x8B));
    p.setBrush(bezel);
    p.drawEllipse(QPointF(50, 54), 19.5, 19.5);
    p.setBrush(QColor(0x0F, 0x17, 0x2A));
    p.drawEllipse(QPointF(50, 54), 15.2, 15.2);

    // Deep multi-coated Sapphire/Violet concave glass lens
    QRadialGradient optic(QPointF(45, 48), 16);
    optic.setColorAt(0.0, QColor(0x38, 0xBD, 0xF8));
    optic.setColorAt(0.48, QColor(0x3B, 0x4C, 0xB8));
    optic.setColorAt(1.0, QColor(0x09, 0x0F, 0x20));
    p.setBrush(optic);
    p.drawEllipse(QPointF(50, 54), 11.8, 11.8);

    p.setBrush(QColor(255, 255, 255, 215));
    p.drawEllipse(QPointF(44.5, 48.0), 3.6, 2.4);
    p.setBrush(QColor(0x60, 0xA5, 0xFA, 155));
    p.drawEllipse(QPointF(55.0, 59.5), 2.2, 1.6);
    p.setBrush(QColor(0xFF, 0xD1, 0x66));
    p.drawEllipse(QPointF(77.5, 34.0), 2.7, 2.7);
    p.setBrush(QColor(0xEF, 0x44, 0x44));
    p.drawEllipse(QPointF(21.5, 34.0), 2.4, 2.4);
}

void icon_maps(QPainter &p)
{
    fill_unit_tile(p, QColor(0xF9, 0xF6, 0xEE), QColor(0xEE, 0xE8, 0xDA), false);

    // Soft canal curve bottom-left
    QPainterPath sea;
    sea.moveTo(0, 58);
    sea.cubicTo(24, 54, 44, 68, 50, 100);
    sea.lineTo(0, 100);
    sea.closeSubpath();
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0x7D, 0xD3, 0xFC));
    p.drawPath(sea);

    // Mint city park patch + curve path
    p.setBrush(QColor(0x6E, 0xE7, 0xB7));
    p.drawRoundedRect(QRectF(10, 10, 35, 30), 11, 11);

    // Clean arterial street + vivid Sapphire navigation highway (zero old teal)
    p.setPen(QPen(Qt::white, 10.5, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(QPointF(-4, 42), QPointF(104, 58));
    p.setPen(QPen(QColor(0x00, 0x7A, 0xFF), 8.5, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(QPointF(26, 104), QPointF(79, -4));

    // Sculpted glossy 3D coral-red location pin + ground shadow
    QPainterPath pin;
    pin.moveTo(54.0, 62.0);
    pin.cubicTo(39.0, 46.0, 35.0, 35.0, 35.0, 28.0);
    pin.arcTo(QRectF(35.0, 10.0, 38.0, 36.0), 180.0, -180.0);
    pin.cubicTo(73.0, 35.0, 69.0, 46.0, 54.0, 62.0);
    pin.closeSubpath();

    p.setPen(Qt::NoPen);
    p.setBrush(QColor(15, 23, 42, 48));
    p.drawEllipse(QPointF(54.0, 64.5), 11.5, 4.2);

    QLinearGradient pin_grad(35, 10, 73, 62);
    pin_grad.setColorAt(0.0, QColor(0xFF, 0x5E, 0x57));
    pin_grad.setColorAt(1.0, QColor(0xDC, 0x26, 0x26));
    p.setBrush(pin_grad);
    p.drawPath(pin);
    p.setBrush(Qt::white);
    p.drawEllipse(QPointF(54.0, 27.5), 7.2, 7.2);
}

void icon_calendar(QPainter &p)
{
    fill_unit_tile(p, Qt::white, QColor(0xEE, 0xF2, 0xF7), false);

    QLinearGradient band(0, 0, 0, 31);
    band.setColorAt(0.0, QColor(0xFF, 0x4D, 0x42));
    band.setColorAt(1.0, QColor(0xDC, 0x26, 0x26));
    p.setPen(Qt::NoPen);
    p.setBrush(band);
    p.drawRect(0, 0, 100, 31);

    // Subtle metallic binding rings left/right
    p.setBrush(QColor(255, 255, 255, 175));
    p.drawRoundedRect(QRectF(23.0, 6.0, 5.0, 10.0), 2.5, 2.5);
    p.drawRoundedRect(QRectF(72.0, 6.0, 5.0, 10.0), 2.5, 2.5);

    const QDate today = QDate::currentDate();
    const QLocale loc = shell::i18n::is_turkish_locale() ? QLocale(QLocale::Turkish) : QLocale::c();
    const QString weekday = loc.toUpper(loc.standaloneDayName(today.dayOfWeek(), QLocale::ShortFormat));
    QFont wfont;
    wfont.setPixelSize(13);
    wfont.setWeight(QFont::Bold);
    wfont.setLetterSpacing(QFont::AbsoluteSpacing, 0.9);
    p.setFont(wfont);
    p.setPen(Qt::white);
    p.drawText(QRectF(0, 4, 100, 25), Qt::AlignCenter, weekday);

    QFont dfont;
    dfont.setPixelSize(46);
    dfont.setWeight(QFont::Bold);
    p.setFont(dfont);
    p.setPen(shell::theme::TEXT_PRIMARY);
    p.drawText(QRectF(0, 31, 100, 62), Qt::AlignCenter, QString::number(today.day()));
}

void icon_music(QPainter &p, bool magenta_vinyl)
{
    if (magenta_vinyl) {
        // Lollypop: deep electric violet vinyl studio disc (distinct from Amberol!)
        fill_unit_tile(p, QColor(0x93, 0x33, 0xEA), QColor(0x4C, 0x1D, 0x95));
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(15, 10, 40, 62));
        p.drawEllipse(QPointF(50, 52.5), 36, 36);
        QRadialGradient vinyl(QPointF(42, 42), 38);
        vinyl.setColorAt(0.0, QColor(0x2E, 0x26, 0x4C));
        vinyl.setColorAt(1.0, QColor(0x11, 0x0D, 0x24));
        p.setBrush(vinyl);
        p.drawEllipse(QPointF(50, 50), 35, 35);
        p.setPen(QPen(QColor(255, 255, 255, 42), 1.4));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(QPointF(50, 50), 27, 27);
        p.drawEllipse(QPointF(50, 50), 20, 20);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0xEC, 0x48, 0x99));
        p.drawEllipse(QPointF(50, 50), 12.5, 12.5);
        QPainterPath play;
        play.moveTo(46.5, 43.5);
        play.lineTo(57.5, 50.0);
        play.lineTo(46.5, 56.5);
        play.closeSubpath();
        p.setBrush(Qt::white);
        p.drawPath(play);
        return;
    }

    // Amberol: vibrant coral-sunset aurora tile with translucent vinyl glow & dual eighth-note
    fill_unit_tile(p, QColor(0xFF, 0x6B, 0x6B), QColor(0xE1, 0x1D, 0x48));

    p.setPen(QPen(QColor(255, 255, 255, 62), 2.2));
    p.setBrush(QColor(255, 255, 255, 18));
    p.drawEllipse(QPointF(50, 50), 35, 35);
    p.setBrush(Qt::NoBrush);
    p.drawEllipse(QPointF(50, 50), 25, 25);

    QPainterPath note;
    note.moveTo(41, 66);
    note.lineTo(41, 29);
    note.lineTo(72, 23);
    note.lineTo(72, 58);
    note.lineTo(65, 58);
    note.lineTo(65, 33);
    note.lineTo(48, 36.5);
    note.lineTo(48, 66);
    note.closeSubpath();

    p.setPen(Qt::NoPen);
    p.setBrush(QColor(60, 0, 20, 48));
    p.drawEllipse(QPointF(37, 70), 10.5, 8.0);
    p.drawEllipse(QPointF(61, 63), 10.5, 8.0);
    p.drawPath(note.translated(0, 2.8));

    p.setBrush(Qt::white);
    p.drawEllipse(QPointF(37, 67.5), 10.5, 8.0);
    p.drawEllipse(QPointF(61, 60.5), 10.5, 8.0);
    p.drawPath(note);
}

void icon_calculator(QPainter &p)
{
    fill_unit_tile(p, QColor(0x2D, 0x35, 0x42), QColor(0x14, 0x19, 0x23));

    p.setPen(QPen(QColor(255, 255, 255, 30), 1.0));
    p.setBrush(QColor(0x0A, 0x0F, 0x18));
    p.drawRoundedRect(QRectF(13, 13, 74, 24), 8.5, 8.5);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0x38, 0xBD, 0xF8));
    p.drawRoundedRect(QRectF(52, 21.5, 27, 6.5), 3.25, 3.25);

    const auto key = [&](double x, double y, const QColor &top_k, const QColor &bot_k) {
        p.setBrush(QColor(0, 0, 0, 62));
        p.drawRoundedRect(QRectF(x, y + 1.8, 33, 20), 8.5, 8.5);
        QLinearGradient kg(x, y, x, y + 20);
        kg.setColorAt(0.0, top_k);
        kg.setColorAt(1.0, bot_k);
        p.setBrush(kg);
        p.drawRoundedRect(QRectF(x, y, 33, 20), 8.5, 8.5);
    };
    key(13, 43, QColor(0x4B, 0x55, 0x65), QColor(0x37, 0x41, 0x51));
    key(54, 43, QColor(0x4B, 0x55, 0x65), QColor(0x37, 0x41, 0x51));
    key(13, 68, QColor(0x4B, 0x55, 0x65), QColor(0x37, 0x41, 0x51));
    key(54, 68, QColor(0xFF, 0x9F, 0x0A), QColor(0xEA, 0x58, 0x0C));

    p.setPen(QPen(Qt::white, 3.4, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(QPointF(29.5, 47.5), QPointF(29.5, 58.5));
    p.drawLine(QPointF(24.0, 53.0), QPointF(35.0, 53.0));
    p.drawLine(QPointF(65.0, 53.0), QPointF(76.0, 53.0));
    p.drawLine(QPointF(25.0, 73.5), QPointF(34.0, 82.5));
    p.drawLine(QPointF(34.0, 73.5), QPointF(25.0, 82.5));
    p.drawLine(QPointF(64.5, 75.0), QPointF(76.5, 75.0));
    p.drawLine(QPointF(64.5, 81.0), QPointF(76.5, 81.0));
}

void icon_weather(QPainter &p)
{
    fill_unit_tile(p, QColor(0x38, 0xBD, 0xF8), QColor(0x02, 0x6A, 0xC8));

    QRadialGradient sun_halo(QPointF(65, 32), 28);
    sun_halo.setColorAt(0.0, QColor(0xFE, 0xF0, 0x8A, 220));
    sun_halo.setColorAt(0.65, QColor(0xF5, 0x9E, 0x0B, 90));
    sun_halo.setColorAt(1.0, QColor(0xF5, 0x9E, 0x0B, 0));
    p.setPen(Qt::NoPen);
    p.setBrush(sun_halo);
    p.drawEllipse(QPointF(65, 32), 28, 28);

    QRadialGradient sun_core(QPointF(62, 28), 16);
    sun_core.setColorAt(0.0, QColor(0xFE, 0xF0, 0x8A));
    sun_core.setColorAt(1.0, QColor(0xF5, 0x9E, 0x0B));
    p.setBrush(sun_core);
    p.drawEllipse(QPointF(65, 32), 16.0, 16.0);

    QPainterPath cloud;
    cloud.setFillRule(Qt::WindingFill);
    cloud.addEllipse(QPointF(39, 53), 19.5, 19.0);
    cloud.addEllipse(QPointF(62, 56), 15.0, 14.0);
    cloud.addRoundedRect(QRectF(17, 51, 60, 25), 12.5, 12.5);
    p.setBrush(QColor(10, 40, 95, 48));
    p.drawPath(cloud.translated(0, 3.6));
    QLinearGradient cl(0, 34, 0, 77);
    cl.setColorAt(0.0, Qt::white);
    cl.setColorAt(1.0, QColor(0xE2, 0xEE, 0xFA));
    p.setBrush(cl);
    p.drawPath(cloud);
}

void icon_settings(QPainter &p)
{
    // Precision 10-tooth brushed titanium cog with inner sapphire collar ring
    fill_unit_tile(p, QColor(0xF1, 0xF5, 0xF9), QColor(0xD8, 0xE0, 0xEA), false);

    p.save();
    p.translate(50.0, 50.0);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(15, 23, 42, 46));
    for (int i = 0; i < 10; ++i) {
        p.save();
        p.rotate(i * 36.0);
        p.drawRoundedRect(QRectF(-5.5, -36.5, 11.0, 15.0), 4.0, 4.0);
        p.restore();
    }
    p.drawEllipse(QPointF(0, 2.8), 29.0, 29.0);

    QLinearGradient steel(0, -39, 0, 39);
    steel.setColorAt(0.0, QColor(0x64, 0x74, 0x8B));
    steel.setColorAt(0.5, QColor(0x47, 0x55, 0x69));
    steel.setColorAt(1.0, QColor(0x27, 0x32, 0x44));
    p.setBrush(steel);
    for (int i = 0; i < 10; ++i) {
        p.save();
        p.rotate(i * 36.0);
        p.drawRoundedRect(QRectF(-5.5, -39.0, 11.0, 15.0), 4.0, 4.0);
        p.restore();
    }
    p.drawEllipse(QPointF(0, 0), 29.0, 29.0);

    p.setBrush(QColor(0xEB, 0xF0, 0xF6));
    p.drawEllipse(QPointF(0, 0), 18.0, 18.0);
    p.setPen(QPen(QColor(0x00, 0x7A, 0xFF, 210), 2.8));
    p.setBrush(QColor(0x33, 0x41, 0x55));
    p.drawEllipse(QPointF(0, 0), 10.5, 10.5);
    p.restore();
}

void icon_terminal(QPainter &p)
{
    fill_unit_tile(p, QColor(0x1E, 0x29, 0x3B), QColor(0x09, 0x0D, 0x16));

    p.setPen(QPen(QColor(255, 255, 255, 38), 1.4));
    p.setBrush(QColor(0x0B, 0x12, 0x1D));
    p.drawRoundedRect(QRectF(12, 16, 76, 68), 14, 14);

    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0xEF, 0x44, 0x44));
    p.drawEllipse(QPointF(23.0, 26.0), 2.5, 2.5);
    p.setBrush(QColor(0xF5, 0x9E, 0x0B));
    p.drawEllipse(QPointF(31.5, 26.0), 2.5, 2.5);
    p.setBrush(QColor(0x22, 0xC5, 0x5E));
    p.drawEllipse(QPointF(40.0, 26.0), 2.5, 2.5);

    QPainterPath chev;
    chev.moveTo(25, 42);
    chev.lineTo(41, 54.5);
    chev.lineTo(25, 67);
    p.setPen(QPen(QColor(0x38, 0xBD, 0xF8), 5.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);
    p.drawPath(chev);

    p.setBrush(Qt::white);
    p.setPen(Qt::NoPen);
    p.drawRoundedRect(QRectF(48, 62, 22, 5.5), 2.75, 2.75);
}

void icon_mail(QPainter &p)
{
    fill_unit_tile(p, QColor(0x38, 0xBD, 0xF8), QColor(0x00, 0x66, 0xEE));

    p.setPen(Qt::NoPen);
    p.setBrush(QColor(10, 40, 95, 50));
    p.drawRoundedRect(QRectF(15, 28, 70, 49), 11, 11);

    QLinearGradient env(15, 25, 15, 75);
    env.setColorAt(0.0, Qt::white);
    env.setColorAt(1.0, QColor(0xE2, 0xEE, 0xFC));
    p.setBrush(env);
    p.drawRoundedRect(QRectF(15, 25, 70, 49), 11, 11);

    QPainterPath upper;
    upper.moveTo(18, 26.5);
    upper.lineTo(50, 53);
    upper.lineTo(82, 26.5);
    upper.closeSubpath();
    p.setBrush(QColor(0x00, 0x7A, 0xFF, 28));
    p.drawPath(upper);

    QPainterPath flap;
    flap.moveTo(18.5, 28);
    flap.lineTo(50, 52.5);
    flap.lineTo(81.5, 28);
    p.setPen(QPen(QColor(0x00, 0x66, 0xDD), 3.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);
    p.drawPath(flap);
}

void icon_contacts(QPainter &p)
{
    fill_unit_tile(p, QColor(0x00, 0x7A, 0xFF), QColor(0x1E, 0x3A, 0x8A));

    // Centered notebook card nested inside circular medallion
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(15, 23, 42, 48));
    p.drawRoundedRect(QRectF(21, 22.5, 58, 60), 10, 10);
    p.setBrush(Qt::white);
    p.drawRoundedRect(QRectF(21, 20, 58, 60), 10, 10);

    p.setBrush(QColor(0x1E, 0x3A, 0x8A));
    p.drawRoundedRect(QRectF(21, 20, 11, 60), 4, 4);

    const std::array<QRgb, 4> tab_c = {qRgb(0x02, 0x84, 0xC7), qRgb(0x10, 0xB9, 0x81), qRgb(0xF5, 0x9E, 0x0B),
                                       qRgb(0xEF, 0x44, 0x44)};
    for (int i = 0; i < 4; ++i) {
        p.setBrush(QColor::fromRgb(tab_c[static_cast<std::size_t>(i)]));
        p.drawRoundedRect(QRectF(72, 24.0 + i * 13.0, 9.5, 10.5), 3.0, 3.0);
    }

    p.setBrush(QColor(0x1E, 0x3A, 0x5F));
    p.drawEllipse(QPointF(51, 41), 8.5, 8.5);
    QPainterPath torso;
    torso.moveTo(36, 68);
    torso.cubicTo(36, 54, 66, 54, 66, 68);
    torso.closeSubpath();
    p.drawPath(torso);
}

void icon_editor(QPainter &p)
{
    fill_unit_tile(p, Qt::white, QColor(0xEE, 0xF2, 0xF7), false);

    QLinearGradient top(0, 0, 0, 28);
    top.setColorAt(0.0, QColor(0xFC, 0xD3, 0x4D));
    top.setColorAt(1.0, QColor(0xD9, 0x77, 0x06));
    p.setPen(Qt::NoPen);
    p.setBrush(top);
    p.drawRect(0, 0, 100, 28);

    p.setPen(QPen(QColor(0x94, 0xA3, 0xB8), 3.0, Qt::SolidLine, Qt::RoundCap));
    for (int i = 0; i < 3; ++i)
        p.drawLine(QPointF(16, 44 + i * 16), QPointF(68, 44 + i * 16));

    p.save();
    p.translate(64.0, 62.0);
    p.rotate(-42.0);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(15, 23, 42, 48));
    p.drawRoundedRect(QRectF(-20.0, -4.5, 42.0, 13.5), 3.5, 3.5);
    QLinearGradient pcol(-20, -7, 14, 6);
    pcol.setColorAt(0.0, QColor(0xFB, 0xBF, 0x24));
    pcol.setColorAt(1.0, QColor(0xD9, 0x77, 0x06));
    p.setBrush(pcol);
    p.drawRoundedRect(QRectF(-20.0, -7.0, 34.0, 13.0), 3.0, 3.0);
    p.setBrush(QColor(0xFB, 0x71, 0x85));
    p.drawRoundedRect(QRectF(12.0, -7.0, 10.0, 13.0), 3.0, 3.0);
    QPainterPath tip;
    tip.moveTo(-20.0, -7.0);
    tip.lineTo(-31.0, -0.5);
    tip.lineTo(-20.0, 6.0);
    tip.closeSubpath();
    p.setBrush(QColor(0x1E, 0x29, 0x3B));
    p.drawPath(tip);
    p.restore();
}

void icon_gallery(QPainter &p)
{
    fill_unit_tile(p, Qt::white, QColor(0xF2, 0xF6, 0xF9), false);

    // Vibrant 8-petal iOS-inspired translucent spectrum blossom on crisp white ceramic tile
    static constexpr std::array<QRgb, 8> PETALS = {
        qRgba(0xFF, 0x88, 0x2E, 210), qRgba(0xFA, 0xBE, 0x22, 210),
        qRgba(0x6C, 0xCC, 0x54, 210), qRgba(0x28, 0xBA, 0xAA, 210),
        qRgba(0x36, 0x9C, 0xF4, 210), qRgba(0x6B, 0x66, 0xE0, 210),
        qRgba(0xC2, 0x56, 0xC9, 210), qRgba(0xF2, 0x4E, 0x5A, 210),
    };
    p.save();
    p.translate(50.0, 50.0);
    p.setPen(Qt::NoPen);
    for (int i = 0; i < 8; ++i) {
        p.save();
        p.rotate(i * 45.0);
        p.setBrush(QColor::fromRgba(PETALS[static_cast<std::size_t>(i)]));
        p.drawRoundedRect(QRectF(-10.5, -36.0, 21.0, 31.0), 10.5, 10.5);
        p.restore();
    }
    p.setBrush(QColor(255, 255, 255, 195));
    p.drawEllipse(QPointF(0, 0), 7.5, 7.5);
    p.restore();
}

void icon_papers(QPainter &p)
{
    fill_unit_tile(p, QColor(0xD8, 0x3D, 0x34), QColor(0xAA, 0x1D, 0x18));

    QPainterPath doc;
    doc.moveTo(23, 17);
    doc.lineTo(61, 17);
    doc.lineTo(77, 33);
    doc.lineTo(77, 83);
    doc.lineTo(23, 83);
    doc.closeSubpath();

    p.setPen(Qt::NoPen);
    p.setBrush(QColor(50, 8, 8, 42));
    p.drawPath(doc.translated(0, 3.0));
    p.setBrush(Qt::white);
    p.drawPath(doc);

    QPainterPath fold;
    fold.moveTo(61, 17);
    fold.lineTo(61, 33);
    fold.lineTo(77, 33);
    fold.closeSubpath();
    p.setBrush(QColor(0xF4, 0xCE, 0xCC));
    p.drawPath(fold);

    p.setBrush(QColor(0xD4, 0x34, 0x2B));
    p.drawRoundedRect(QRectF(32, 34, 24, 6.5), 3, 3);
    p.setBrush(QColor(0xA6, 0xB6, 0xC2));
    for (int i = 0; i < 4; ++i)
        p.drawRoundedRect(QRectF(32, 47 + i * 8.5, i == 3 ? 22 : 36, 4.2), 2.1, 2.1);
}

void icon_video(QPainter &p)
{
    fill_unit_tile(p, QColor(0x63, 0x66, 0xF1), QColor(0x37, 0x30, 0xA3));

    p.setPen(Qt::NoPen);
    p.setBrush(QColor(255, 255, 255, 40));
    p.drawRoundedRect(QRectF(17, 22, 66, 56), 14, 14);
    p.setPen(QPen(QColor(255, 255, 255, 95), 1.4));
    p.drawRoundedRect(QRectF(17, 22, 66, 56), 14, 14);

    // Subtle film sprocket accents left & right
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(255, 255, 255, 90));
    for (int i = 0; i < 3; ++i) {
        p.drawRoundedRect(QRectF(22, 30 + i * 16, 5, 8), 2, 2);
        p.drawRoundedRect(QRectF(73, 30 + i * 16, 5, 8), 2, 2);
    }

    QPainterPath play;
    play.moveTo(41, 35);
    play.lineTo(66, 50);
    play.lineTo(41, 65);
    play.closeSubpath();
    p.setBrush(QColor(20, 10, 50, 55));
    p.drawPath(play.translated(0, 2.8));
    p.setBrush(Qt::white);
    p.drawPath(play);
}

void icon_recorder(QPainter &p)
{
    fill_unit_tile(p, QColor(0x1E, 0x29, 0x3B), QColor(0x0B, 0x11, 0x1C));

    p.setPen(QPen(QColor(255, 255, 255, 32), 1.4));
    p.drawLine(QPointF(14, 50), QPointF(86, 50));

    p.setPen(Qt::NoPen);
    constexpr std::array<double, 9> HEIGHTS = {14.0, 26.0, 42.0, 30.0, 60.0, 36.0, 48.0, 24.0, 14.0};
    QLinearGradient bar_g(0, 20, 0, 80);
    bar_g.setColorAt(0.0, QColor(0xFB, 0x71, 0x85));
    bar_g.setColorAt(1.0, QColor(0xEF, 0x44, 0x44));
    p.setBrush(bar_g);
    for (std::size_t i = 0; i < HEIGHTS.size(); ++i) {
        const double x = 14.5 + static_cast<double>(i) * 8.3;
        const double h = HEIGHTS[i];
        p.drawRoundedRect(QRectF(x, 50.0 - h / 2.0, 4.6, h), 2.3, 2.3);
    }
}

void icon_software(QPainter &p)
{
    fill_unit_tile(p, QColor(0x3B, 0x82, 0xF6), QColor(0x1D, 0x4E, 0xD8));

    p.setPen(QPen(QColor(255, 255, 255, 242), 5.0, Qt::SolidLine, Qt::RoundCap));
    p.setBrush(Qt::NoBrush);
    QPainterPath handle;
    handle.moveTo(37, 32);
    handle.cubicTo(37, 16, 63, 16, 63, 32);
    p.drawPath(handle);

    QPainterPath bag;
    bag.moveTo(22, 32);
    bag.lineTo(78, 32);
    bag.lineTo(82, 74);
    bag.cubicTo(82, 79, 79, 82, 74, 82);
    bag.lineTo(26, 82);
    bag.cubicTo(21, 82, 18, 79, 18, 74);
    bag.closeSubpath();

    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0, 22, 72, 48));
    p.drawPath(bag.translated(0, 2.8));
    p.setBrush(QColor(255, 255, 255, 245));
    p.drawPath(bag);

    p.setBrush(QColor(0x1D, 0x4E, 0xD8));
    for (int r = 0; r < 2; ++r) {
        for (int c = 0; c < 2; ++c)
            p.drawRoundedRect(QRectF(36.0 + c * 15.0, 44.0 + r * 15.0, 12.0, 12.0), 3.5, 3.5);
    }
}

void icon_phosh_return(QPainter &p)
{
    fill_unit_tile(p, QColor(0x38, 0xBD, 0xF8), QColor(0x03, 0x69, 0xA1));

    p.setPen(Qt::NoPen);
    for (int r = 0; r < 2; ++r) {
        for (int c = 0; c < 2; ++c) {
            p.setBrush(QColor(10, 35, 70, 38));
            p.drawRoundedRect(QRectF(24.0 + c * 28.0, 26.0 + r * 28.0, 24.0, 24.0), 7.5, 7.5);
            p.setBrush(QColor(255, 255, 255, (r == 0 && c == 0) ? 250 : 210));
            p.drawRoundedRect(QRectF(24.0 + c * 28.0, 24.0 + r * 28.0, 24.0, 24.0), 7.5, 7.5);
        }
    }
}

using PaintFn = void (*)(QPainter &);

enum class SpecKind : std::uint8_t {
    Calls,
    Messages,
    Web,
    Center,
    Welcome,
    Clocks,
    Files,
    Camera,
    Maps,
    Calendar,
    Amberol,
    Lollypop,
    Calculator,
    Weather,
    Settings,
    Terminal,
    Mail,
    Contacts,
    Editor,
    Gallery,
    Papers,
    Video,
    Recorder,
    Software,
    Phosh,
};

struct SpecEntry {
    std::array<const char *, 3> tokens;
    SpecKind kind;
    bool light_surface;
};

constexpr std::array<SpecEntry, 25> SPECS = {{
    {{"org.gnome.calls", "calls", nullptr}, SpecKind::Calls, false},
    {{"chatty", "sm.puri.chatty", nullptr}, SpecKind::Messages, false},
    {{"epiphany", nullptr, nullptr}, SpecKind::Web, false},
    {{"tr.org.pardus.mobil.merkez", nullptr, nullptr}, SpecKind::Center, false},
    {{"tr.org.pardus.mobil.hosgeldin", nullptr, nullptr}, SpecKind::Welcome, false},
    {{"org.gnome.clocks", nullptr, nullptr}, SpecKind::Clocks, true},
    {{"portfolio", "org.gnome.nautilus", nullptr}, SpecKind::Files, true},
    {{"megapixels", "org.gnome.snapshot", nullptr}, SpecKind::Camera, true},
    {{"org.gnome.maps", nullptr, nullptr}, SpecKind::Maps, true},
    {{"org.gnome.calendar", nullptr, nullptr}, SpecKind::Calendar, true},
    {{"amberol", nullptr, nullptr}, SpecKind::Amberol, false},
    {{"lollypop", nullptr, nullptr}, SpecKind::Lollypop, false},
    {{"org.gnome.calculator", nullptr, nullptr}, SpecKind::Calculator, false},
    {{"org.gnome.weather", nullptr, nullptr}, SpecKind::Weather, false},
    {{"org.gnome.settings", "gnome-control-center", nullptr}, SpecKind::Settings, true},
    {{"org.gnome.console", "kgx", "terminal"}, SpecKind::Terminal, false},
    {{"geary", nullptr, nullptr}, SpecKind::Mail, false},
    {{"org.gnome.contacts", nullptr, nullptr}, SpecKind::Contacts, true},
    {{"texteditor", "text-editor", "gedit"}, SpecKind::Editor, true},
    {{"loupe", "org.gnome.eog", nullptr}, SpecKind::Gallery, true},
    {{"papers", "evince", nullptr}, SpecKind::Papers, true},
    {{"clapper", "totem", nullptr}, SpecKind::Video, false},
    {{"soundrecorder", "sound-recorder", nullptr}, SpecKind::Recorder, false},
    {{"org.gnome.software", nullptr, nullptr}, SpecKind::Software, false},
    {{"pardusm-phosh", "phosh", nullptr}, SpecKind::Phosh, false},
}};

const SpecEntry *match_spec(const std::string &desktop_id)
{
    const QString lower = lower_ascii(desktop_id);
    for (const auto &entry : SPECS) {
        for (const char *tok : entry.tokens) {
            if (tok && lower.contains(QLatin1String(tok)))
                return &entry;
        }
    }
    return nullptr;
}

void draw_spec_unit(QPainter &p, SpecKind kind)
{
    const bool needs_inset = (kind == SpecKind::Center || kind == SpecKind::Calculator || kind == SpecKind::Terminal
                              || kind == SpecKind::Files || kind == SpecKind::Camera || kind == SpecKind::Papers
                              || kind == SpecKind::Mail || kind == SpecKind::Software || kind == SpecKind::Video);
    if (needs_inset) {
        p.save();
        p.translate(50.0, 50.0);
        p.scale(0.86, 0.86);
        p.translate(-50.0, -50.0);
    }
    switch (kind) {
    case SpecKind::Calls: icon_calls(p); break;
    case SpecKind::Messages: icon_messages(p); break;
    case SpecKind::Web: icon_web(p); break;
    case SpecKind::Center: icon_pardus_center(p); break;
    case SpecKind::Welcome: icon_pardus_welcome(p); break;
    case SpecKind::Clocks: icon_clocks(p); break;
    case SpecKind::Files: icon_files(p); break;
    case SpecKind::Camera: icon_camera(p); break;
    case SpecKind::Maps: icon_maps(p); break;
    case SpecKind::Calendar: icon_calendar(p); break;
    case SpecKind::Amberol: icon_music(p, false); break;
    case SpecKind::Lollypop: icon_music(p, true); break;
    case SpecKind::Calculator: icon_calculator(p); break;
    case SpecKind::Weather: icon_weather(p); break;
    case SpecKind::Settings: icon_settings(p); break;
    case SpecKind::Terminal: icon_terminal(p); break;
    case SpecKind::Mail: icon_mail(p); break;
    case SpecKind::Contacts: icon_contacts(p); break;
    case SpecKind::Editor: icon_editor(p); break;
    case SpecKind::Gallery: icon_gallery(p); break;
    case SpecKind::Papers: icon_papers(p); break;
    case SpecKind::Video: icon_video(p); break;
    case SpecKind::Recorder: icon_recorder(p); break;
    case SpecKind::Software: icon_software(p); break;
    case SpecKind::Phosh: icon_phosh_return(p); break;
    }
    if (needs_inset)
        p.restore();
}

// Guards against broken full-fill symbolic icons (e.g., loupe-symbolic) turning into solid white blocks.
bool looks_like_solid_block(const QPixmap &pm)
{
    if (pm.isNull())
        return true;
    const QImage img = pm.toImage().convertToFormat(QImage::Format_ARGB32);
    if (img.width() < 4 || img.height() < 4)
        return true;
    int opaque = 0;
    const int total = img.width() * img.height();
    for (int y = 0; y < img.height(); ++y) {
        const auto *row = reinterpret_cast<const QRgb *>(img.constScanLine(y));
        for (int x = 0; x < img.width(); ++x) {
            if (qAlpha(row[x]) > 20)
                ++opaque;
        }
    }
    return static_cast<double>(opaque) / static_cast<double>(total) > 0.85;
}

void draw_monogram(QPainter &p, const QRectF &tile, const QString &title)
{
    QFont f;
    f.setPixelSize(qRound(tile.width() * 0.42));
    f.setWeight(QFont::DemiBold);
    p.setFont(f);
    p.setPen(Qt::white);
    const QLocale loc = shell::i18n::is_turkish_locale() ? QLocale(QLocale::Turkish) : QLocale::c();
    p.drawText(tile, Qt::AlignCenter, loc.toUpper(title.left(1)));
}

}  // namespace

bool has_bespoke_icon(const std::string &desktop_id)
{
    return match_spec(desktop_id) != nullptr;
}

void paint_bespoke_artwork(QPainter &painter, const QRectF &tile, const std::string &desktop_id, const QString &title,
                           const QColor &accent)
{
    painter.save();
    painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform | QPainter::TextAntialiasing);
    const QPainterPath clip = shell::gfx::medallion_path(tile);
    painter.setClipPath(clip);

    if (const SpecEntry *spec = match_spec(desktop_id)) {
        painter.save();
        painter.translate(tile.topLeft());
        painter.scale(tile.width() / 100.0, tile.height() / 100.0);
        draw_spec_unit(painter, spec->kind);
        painter.restore();
        painter.setClipping(false);
        draw_glaze_rim(painter, tile, spec->light_surface);
        painter.restore();
        return;
    }

    QLinearGradient fill(tile.topLeft(), tile.bottomRight());
    fill.setColorAt(0.0, accent.lighter(128));
    fill.setColorAt(1.0, accent.darker(108));
    painter.fillRect(tile, fill);
    draw_monogram(painter, tile, title);
    painter.setClipping(false);
    draw_glaze_rim(painter, tile, false);
    painter.restore();
}

QPixmap render_tile_face(const std::string &desktop_id, const QString &title, const QIcon &theme_icon,
                         bool symbolic_theme, const QColor &accent, double edge_px, qreal dpr)
{
    QPixmap pixmap((QSizeF(edge_px, edge_px) * dpr).toSize());
    pixmap.setDevicePixelRatio(dpr);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform | QPainter::TextAntialiasing);
    const QRectF tile(0.0, 0.0, edge_px, edge_px);
    const QPainterPath clip = shell::gfx::medallion_path(tile);

    if (const SpecEntry *spec = match_spec(desktop_id)) {
        painter.save();
        painter.setClipPath(clip);
        painter.translate(tile.topLeft());
        painter.scale(tile.width() / 100.0, tile.height() / 100.0);
        draw_spec_unit(painter, spec->kind);
        painter.restore();
        draw_glaze_rim(painter, tile, spec->light_surface);
        return pixmap;
    }

    const bool use_color_theme = !theme_icon.isNull() && !symbolic_theme;
    const QPixmap sym_pm = (symbolic_theme && !theme_icon.isNull())
                               ? theme_icon.pixmap(QSize(qRound(edge_px * 0.48), qRound(edge_px * 0.48)), dpr)
                               : QPixmap();
    const bool valid_symbolic = symbolic_theme && !looks_like_solid_block(sym_pm);
    const bool light_surface = use_color_theme;

    painter.save();
    painter.setClipPath(clip);
    QLinearGradient fill(tile.topLeft(), tile.bottomRight());
    if (light_surface) {
        fill.setColorAt(0.0, Qt::white);
        fill.setColorAt(1.0, QColor(0xEE, 0xF3, 0xF6));
    } else {
        fill.setColorAt(0.0, accent.lighter(126));
        fill.setColorAt(0.55, accent.lighter(106));
        fill.setColorAt(1.0, accent.darker(108));
    }
    painter.fillRect(tile, fill);

    if (use_color_theme) {
        const int sz = qRound(edge_px * 0.72);
        const QPixmap pm = theme_icon.pixmap(QSize(sz, sz), dpr);
        if (!pm.isNull()) {
            const QSizeF logical = pm.deviceIndependentSize();
            painter.drawPixmap(QPointF(tile.center().x() - logical.width() / 2.0,
                                       tile.center().y() - logical.height() / 2.0),
                               pm);
        }
    } else if (valid_symbolic) {
        const QPixmap tinted = shell::gfx::tint_pixmap(sym_pm, Qt::white);
        if (!tinted.isNull()) {
            const QSizeF logical = tinted.deviceIndependentSize();
            painter.drawPixmap(QPointF(tile.center().x() - logical.width() / 2.0,
                                       tile.center().y() - logical.height() / 2.0),
                               tinted);
        }
    } else {
        draw_monogram(painter, tile, title);
    }
    painter.restore();

    draw_glaze_rim(painter, tile, light_surface);
    return pixmap;
}

}  // namespace shell::icons
