#include "shell/recent_apps_view.h"

#include "common/dbus_contract.h"
#include "common/log.h"
#include "common/painter_utils.h"
#include "common/theme.h"
#include "core/layout_catalog.h"
#include "platform/toplevel_tracker.h"
#include "shell/app_icon_painter.h"

#include <QDBusConnection>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLinearGradient>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QScrollArea>
#include <QScroller>
#include <QVBoxLayout>

#include <algorithm>
#include <array>
#include <cmath>
#include <string>

namespace {

std::string normalize_desktop_id(const std::string &app_id)
{
    if (app_id.size() >= 8 && app_id.compare(app_id.size() - 8, 8, ".desktop") == 0)
        return app_id;
    return app_id + ".desktop";
}

}  // namespace

RecentCard::RecentCard(const shell::recents::RecentCard &card, QWidget *parent)
    : QWidget(parent), card_(card)
{
    const QString title = card_.title.empty()
                              ? (card_.app_id.empty() ? tr("Application") : QString::fromStdString(card_.app_id))
                              : QString::fromStdString(card_.title);
    setAccessibleName(tr("Open application: %1").arg(title));
    setFixedSize(170, 310);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(2, 2, 2, 4);
    root->setSpacing(6);

    // Clean full-width app icon + title header above the vertical card (pin/close sit inside card top-right)
    auto *top_row = new QHBoxLayout;
    top_row->setContentsMargins(28, 3, 2, 3);
    top_row->setSpacing(4);

    auto *name_lbl = new QLabel(title, this);
    name_lbl->setStyleSheet(QStringLiteral("color: #13222B; font-size: 12px; font-weight: 700;"));
    top_row->addWidget(name_lbl, 1);
    root->addLayout(top_row);

    auto *card_controls = new QHBoxLayout;
    card_controls->setContentsMargins(8, 6, 10, 0);
    card_controls->setSpacing(5);
    card_controls->addStretch(1);

    auto *pin_btn = new QPushButton(card_.pinned ? QStringLiteral("★") : QStringLiteral("☆"), this);
    pin_btn->setAccessibleName(card_.pinned ? tr("Unpin application") : tr("Pin application"));
    pin_btn->setFixedSize(22, 22);
    pin_btn->setStyleSheet(card_.pinned
                               ? QStringLiteral(
                                     "QPushButton { color: #FFFFFF; background: #0284C7; border: none;"
                                     " border-radius: 8px; font-size: 11px; font-weight: 700; }")
                               : QStringLiteral(
                                     "QPushButton { color: #475569; background: rgba(255,255,255,232);"
                                     " border: 1px solid rgba(15,23,42,18); border-radius: 8px; font-size: 11px; }"));
    connect(pin_btn, &QPushButton::clicked, this, [this] { Q_EMIT pin_toggled(card_.id); });

    auto *close_btn = new QPushButton(QStringLiteral("×"), this);
    close_btn->setAccessibleName(tr("Close application"));
    close_btn->setFixedSize(22, 22);
    close_btn->setStyleSheet(shell::theme::round_close_style(11));
    connect(close_btn, &QPushButton::clicked, this, [this] { Q_EMIT close_requested(card_.id); });

    card_controls->addWidget(pin_btn);
    card_controls->addWidget(close_btn);
    root->addLayout(card_controls);
    root->addStretch(1);
}

void RecentCard::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    const double opacity = std::clamp(1.0 + drag_dy_ / 180.0, 0.25, 1.0);
    painter.setOpacity(opacity);
    painter.translate(0.0, drag_dy_);

    const std::string desktop_id = normalize_desktop_id(card_.app_id);
    const QColor accent(QString::fromLatin1(shell::layout::ICON_COLORS[shell::layout::color_index(desktop_id)]));
    const QString title = card_.title.empty() ? QString::fromStdString(card_.app_id)
                                              : QString::fromStdString(card_.title);

    // Floating 24x24 bespoke app icon left of the header title
    const QRectF header_icon(2.0, 1.0, 24.0, 24.0);
    shell::icons::paint_bespoke_artwork(painter, header_icon, desktop_id, title, accent);

    // Tall phone-proportioned rounded app screen preview card
    const QRectF frame(2.0, 31.0, width() - 4.0, height() - 35.0);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(0x10, 0x24, 0x30, 22));
    painter.drawRoundedRect(frame.translated(0.0, 5.0), 24.0, 24.0);

    QPainterPath card_clip;
    card_clip.addRoundedRect(frame, 22.0, 22.0);
    painter.save();
    painter.setClipPath(card_clip);

    QLinearGradient page_bg(frame.topLeft(), frame.bottomLeft());
    page_bg.setColorAt(0.0, QColor(0xF6, 0xF7, 0xF9));
    page_bg.setColorAt(1.0, QColor(0xED, 0xF1, 0xF4));
    painter.fillRect(frame, page_bg);

    painter.fillRect(QRectF(frame.left(), frame.top(), frame.width(), 48.0), Qt::white);
    painter.setPen(QPen(QColor(19, 34, 43, 14), 1.0));
    painter.drawLine(QPointF(frame.left(), frame.top() + 48.0), QPointF(frame.right(), frame.top() + 48.0));
    QFont sf;
    sf.setPixelSize(8);
    sf.setWeight(QFont::Bold);
    painter.setFont(sf);
    painter.setPen(shell::theme::TEXT_SECONDARY);
    painter.drawText(QRectF(frame.left() + 12.0, frame.top() + 8.0, 42.0, 12.0), Qt::AlignLeft, QStringLiteral("23:28"));
    QFont hdr_f;
    hdr_f.setPixelSize(11);
    hdr_f.setWeight(QFont::Bold);
    painter.setFont(hdr_f);
    painter.setPen(shell::theme::TEXT_PRIMARY);
    const QString preview_title =
        QFontMetricsF(hdr_f).elidedText(title, Qt::ElideRight, std::max(40.0, frame.width() - 78.0));
    painter.drawText(QRectF(frame.left() + 12.0, frame.top() + 23.0, frame.width() - 76.0, 20.0),
                     Qt::AlignLeft | Qt::AlignVCenter, preview_title);

    const std::string lower_id = QString::fromStdString(desktop_id).toLower().toStdString();
    if (lower_id.find("maps") != std::string::npos) {
        const QRectF map_rect(frame.left(), frame.top() + 48.0, frame.width(), frame.height() - 48.0);
        painter.fillRect(map_rect, QColor(0xF3, 0xEC, 0xDF));
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(0xB4, 0xE2, 0xE9));
        painter.drawRoundedRect(QRectF(map_rect.left() - 16.0, map_rect.bottom() - 110.0, 100.0, 130.0), 42.0, 42.0);
        painter.setBrush(QColor(0x88, 0xD4, 0x98));
        painter.drawRoundedRect(QRectF(map_rect.left() + 16.0, map_rect.top() + 18.0, 62.0, 44.0), 12.0, 12.0);
        painter.setPen(QPen(Qt::white, 8.0, Qt::SolidLine, Qt::RoundCap));
        painter.drawLine(QPointF(map_rect.left(), map_rect.top() + 80.0),
                         QPointF(map_rect.right(), map_rect.top() + 104.0));
        painter.setPen(QPen(shell::theme::ACCENT, 6.5, Qt::SolidLine, Qt::RoundCap));
        painter.drawLine(QPointF(map_rect.left() + 38.0, map_rect.bottom()),
                         QPointF(map_rect.right() - 28.0, map_rect.top()));
        const QRectF pin(map_rect.center().x() - 18.0, map_rect.center().y() - 24.0, 36.0, 36.0);
        shell::icons::paint_bespoke_artwork(painter, pin, desktop_id, title, accent);
    } else if (lower_id.find("console") != std::string::npos || lower_id.find("terminal") != std::string::npos) {
        const QRectF term_rect(frame.left(), frame.top() + 48.0, frame.width(), frame.height() - 48.0);
        painter.fillRect(term_rect, QColor(0x13, 0x1D, 0x24));
        painter.setPen(Qt::NoPen);
        const std::array<double, 5> widths = {78.0, 104.0, 62.0, 92.0, 50.0};
        for (int i = 0; i < 5; ++i) {
            painter.setBrush(i == 0 ? shell::theme::ACCENT : QColor(255, 255, 255, 115));
            painter.drawRoundedRect(QRectF(term_rect.left() + 14.0, term_rect.top() + 16.0 + i * 20.0,
                                           widths[static_cast<std::size_t>(i)], 6.0),
                                    3.0, 3.0);
        }
    } else {
        const QRectF c1(frame.left() + 10.0, frame.top() + 58.0, frame.width() - 20.0, 96.0);
        painter.setBrush(Qt::white);
        painter.setPen(QPen(QColor(19, 34, 43, 12), 1.0));
        painter.drawRoundedRect(c1, 13.0, 13.0);
        for (int i = 0; i < 3; ++i) {
            const double ry = c1.top() + 10.0 + i * 28.0;
            painter.setPen(Qt::NoPen);
            painter.setBrush(i == 0 ? shell::theme::ACCENT
                                    : (i == 1 ? QColor(0x22, 0xC5, 0x5E) : QColor(0x63, 0x66, 0xF1)));
            painter.drawRoundedRect(QRectF(c1.left() + 10.0, ry, 16.0, 16.0), 4.5, 4.5);
            painter.setBrush(QColor(0x0F, 0x17, 0x2A, 28));
            painter.drawRoundedRect(QRectF(c1.left() + 33.0, ry + 5.0, 56.0 - i * 8.0, 5.5), 2.5, 2.5);
            painter.setBrush(i < 2 ? QColor(0x00, 0x7A, 0xFF) : QColor(0x0F, 0x17, 0x2A, 28));
            painter.drawRoundedRect(QRectF(c1.right() - 32.0, ry + 2.0, 22.0, 12.0), 6.0, 6.0);
            painter.setBrush(Qt::white);
            painter.drawEllipse(QRectF(i < 2 ? c1.right() - 22.0 : c1.right() - 30.0, ry + 3.5, 9.0, 9.0));
        }

        const QRectF c2(frame.left() + 10.0, c1.bottom() + 10.0, frame.width() - 20.0, 86.0);
        painter.setBrush(Qt::white);
        painter.setPen(QPen(QColor(19, 34, 43, 12), 1.0));
        painter.drawRoundedRect(c2, 13.0, 13.0);
        const QRectF emblem(c2.center().x() - 20.0, c2.center().y() - 20.0, 40.0, 40.0);
        shell::icons::paint_bespoke_artwork(painter, emblem, desktop_id, title, accent);
    }

    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(0x13, 0x22, 0x2B, 64));
    painter.drawRoundedRect(QRectF(frame.center().x() - 26.0, frame.bottom() - 10.0, 52.0, 3.0), 1.5, 1.5);
    painter.restore();

    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(card_.active ? shell::theme::ACCENT : QColor(255, 255, 255, 235),
                        card_.active ? 2.2 : 1.1));
    painter.drawRoundedRect(frame, 22.0, 22.0);
}

void RecentCard::mousePressEvent(QMouseEvent *ev)
{
    if (ev->button() == Qt::LeftButton) {
        dragging_ = true;
        drag_origin_ = ev->position();
        drag_dy_ = 0.0;
        drag_timer_.start();
    }
    QWidget::mousePressEvent(ev);
}

void RecentCard::mouseMoveEvent(QMouseEvent *ev)
{
    if (dragging_) {
        const double dy = ev->position().y() - drag_origin_.y();
        drag_dy_ = std::min(0.0, dy);
        update();
    }
    QWidget::mouseMoveEvent(ev);
}

void RecentCard::mouseReleaseEvent(QMouseEvent *ev)
{
    if (ev->button() == Qt::LeftButton && dragging_) {
        dragging_ = false;
        const QPointF delta = ev->position() - drag_origin_;
        const double dt = std::max(1.0, static_cast<double>(drag_timer_.elapsed()));
        const double vy = delta.y() / dt;
        drag_dy_ = 0.0;
        update();
        if (shell::recents::is_swipe_up_close(delta.y(), vy)) {
            Q_EMIT close_requested(card_.id);
            return;
        }
        if (std::abs(delta.x()) < 16.0 && std::abs(delta.y()) < 16.0) {
            Q_EMIT activated(card_.id);
            return;
        }
    }
    QWidget::mouseReleaseEvent(ev);
}

RecentAppsView::RecentAppsView(ToplevelTracker *tracker, bool register_dbus, QWidget *parent)
    : QWidget(parent), tracker_(tracker)
{
    setWindowTitle(tr("Pardus Mobile recent apps"));
    setAccessibleName(tr("Recent applications screen"));
    setAttribute(Qt::WA_TranslucentBackground);
    resize(390, 844);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(14, 38, 14, 28);
    root->setSpacing(10);

    auto *header_row = new QHBoxLayout;
    header_row->setSpacing(6);
    title_label_ = new QLabel(tr("Recent Apps"), this);
    title_label_->setStyleSheet(QStringLiteral("color: #13222B; font-size: 16px; font-weight: 700;"));

    auto *close_view_btn = new QPushButton(tr("Close"), this);
    close_view_btn->setAccessibleName(tr("Close recent applications"));
    close_view_btn->setMinimumHeight(30);
    close_view_btn->setStyleSheet(QStringLiteral(
        "QPushButton { color: #13222B; background: rgba(255,255,255,215); border: 1px solid rgba(19,34,43,22);"
        " border-radius: 15px; padding: 3px 12px; font-size: 12px; font-weight: 600; }"
        "QPushButton:pressed { background: rgba(224,242,244,230); }"));
    connect(close_view_btn, &QPushButton::clicked, this, &RecentAppsView::Kapat);

    header_row->addWidget(title_label_, 1);
    header_row->addWidget(close_view_btn);
    root->addLayout(header_row);

    scroll_area_ = new QScrollArea(this);
    scroll_area_->setFrameShape(QFrame::NoFrame);
    scroll_area_->setWidgetResizable(true);
    scroll_area_->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll_area_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll_area_->setAutoFillBackground(false);
    scroll_area_->viewport()->setAutoFillBackground(false);
    scroll_area_->setStyleSheet(QStringLiteral("QScrollArea { background: transparent; border: none; }"));
    scroll_area_->viewport()->setStyleSheet(QStringLiteral("background: transparent;"));
    QScroller::grabGesture(scroll_area_->viewport(), QScroller::TouchGesture);

    strip_widget_ = new QWidget(scroll_area_);
    strip_widget_->setAutoFillBackground(false);
    strip_widget_->setStyleSheet(QStringLiteral("background: transparent;"));
    grid_layout_ = new QGridLayout(strip_widget_);
    grid_layout_->setContentsMargins(2, 6, 2, 12);
    grid_layout_->setHorizontalSpacing(10);
    grid_layout_->setVerticalSpacing(16);
    grid_layout_->setAlignment(Qt::AlignTop | Qt::AlignHCenter);
    scroll_area_->setWidget(strip_widget_);
    root->addWidget(scroll_area_, 1);

    // Floating crisp white circular Close-All '×' orb centered near bottom
    close_all_btn_ = new QPushButton(QStringLiteral("×"), this);
    close_all_btn_->setAccessibleName(tr("Close all applications"));
    close_all_btn_->setFixedSize(52, 52);
    close_all_btn_->setStyleSheet(QStringLiteral(
        "QPushButton { color: #0F172A; background: rgba(255,255,255,240);"
        " border: 1px solid rgba(15,23,42,20); border-radius: 14px;"
        " font-size: 22px; font-weight: 500; }"
        "QPushButton:pressed { background: #E0F2FE; }"));
    connect(close_all_btn_, &QPushButton::clicked, this, [this] {
        if (tracker_)
            close_unpinned(tracker_->windows());
    });
    auto *bottom_row = new QHBoxLayout;
    bottom_row->addStretch(1);
    bottom_row->addWidget(close_all_btn_);
    bottom_row->addStretch(1);
    root->addLayout(bottom_row);

    if (tracker_) {
        connect(tracker_, &ToplevelTracker::changed, this, &RecentAppsView::sync_from_tracker);
        sync_from_tracker();
    } else {
        shell::core::WindowList empty_list;
        refresh_from_list(empty_list);
    }

    if (register_dbus) {
        QDBusConnection bus = QDBusConnection::sessionBus();
        if (bus.isConnected()) {
            dbus_ready_ = bus.registerService(shell::dbus::RECENTS_SERVICE)
                          && bus.registerObject(shell::dbus::RECENTS_PATH, this,
                                                QDBusConnection::ExportScriptableSlots);
        }
    }
}

void RecentAppsView::set_layer_shell(bool enabled)
{
    layer_shell_ = enabled;
    const auto yn = [](bool b) { return b ? QStringLiteral("yes") : QStringLiteral("no"); };
    const bool has_wm = tracker_ && tracker_->is_ready();
    shell::log_line(QStringLiteral("PARDUSM-RECENTS ready: layer-shell=%1 dbus=%2 window-mgmt=%3")
                        .arg(yn(layer_shell_), yn(dbus_ready_), yn(has_wm)));
}

void RecentAppsView::sync_from_tracker()
{
    if (!tracker_)
        return;
    refresh_from_list(tracker_->windows());
}

void RecentAppsView::refresh_from_list(const shell::core::WindowList &windows)
{
    model_.prune_closed(windows);
    const auto cards = model_.build_cards(windows);
    card_count_ = static_cast<int>(cards.size());

    title_label_->setText(cards.empty() ? tr("Recent Apps") : tr("Recent Apps (%1)").arg(cards.size()));
    close_all_btn_->setVisible(!model_.closable_ids(windows).empty());

    shell::theme::clear_layout(grid_layout_);
    if (cards.empty()) {
        auto *empty_box = new QWidget(strip_widget_);
        auto *empty_layout = new QVBoxLayout(empty_box);
        empty_layout->setAlignment(Qt::AlignCenter);
        empty_layout->setSpacing(14);
        auto *empty_lbl = new QLabel(tr("No open applications"), empty_box);
        empty_lbl->setAlignment(Qt::AlignCenter);
        empty_lbl->setStyleSheet(QStringLiteral("color: #445D6B; font-size: 16px;"));
        auto *home_btn = new QPushButton(tr("Go to home screen"), empty_box);
        home_btn->setAccessibleName(tr("Go to home screen"));
        home_btn->setMinimumHeight(44);
        home_btn->setStyleSheet(shell::theme::primary_button_style(14));
        connect(home_btn, &QPushButton::clicked, this, &RecentAppsView::return_home);
        empty_layout->addWidget(empty_lbl);
        empty_layout->addWidget(home_btn, 0, Qt::AlignCenter);
        grid_layout_->addWidget(empty_box, 0, 0, 1, 2, Qt::AlignCenter);
        return;
    }

    for (std::size_t idx = 0; idx < cards.size(); ++idx) {
        auto *card = new RecentCard(cards[idx], strip_widget_);
        connect(card, &RecentCard::activated, this, &RecentAppsView::activate_card);
        connect(card, &RecentCard::close_requested, this, &RecentAppsView::close_card);
        connect(card, &RecentCard::pin_toggled, this, &RecentAppsView::toggle_card_pin);
        grid_layout_->addWidget(card, static_cast<int>(idx / 2), static_cast<int>(idx % 2),
                                Qt::AlignTop | Qt::AlignHCenter);
    }
}

void RecentAppsView::close_unpinned(const shell::core::WindowList &windows)
{
    const auto targets = model_.closable_ids(windows);
    if (tracker_) {
        for (const std::uint32_t id : targets)
            tracker_->close_window(id);
    }
    shell::log_line(QStringLiteral("PARDUSM-RECENTS close all: %1 windows").arg(targets.size()));
    if (model_.pinned_count() == 0)
        return_home();
}

void RecentAppsView::activate_card(std::uint32_t id)
{
    shell::dbus::notify_shell(QStringLiteral("UygulamayaDon"));
    if (tracker_)
        tracker_->activate_window(id);
    Kapat();
}

void RecentAppsView::close_card(std::uint32_t id)
{
    model_.set_pinned(id, false);
    if (tracker_)
        tracker_->close_window(id);
}

void RecentAppsView::toggle_card_pin(std::uint32_t id)
{
    model_.toggle_pinned(id);
    sync_from_tracker();
}

void RecentAppsView::return_home()
{
    if (tracker_)
        tracker_->minimize_all();
    shell::dbus::notify_shell(QStringLiteral("AnaEkranaDon"));
    Kapat();
}

void RecentAppsView::Ac()
{
    sync_from_tracker();
    show();
    raise();
    activateWindow();
    shell::log_line(QStringLiteral("PARDUSM-RECENTS screen: open (cards=%1)").arg(card_count_));
}

void RecentAppsView::Kapat()
{
    if (!isVisible())
        return;
    hide();
    shell::log_line(QStringLiteral("PARDUSM-RECENTS screen: closed"));
}

void RecentAppsView::Degistir()
{
    if (isVisible())
        Kapat();
    else
        Ac();
}

int RecentAppsView::AcikSayisi() const
{
    return card_count_;
}

void RecentAppsView::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    shell::gfx::paint_daylight_wallpaper(painter, size(), false);
    painter.fillRect(rect(), QColor(255, 255, 255, 118));
}

void RecentAppsView::keyPressEvent(QKeyEvent *ev)
{
    if (ev->key() == Qt::Key_Escape) {
        Kapat();
        return;
    }
    QWidget::keyPressEvent(ev);
}
