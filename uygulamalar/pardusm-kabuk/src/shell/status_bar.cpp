#include "shell/status_bar.h"

#include "common/dbus_contract.h"
#include "common/log.h"
#include "common/painter_utils.h"
#include "common/theme.h"
#include "core/layout_catalog.h"
#include "core/text_util.h"
#include "platform/bluetooth_manager.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusVariant>
#include <QDateTime>
#include <QGuiApplication>
#include <QMouseEvent>
#include <QPainter>
#include <QScreen>

#include <algorithm>

StatusBar::StatusBar(QWidget *parent) : QWidget(parent)
{
    setWindowTitle(tr("Pardus Mobile status bar"));
    setAccessibleName(tr("Status bar"));
    setAttribute(Qt::WA_OpaquePaintEvent);
    setAttribute(Qt::WA_AcceptTouchEvents);
    resize(390, HEIGHT);
    poll_timer_.setInterval(5000);
    connect(&poll_timer_, &QTimer::timeout, this, &StatusBar::refresh_all);
    poll_timer_.start();
    bind_notifications();
    bt_ = new BluetoothManager(this);
    connect(bt_, &BluetoothManager::adapter_changed, this, QOverload<>::of(&StatusBar::update));
    connect(bt_, &BluetoothManager::devices_changed, this, QOverload<>::of(&StatusBar::update));
    refresh_all();
}

void StatusBar::bind_notifications()
{
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected())
        return;
    bus.connect(shell::dbus::NOTIFY_SERVICE, shell::dbus::NOTIFY_PATH, shell::dbus::NOTIFY_SERVICE,
                QStringLiteral("DurumDegisti"), this, SLOT(set_notification_state(int, bool)));

    QDBusMessage count_msg = QDBusMessage::createMethodCall(
        shell::dbus::NOTIFY_SERVICE, shell::dbus::NOTIFY_PATH, shell::dbus::NOTIFY_SERVICE,
        QStringLiteral("BildirimSayisi"));
    auto *w_count = new QDBusPendingCallWatcher(bus.asyncCall(count_msg, 2000), this);
    pending_calls_.push_back(w_count);
    connect(w_count, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *w) {
        pending_calls_.erase(std::remove(pending_calls_.begin(), pending_calls_.end(), w), pending_calls_.end());
        const QDBusPendingReply<int> reply = *w;
        if (reply.isValid()) {
            notification_count_ = std::max(0, reply.value());
            update();
        }
        w->deleteLater();
    });

    QDBusMessage dnd_msg = QDBusMessage::createMethodCall(
        shell::dbus::NOTIFY_SERVICE, shell::dbus::NOTIFY_PATH, shell::dbus::NOTIFY_SERVICE,
        QStringLiteral("RahatsizEtme"));
    auto *w_dnd = new QDBusPendingCallWatcher(bus.asyncCall(dnd_msg, 2000), this);
    pending_calls_.push_back(w_dnd);
    connect(w_dnd, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *w) {
        pending_calls_.erase(std::remove(pending_calls_.begin(), pending_calls_.end(), w), pending_calls_.end());
        const QDBusPendingReply<bool> reply = *w;
        if (reply.isValid()) {
            dnd_ = reply.value();
            update();
        }
        w->deleteLater();
    });
}

void StatusBar::set_notification_state(int count, bool dnd)
{
    notification_count_ = std::max(0, count);
    dnd_ = dnd;
    update();
}

void StatusBar::toggle_drawer()
{
    shell::dbus::notify_drawer(QStringLiteral("CekmeceDegistir"));
}

void StatusBar::fetch_dbus_property(const QString &service, const QString &path, const QString &iface,
                                    const QString &prop, void (StatusBar::*handler)(const QVariant &))
{
    QDBusConnection bus = QDBusConnection::systemBus();
    if (!bus.isConnected())
        return;
    QDBusMessage msg = QDBusMessage::createMethodCall(
        service, path, shell::dbus::DBUS_PROPERTIES, QStringLiteral("Get"));
    msg << iface << prop;
    auto *watcher = new QDBusPendingCallWatcher(bus.asyncCall(msg, 3000), this);
    pending_calls_.push_back(watcher);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, handler](QDBusPendingCallWatcher *w) {
        pending_calls_.erase(std::remove(pending_calls_.begin(), pending_calls_.end(), w), pending_calls_.end());
        const QDBusPendingReply<QDBusVariant> reply = *w;
        if (!reply.isError())
            (this->*handler)(reply.value().variant());
        w->deleteLater();
        update();
    });
}

void StatusBar::refresh_all()
{
    const QTime now = QTime::currentTime();
    clock_text_ = QString::fromStdString(shell::text::format_time(now.hour(), now.minute()));
    fetch_dbus_property(shell::dbus::NM_SERVICE, shell::dbus::NM_PATH, shell::dbus::NM_SERVICE,
                        QStringLiteral("PrimaryConnectionType"), &StatusBar::handle_network_type);
    fetch_dbus_property(shell::dbus::NM_SERVICE, shell::dbus::NM_PATH, shell::dbus::NM_SERVICE,
                        QStringLiteral("Connectivity"), &StatusBar::handle_connectivity);
    fetch_dbus_property(shell::dbus::UPOWER_SERVICE, shell::dbus::UPOWER_PATH, shell::dbus::UPOWER_DEVICE,
                        QStringLiteral("IsPresent"), &StatusBar::handle_battery_present);
    fetch_dbus_property(shell::dbus::UPOWER_SERVICE, shell::dbus::UPOWER_PATH, shell::dbus::UPOWER_DEVICE,
                        QStringLiteral("Percentage"), &StatusBar::handle_battery_percent);
    fetch_dbus_property(shell::dbus::UPOWER_SERVICE, shell::dbus::UPOWER_PATH, shell::dbus::UPOWER_DEVICE,
                        QStringLiteral("State"), &StatusBar::handle_battery_state);
    update();
}

void StatusBar::handle_network_type(const QVariant &v)
{
    const QString kind = v.toString();
    if (kind.isEmpty())
        network_ = NetworkKind::None;
    else if (kind == QLatin1String("802-11-wireless"))
        network_ = NetworkKind::Wireless;
    else if (kind == QLatin1String("gsm") || kind == QLatin1String("cdma") || kind == QLatin1String("bluetooth"))
        network_ = NetworkKind::Cellular;
    else if (kind != QLatin1String("vpn") && kind != QLatin1String("loopback"))
        network_ = NetworkKind::Wired;
}

void StatusBar::handle_connectivity(const QVariant &v)
{
    const uint state = v.toUInt();
    full_connectivity_ = (state == 0 || state == 4);
}

void StatusBar::handle_battery_present(const QVariant &v)
{
    battery_present_ = v.toBool();
}

void StatusBar::handle_battery_percent(const QVariant &v)
{
    battery_percent_ = std::clamp(v.toDouble(), 0.0, 100.0);
}

void StatusBar::handle_battery_state(const QVariant &v)
{
    const uint state = v.toUInt();
    battery_charging_ = (state == 1 || state == 4);
}

void StatusBar::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    const QScreen *scr = screen() ? screen() : QGuiApplication::primaryScreen();
    const QSizeF virt = shell::gfx::virtual_wallpaper_size(width(), scr ? QSizeF(scr->size()) : QSizeF());
    shell::gfx::paint_wallpaper_slice(painter, virt, QRectF(0.0, 0.0, width(), height()), false);
    const double h = height();
    const double margin = std::max(18.0, width() * 0.055);

    QFont clock_font = font();
    clock_font.setPixelSize(14);
    clock_font.setWeight(QFont::Bold);
    clock_font.setLetterSpacing(QFont::AbsoluteSpacing, -0.2);
    painter.setFont(clock_font);
    painter.setPen(shell::theme::TEXT_PRIMARY);
    painter.drawText(QRectF(margin, 0, 50, h), Qt::AlignVCenter | Qt::AlignLeft, clock_text_);

    double left_x = margin + 48.0;
    if (notification_count_ > 0) {
        const QString badge = notification_count_ > 99 ? QStringLiteral("99+") : QString::number(notification_count_);
        const double badge_w = std::max(20.0, 10.0 + static_cast<double>(badge.size()) * 7.0);
        const QRectF badge_rect(left_x, (h - 17.0) / 2.0, badge_w, 17.0);
        painter.setPen(Qt::NoPen);
        painter.setBrush(shell::theme::ACCENT);
        painter.drawRoundedRect(badge_rect, 8.5, 8.5);
        QFont badge_font = font();
        badge_font.setPixelSize(10.5);
        badge_font.setWeight(QFont::Bold);
        painter.setFont(badge_font);
        painter.setPen(shell::theme::TEXT_ON_ACCENT);
        painter.drawText(badge_rect, Qt::AlignCenter, badge);
        left_x = badge_rect.right() + 6.0;
    }
    if (dnd_) {
        const QRectF dnd_rect(left_x, (h - 17.0) / 2.0, 44.0, 17.0);
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(0x5A, 0x49, 0xB8));
        painter.drawRoundedRect(dnd_rect, 8.5, 8.5);
        QFont dnd_font = font();
        dnd_font.setPixelSize(10.5);
        dnd_font.setWeight(QFont::Bold);
        painter.setFont(dnd_font);
        painter.setPen(Qt::white);
        painter.drawText(dnd_rect, Qt::AlignCenter, tr("DND"));
    }

    double right_x = static_cast<double>(width()) - margin;

    // 1. iOS-style rounded battery capsule (or crisp AC power indicator when hardware lacks battery)
    const double bw = 27.0;
    const double bh = 13.5;
    const double by = (h - bh) / 2.0;
    const QRectF body(right_x - bw - 3.0, by, bw, bh);
    if (battery_present_) {
        painter.setPen(QPen(QColor(0x13, 0x22, 0x2B, 145), 1.25));
        painter.setBrush(QColor(0x13, 0x22, 0x2B, 22));
        painter.drawRoundedRect(body, 4.2, 4.2);
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(0x13, 0x22, 0x2B, 145));
        painter.drawRoundedRect(QRectF(body.right() + 1.0, h / 2.0 - 2.4, 2.0, 4.8), 1.0, 1.0);

        const QColor fill_col = battery_charging_
                                    ? QColor(0x14, 0xA4, 0x5B)
                                    : (battery_percent_ <= 18.0 ? shell::theme::DANGER : shell::theme::TEXT_PRIMARY);
        const double inner_w = std::max(3.0, (bw - 3.4) * battery_percent_ / 100.0);
        painter.setBrush(fill_col);
        painter.drawRoundedRect(QRectF(body.left() + 1.7, body.top() + 1.7, inner_w, bh - 3.4), 2.5, 2.5);

        QFont pct_font = font();
        pct_font.setPixelSize(9.5);
        pct_font.setWeight(QFont::Bold);
        painter.setFont(pct_font);
        painter.setPen(battery_percent_ >= 55.0 ? Qt::white : shell::theme::TEXT_PRIMARY);
        painter.drawText(body, Qt::AlignCenter, QString::number(qRound(battery_percent_)));
        right_x = body.left() - 8.0;
    } else {
        painter.setPen(QPen(QColor(0x13, 0x22, 0x2B, 120), 1.2));
        painter.setBrush(QColor(0x13, 0x22, 0x2B, 18));
        painter.drawRoundedRect(body, 4.2, 4.2);
        shell::gfx::draw_glyph(painter, shell::layout::CHARGING_GLYPH,
                               QRectF(body.center().x() - 5.5, h / 2.0 - 5.5, 11.0, 11.0),
                               shell::theme::ACCENT, 1.9);
        right_x = body.left() - 8.0;
    }

    // 2. Crisp Wi-Fi / Wired connectivity glyph (always drawn clearly, muted if disconnected)
    const double wifi_sz = 16.0;
    const double wifi_y = (h - wifi_sz) / 2.0;
    if (network_ == NetworkKind::Wired) {
        shell::gfx::draw_glyph(painter, shell::layout::WIRED_GLYPH,
                               QRectF(right_x - wifi_sz, wifi_y, wifi_sz, wifi_sz),
                               full_connectivity_ ? shell::theme::TEXT_PRIMARY : shell::theme::TEXT_MUTED, 1.9);
        right_x -= wifi_sz + 7.0;
    } else {
        const QColor wifi_col = (network_ == NetworkKind::Wireless && full_connectivity_)
                                    ? shell::theme::TEXT_PRIMARY
                                    : QColor(0x13, 0x22, 0x2B, network_ == NetworkKind::None ? 72 : 120);
        const char *g = (network_ == NetworkKind::None) ? shell::layout::NO_NET_GLYPH : shell::layout::WIFI_GLYPH;
        shell::gfx::draw_glyph(painter, g, QRectF(right_x - wifi_sz, wifi_y, wifi_sz, wifi_sz), wifi_col, 2.1);
        right_x -= wifi_sz + 7.0;
    }

    // 3. Ascending iOS-style Cellular Signal Bars (bright slate when active, subtle slate muted silhouette otherwise)
    const double bars_w = 16.0;
    const double base_y = h / 2.0 + 5.5;
    const bool cell_active = (network_ == NetworkKind::Cellular) || cellular_override_;
    painter.setPen(Qt::NoPen);
    for (int i = 0; i < 4; ++i) {
        const double bar_h = 3.5 + 2.4 * i;
        const bool lit = cell_active && (full_connectivity_ || i < 3);
        painter.setBrush(lit ? shell::theme::TEXT_PRIMARY : QColor(0x13, 0x22, 0x2B, 58));
        painter.drawRoundedRect(
            QRectF(right_x - bars_w + static_cast<double>(i) * 4.2, base_y - bar_h, 2.8, bar_h), 1.2, 1.2);
    }
    right_x -= bars_w + 6.0;

    // 4. Bluetooth badge if adapter is on or device paired
    const int bt_level = bluetooth_level();
    if (bt_level > 0) {
        const double bt_sz = 14.0;
        const QColor bt_col = bt_level == 2 ? shell::theme::ACCENT : shell::theme::TEXT_MUTED;
        shell::gfx::draw_glyph(painter, shell::layout::BLUETOOTH_GLYPH,
                               QRectF(right_x - bt_sz, (h - bt_sz) / 2.0, bt_sz, bt_sz), bt_col, 2.0);
    }
}

int StatusBar::bluetooth_level() const
{
    if (bt_override_ >= 0)
        return bt_override_;
    if (!bt_ || !bt_->has_adapter() || !bt_->powered())
        return 0;
    return bt_->devices().any_connected() ? 2 : 1;
}

void StatusBar::set_preview_indicators(bool wired_or_wifi, bool cellular, bool bluetooth, bool battery, double percent,
                                       bool charging)
{
    network_ = wired_or_wifi ? NetworkKind::Wireless : (cellular ? NetworkKind::Cellular : NetworkKind::None);
    full_connectivity_ = wired_or_wifi || cellular;
    cellular_override_ = cellular;
    bt_override_ = bluetooth ? 2 : 0;
    battery_present_ = battery;
    battery_percent_ = std::clamp(percent, 0.0, 100.0);
    battery_charging_ = charging;
    update();
}

bool StatusBar::event(QEvent *ev)
{
    if (ev->type() == QEvent::TouchBegin) {
        pressed_ = true;
        ev->accept();
        return true;
    }
    if (ev->type() == QEvent::TouchEnd) {
        if (pressed_) {
            pressed_ = false;
            toggle_drawer();
        }
        ev->accept();
        return true;
    }
    if (ev->type() == QEvent::TouchCancel) {
        pressed_ = false;
        ev->accept();
        return true;
    }
    return QWidget::event(ev);
}

void StatusBar::mousePressEvent(QMouseEvent *ev)
{
    if (ev->button() == Qt::LeftButton)
        pressed_ = true;
    QWidget::mousePressEvent(ev);
}

void StatusBar::mouseReleaseEvent(QMouseEvent *ev)
{
    if (ev->button() == Qt::LeftButton && pressed_) {
        pressed_ = false;
        toggle_drawer();
    }
    QWidget::mouseReleaseEvent(ev);
}

void StatusBar::showEvent(QShowEvent *ev)
{
    QWidget::showEvent(ev);
    if (first_show_) {
        first_show_ = false;
        QTimer::singleShot(2500, this, &StatusBar::log_ready_status);
    }
}

void StatusBar::log_ready_status()
{
    const auto net_name = [this] {
        switch (network_) {
        case NetworkKind::Wireless: return QStringLiteral("wireless");
        case NetworkKind::Wired: return QStringLiteral("wired");
        case NetworkKind::Cellular: return QStringLiteral("cellular");
        case NetworkKind::None: return QStringLiteral("none");
        case NetworkKind::Unknown: break;
        }
        return QStringLiteral("unknown");
    };
    shell::log_line(QStringLiteral("PARDUSM-PANEL ready: layer-shell=%1 network=%2 battery=%3 bar=%4x%5")
                        .arg(layer_shell_ ? QStringLiteral("yes") : QStringLiteral("no"), net_name(),
                             battery_present_ ? QStringLiteral("%1%").arg(qRound(battery_percent_))
                                              : QStringLiteral("none"))
                        .arg(width())
                        .arg(height()));
}
