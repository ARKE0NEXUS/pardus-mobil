#include "shell/app_icon_button.h"

#include "common/painter_utils.h"
#include "common/theme.h"
#include "core/layout_catalog.h"
#include "shell/app_icon_painter.h"

#include <QFileInfo>
#include <QPainter>

#include <algorithm>

namespace {

QIcon load_theme_icon(const QString &name, bool &symbolic)
{
    symbolic = false;
    if (name.isEmpty())
        return {};
    if (name.startsWith(QLatin1Char('/')))
        return QFileInfo::exists(name) ? QIcon(name) : QIcon{};
    if (QIcon::hasThemeIcon(name))
        return QIcon::fromTheme(name);
    const QString sym_name = name + QStringLiteral("-symbolic");
    if (QIcon::hasThemeIcon(sym_name)) {
        symbolic = true;
        return QIcon::fromTheme(sym_name);
    }
    return {};
}

}  // namespace

AppIconButton::AppIconButton(shell::desktop::AppEntry app, QWidget *parent)
    : QAbstractButton(parent), app_(std::move(app))
{
    title_ = QString::fromStdString(app_.name);
    accent_ = QColor(QLatin1String(shell::layout::ICON_COLORS[shell::layout::color_index(app_.id)]));
    setAccessibleName(title_);
    setToolTip(title_);
    setFocusPolicy(Qt::TabFocus);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);

    if (!shell::icons::has_bespoke_icon(app_.id))
        theme_icon_ = load_theme_icon(QString::fromStdString(app_.icon), symbolic_theme_);

    timer_.setTimerType(Qt::PreciseTimer);
    timer_.setInterval(16);
    connect(&timer_, &QTimer::timeout, this, &AppIconButton::step_animation);
    connect(this, &QAbstractButton::pressed, this, [this] {
        anim_scale_.target = 0.86;
        start_animation();
    });
    connect(this, &QAbstractButton::released, this, [this] {
        anim_scale_.target = 1.0;
        start_animation();
    });
}

QSize AppIconButton::sizeHint() const
{
    const int w = qRound((show_label_ ? 86 : 74) * ui_scale_);
    const int h = qRound((show_label_ ? 104 : 76) * ui_scale_);
    return {w, h};
}

QRectF AppIconButton::tile_rect() const
{
    const double edge = TILE_SIZE * ui_scale_;
    const double top = show_label_ ? (4.0 * ui_scale_) : (height() - edge) / 2.0;
    return {(width() - edge) / 2.0, top, edge, edge};
}

void AppIconButton::set_show_label(bool show)
{
    if (show_label_ == show)
        return;
    show_label_ = show;
    setFixedSize(sizeHint());
    updateGeometry();
    update();
}

void AppIconButton::animate_entrance(int delay_ms)
{
    anim_scale_ = shell::core::SpringValue(0.90, 0.90);
    anim_opacity_ = shell::core::SpringValue(0.88, 0.88);
    update();
    QTimer::singleShot(delay_ms, this, [this] {
        anim_scale_.target = isDown() ? 0.86 : 1.0;
        anim_opacity_.target = 1.0;
        start_animation();
    });
}

void AppIconButton::start_animation()
{
    if (!timer_.isActive()) {
        clock_.start();
        timer_.start();
    }
}

void AppIconButton::step_animation()
{
    const double dt = static_cast<double>(clock_.restart()) / 1000.0;
    const bool scale_done = spring_.advance(anim_scale_, dt, 0.0008);
    const bool opacity_done = fade_spring_.advance(anim_opacity_, dt, 0.002);
    if (scale_done && opacity_done)
        timer_.stop();
    update();
}

QPixmap AppIconButton::render_face(qreal dpr) const
{
    return shell::icons::render_tile_face(app_.id, title_, theme_icon_, symbolic_theme_, accent_,
                                          TILE_SIZE * ui_scale_, dpr);
}

QPixmap AppIconButton::cached_tile(qreal dpr) const
{
    if (!cache_.isNull() && cache_dpr_ == dpr)
        return cache_;
    const double edge = TILE_SIZE * ui_scale_;
    const double pad = SHADOW_PAD * ui_scale_;
    const double total = edge + 2.0 * pad;
    QPixmap pixmap((QSizeF(total, total) * dpr).toSize());
    pixmap.setDevicePixelRatio(dpr);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    const QColor shadow_tint = shell::layout::is_light_ceramic_tile(app_.id) ? shell::theme::SHADOW_SLATE
                                                                             : accent_.darker(145);
    shell::gfx::draw_soft_shadow(painter, QRectF(pad, pad, edge, edge), 3.2 * ui_scale_, 5, 6, shadow_tint);
    painter.drawPixmap(QPointF(pad, pad), render_face(dpr));
    cache_ = pixmap;
    cache_dpr_ = dpr;
    return pixmap;
}

void AppIconButton::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform | QPainter::TextAntialiasing);
    painter.setOpacity(std::clamp(anim_opacity_.value, 0.0, 1.0));
    const qreal dpr = devicePixelRatioF();
    const QRectF tile = tile_rect();
    const QPointF center = tile.center();
    const double scale = anim_scale_.value;

    painter.save();
    painter.translate(center);
    painter.scale(scale, scale);
    painter.translate(-center);
    painter.drawPixmap(QPointF(tile.left() - SHADOW_PAD * ui_scale_, tile.top() - SHADOW_PAD * ui_scale_),
                       cached_tile(dpr));
    if (isDown()) {
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(19, 34, 43, 30));
        painter.drawPath(shell::gfx::medallion_path(tile));
    }
    if (hasFocus()) {
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(shell::theme::ACCENT, 2.2));
        painter.drawPath(shell::gfx::medallion_path(tile.adjusted(-4, -4, 4, 4)));
    }
    painter.restore();

    if (!show_label_)
        return;

    QFont f = font();
    f.setPixelSize(qRound(11.5 * ui_scale_));
    f.setWeight(QFont::DemiBold);
    painter.setFont(f);
    const QRectF label_rect(2.0, tile.bottom() + 6.0 * ui_scale_, width() - 4.0, 34.0 * ui_scale_);
    const int flags = Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap;
    painter.setPen(QColor(255, 255, 255, 215));
    painter.drawText(label_rect.translated(0, 0.9), flags, title_);
    painter.setPen(shell::theme::TEXT_PRIMARY);
    painter.drawText(label_rect, flags, title_);
}

void AppIconButton::set_scale_factor(double factor)
{
    if (qFuzzyCompare(factor, ui_scale_))
        return;
    ui_scale_ = factor;
    cache_ = QPixmap();
    setFixedSize(sizeHint());
    updateGeometry();
    update();
}
