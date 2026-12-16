#include "shell/recent_apps_view.h"

#include "common/dbus_contract.h"
#include "common/log.h"
#include "common/painter_utils.h"
#include "common/theme.h"
#include "core/layout_catalog.h"
#include "platform/toplevel_tracker.h"

#include <QDBusConnection>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLinearGradient>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>
#include <QScroller>
#include <QVBoxLayout>

#include <algorithm>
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
    setFixedSize(228, 348);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(14, 14, 14, 14);
    root->setSpacing(10);

    auto *top_row = new QHBoxLayout;
    top_row->setSpacing(6);
    auto *pin_btn = new QPushButton(card_.pinned ? tr("Pinned") : tr("Pin"), this);
    pin_btn->setAccessibleName(card_.pinned ? tr("Unpin application") : tr("Pin application"));
    pin_btn->setMinimumHeight(34);
    pin_btn->setStyleSheet(card_.pinned
                               ? QStringLiteral("QPushButton { color: #081213; background: #4DA6B2; border: none;"
                                                " border-radius: 12px; padding: 4px 10px; font-size: 12px;"
                                                " font-weight: 600; }")
                               : QStringLiteral("QPushButton { color: #C3EAF1; background: rgba(255,255,255,20);"
                                                " border: none; border-radius: 12px; padding: 4px 10px;"
                                                " font-size: 12px; }"));
    connect(pin_btn, &QPushButton::clicked, this, [this] { Q_EMIT pin_toggled(card_.id); });

    auto *close_btn = new QPushButton(QStringLiteral("×"), this);
    close_btn->setAccessibleName(tr("Close application"));
    close_btn->setFixedSize(34, 34);
    close_btn->setStyleSheet(QStringLiteral(
        "QPushButton { color: #EDF5F7; background: rgba(229,107,93,140); border: none; border-radius: 17px;"
        " font-size: 18px; font-weight: 600; }"));
    connect(close_btn, &QPushButton::clicked, this, [this] { Q_EMIT close_requested(card_.id); });

    top_row->addWidget(pin_btn);
    top_row->addStretch(1);
    top_row->addWidget(close_btn);
    root->addLayout(top_row);

    root->addStretch(1);

    auto *name_lbl = new QLabel(title, this);
    name_lbl->setWordWrap(true);
    name_lbl->setMaximumHeight(44);
    name_lbl->setStyleSheet(QStringLiteral("color: #EDF5F7; font-size: 15px; font-weight: 600;"));
    root->addWidget(name_lbl);

    if (!card_.app_id.empty()) {
        auto *id_lbl = new QLabel(QString::fromStdString(card_.app_id), this);
        id_lbl->setStyleSheet(QStringLiteral("color: #8FC8D0; font-size: 11px;"));
        root->addWidget(id_lbl);
    }

    auto *hint_lbl = new QLabel(tr("Swipe up to close"), this);
    hint_lbl->setStyleSheet(QStringLiteral("color: rgba(195,234,241,120); font-size: 11px;"));
    root->addWidget(hint_lbl);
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

    const QRectF frame = QRectF(rect()).adjusted(2.0, 2.0, -2.0, -2.0);
    painter.setBrush(QColor(16, 36, 39, 240));
    painter.setPen(QPen(card_.active ? QColor(0x4D, 0xA6, 0xB2, 230) : QColor(195, 234, 241, 70),
                        card_.active ? 2.0 : 1.2));
    painter.drawRoundedRect(frame, 22.0, 22.0);

    const QRectF preview(18.0, 62.0, width() - 36.0, 160.0);
    QLinearGradient grad(preview.topLeft(), preview.bottomRight());
    grad.setColorAt(0.0, accent.lighter(115));
    grad.setColorAt(1.0, accent.darker(145));
    painter.setPen(Qt::NoPen);
    painter.setBrush(grad);
    painter.drawRoundedRect(preview, 16.0, 16.0);

    const std::string glyph = shell::layout::icon_path(desktop_id);
    if (!glyph.empty()) {
        const double sz = 60.0;
        shell::gfx::draw_glyph(
            painter, glyph, QRectF(preview.center().x() - sz / 2.0, preview.center().y() - sz / 2.0, sz, sz),
            shell::theme::TEXT_PRIMARY, 2.2);
    } else {
        const QString letter = card_.title.empty()
                                   ? (card_.app_id.empty() ? QStringLiteral("P")
                                                           : QString::fromStdString(card_.app_id).left(1).toUpper())
                                   : QString::fromStdString(card_.title).left(1).toUpper();
        QFont f = font();
        f.setPixelSize(44);
        f.setWeight(QFont::Bold);
        painter.setFont(f);
        painter.setPen(shell::theme::TEXT_PRIMARY);
        painter.drawText(preview, Qt::AlignCenter, letter);
    }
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
    root->setContentsMargins(18, 42, 18, 32);
    root->setSpacing(16);

    auto *header_row = new QHBoxLayout;
    title_label_ = new QLabel(tr("Recent Apps"), this);
    title_label_->setStyleSheet(QStringLiteral("color: #EDF5F7; font-size: 20px; font-weight: 600;"));

    close_all_btn_ = new QPushButton(tr("Close all"), this);
    close_all_btn_->setAccessibleName(tr("Close all applications"));
    close_all_btn_->setMinimumHeight(40);
    close_all_btn_->setStyleSheet(QStringLiteral(
        "QPushButton { color: #EDF5F7; background: rgba(229,107,93,140); border: none; border-radius: 14px;"
        " padding: 6px 14px; font-size: 13px; font-weight: 600; }"));
    connect(close_all_btn_, &QPushButton::clicked, this, [this] {
        if (tracker_)
            close_unpinned(tracker_->windows());
    });

    auto *close_view_btn = new QPushButton(tr("Close"), this);
    close_view_btn->setAccessibleName(tr("Close recent applications"));
    close_view_btn->setMinimumHeight(40);
    close_view_btn->setStyleSheet(shell::theme::secondary_button_style(13));
    connect(close_view_btn, &QPushButton::clicked, this, &RecentAppsView::Kapat);

    header_row->addWidget(title_label_, 1);
    header_row->addWidget(close_all_btn_);
    header_row->addWidget(close_view_btn);
    root->addLayout(header_row);

    scroll_area_ = new QScrollArea(this);
    scroll_area_->setFrameShape(QFrame::NoFrame);
    scroll_area_->setWidgetResizable(true);
    scroll_area_->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll_area_->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    scroll_area_->setAutoFillBackground(false);
    scroll_area_->viewport()->setAutoFillBackground(false);
    QScroller::grabGesture(scroll_area_->viewport(), QScroller::TouchGesture);

    strip_widget_ = new QWidget(scroll_area_);
    strip_widget_->setAutoFillBackground(false);
    strip_layout_ = new QHBoxLayout(strip_widget_);
    strip_layout_->setContentsMargins(8, 12, 8, 12);
    strip_layout_->setSpacing(16);
    scroll_area_->setWidget(strip_widget_);
    root->addWidget(scroll_area_, 1);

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

    shell::theme::clear_layout(strip_layout_);
    if (cards.empty()) {
        auto *empty_box = new QWidget(strip_widget_);
        auto *empty_layout = new QVBoxLayout(empty_box);
        empty_layout->setAlignment(Qt::AlignCenter);
        empty_layout->setSpacing(14);
        auto *empty_lbl = new QLabel(tr("No open applications"), empty_box);
        empty_lbl->setAlignment(Qt::AlignCenter);
        empty_lbl->setStyleSheet(QStringLiteral("color: rgba(195,234,241,170); font-size: 16px;"));
        auto *home_btn = new QPushButton(tr("Go to home screen"), empty_box);
        home_btn->setAccessibleName(tr("Go to home screen"));
        home_btn->setMinimumHeight(44);
        home_btn->setStyleSheet(shell::theme::primary_button_style(14));
        connect(home_btn, &QPushButton::clicked, this, &RecentAppsView::return_home);
        empty_layout->addWidget(empty_lbl);
        empty_layout->addWidget(home_btn, 0, Qt::AlignCenter);
        strip_layout_->addWidget(empty_box, 1);
        return;
    }

    strip_layout_->addStretch(1);
    for (const auto &card_data : cards) {
        auto *card = new RecentCard(card_data, strip_widget_);
        connect(card, &RecentCard::activated, this, &RecentAppsView::activate_card);
        connect(card, &RecentCard::close_requested, this, &RecentAppsView::close_card);
        connect(card, &RecentCard::pin_toggled, this, &RecentAppsView::toggle_card_pin);
        strip_layout_->addWidget(card, 0, Qt::AlignVCenter);
    }
    strip_layout_->addStretch(1);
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
    painter.fillRect(rect(), QColor(8, 18, 19, 230));
}

void RecentAppsView::keyPressEvent(QKeyEvent *ev)
{
    if (ev->key() == Qt::Key_Escape) {
        Kapat();
        return;
    }
    QWidget::keyPressEvent(ev);
}
