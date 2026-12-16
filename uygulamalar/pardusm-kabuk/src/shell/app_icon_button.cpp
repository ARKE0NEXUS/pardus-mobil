#include "shell/app_icon_button.h"

#include "common/painter_utils.h"
#include "common/theme.h"
#include "common/translator.h"
#include "core/layout_catalog.h"

#include <QFileInfo>
#include <QFontMetricsF>
#include <QLinearGradient>
#include <QLocale>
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
    const QString sym_name = name + QStringLiteral("-symbolic");
    if (QIcon::hasThemeIcon(sym_name)) {
        symbolic = true;
        return QIcon::fromTheme(sym_name);
    }
    if (QIcon::hasThemeIcon(name))
        return QIcon::fromTheme(name);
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

    glyph_path_ = shell::layout::icon_path(app_.id);
    bool symbolic = false;
    if (!glyph_path_.empty()) {
        kind_ = IconKind::BuiltinSvg;
    } else if (theme_icon_ = load_theme_icon(QString::fromStdString(app_.icon), symbolic); !theme_icon_.isNull()) {
        kind_ = symbolic ? IconKind::SymbolicTheme : IconKind::ColorTheme;
    } else {
        kind_ = IconKind::InitialLetter;
    }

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
    return {qRound(86 * ui_scale_), qRound(104 * ui_scale_)};
}

QRectF AppIconButton::tile_rect() const
{
    const double edge = TILE_SIZE * ui_scale_;
    return {(width() - edge) / 2.0, 8.0 * ui_scale_, edge, edge};
}

void AppIconButton::animate_entrance(int delay_ms)
{
    anim_scale_ = shell::core::SpringValue(0.6, 0.6);
    anim_opacity_ = shell::core::SpringValue(0.0, 0.0);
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

void AppIconButton::draw_foreground(QPainter &painter, const QRectF &tile, qreal dpr) const
{
    switch (kind_) {
    case IconKind::BuiltinSvg: {
        const double size = tile.width() * 0.47;
        shell::gfx::draw_glyph(
            painter, glyph_path_,
            QRectF(tile.center().x() - size / 2.0, tile.center().y() - size / 2.0, size, size), Qt::white);
        break;
    }
    case IconKind::SymbolicTheme: {
        const int px_size = qRound(tile.width() * 0.47);
        const QPixmap tinted = shell::gfx::tint_pixmap(theme_icon_.pixmap(QSize(px_size, px_size), dpr), Qt::white);
        if (!tinted.isNull()) {
            const QSizeF logical = tinted.deviceIndependentSize();
            painter.drawPixmap(
                QPointF(tile.center().x() - logical.width() / 2.0, tile.center().y() - logical.height() / 2.0),
                tinted);
        }
        break;
    }
    case IconKind::ColorTheme: {
        const int px_size = qRound(tile.width() * 0.74);
        const QPixmap icon_pm = theme_icon_.pixmap(QSize(px_size, px_size), dpr);
        if (!icon_pm.isNull()) {
            const QSizeF logical = icon_pm.deviceIndependentSize();
            painter.drawPixmap(
                QPointF(tile.center().x() - logical.width() / 2.0, tile.center().y() - logical.height() / 2.0),
                icon_pm);
        }
        break;
    }
    case IconKind::InitialLetter: {
        QFont f = font();
        f.setPixelSize(qRound(tile.width() * 0.42));
        f.setWeight(QFont::DemiBold);
        painter.setFont(f);
        painter.setPen(Qt::white);
        const QLocale loc = shell::i18n::is_turkish_locale() ? QLocale(QLocale::Turkish) : QLocale::c();
        painter.drawText(tile, Qt::AlignCenter, loc.toUpper(title_.left(1)));
        break;
    }
    }
}

QPixmap AppIconButton::render_face(qreal dpr) const
{
    const double edge = TILE_SIZE * ui_scale_;
    QPixmap pixmap((QSizeF(edge, edge) * dpr).toSize());
    pixmap.setDevicePixelRatio(dpr);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform | QPainter::TextAntialiasing);
    const QRectF tile(0, 0, edge, edge);
    QLinearGradient fill(tile.topLeft(), tile.bottomLeft());
    if (kind_ == IconKind::ColorTheme) {
        fill.setColorAt(0, QColor(237, 245, 247, 52));
        fill.setColorAt(1, QColor(237, 245, 247, 22));
    } else {
        fill.setColorAt(0, accent_.lighter(122));
        fill.setColorAt(1, accent_.darker(106));
    }
    painter.setPen(Qt::NoPen);
    painter.setBrush(fill);
    painter.drawPath(shell::gfx::squircle_path(tile));

    QLinearGradient highlight(tile.topLeft(), tile.bottomLeft());
    highlight.setColorAt(0, QColor(255, 255, 255, 70));
    highlight.setColorAt(0.5, QColor(255, 255, 255, 12));
    highlight.setColorAt(1, QColor(0, 0, 0, 30));
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(QBrush(highlight), 1.0));
    painter.drawPath(shell::gfx::squircle_path(tile.adjusted(0.5, 0.5, -0.5, -0.5)));
    draw_foreground(painter, tile, dpr);
    return pixmap;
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
    shell::gfx::draw_soft_shadow(painter, QRectF(pad, pad, edge, edge), 4.0 * ui_scale_);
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
        painter.setBrush(QColor(255, 255, 255, 34));
        painter.drawPath(shell::gfx::squircle_path(tile));
    }
    if (hasFocus()) {
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(shell::theme::ACCENT, 2.0));
        painter.drawPath(shell::gfx::squircle_path(tile.adjusted(-4, -4, 4, 4)));
    }
    painter.restore();

    QFont f = font();
    f.setPixelSize(qRound(13 * ui_scale_));
    f.setWeight(QFont::Medium);
    painter.setFont(f);
    const QString elided = QFontMetricsF(f).elidedText(title_, Qt::ElideRight, width() - 4);
    const QRectF label_rect(0, tile.bottom() + 9.0 * ui_scale_, width(), 20.0 * ui_scale_);
    painter.setPen(QColor(0, 0, 0, 120));
    painter.drawText(label_rect.translated(0, 1), Qt::AlignHCenter | Qt::AlignTop, elided);
    painter.setPen(shell::theme::TEXT_PRIMARY);
    painter.drawText(label_rect, Qt::AlignHCenter | Qt::AlignTop, elided);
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
