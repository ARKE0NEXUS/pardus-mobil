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
#include <QMouseEvent>
#include <QPainter>

#include <algorithm>

StatusBar::StatusBar(QWidget *parent) : QWidget(parent)
{
    setWindowTitle(tr("Pardus Mobile status bar"));
    setAccessibleName(tr("Status bar"));
    setAttribute(Qt::WA_TranslucentBackground);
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
    painter.fillRect(rect(), shell::theme::PANEL_SCRIM);
    const double h = height();
    const double margin = std::max(16.0, width() * 0.06);

    QFont clock_font = font();
    clock_font.setPixelSize(15);
    clock_font.setWeight(QFont::DemiBold);
    painter.setFont(clock_font);
    painter.setPen(shell::theme::TEXT_PRIMARY);
    painter.drawText(QRectF(margin, 0, 56, h), Qt::AlignVCenter | Qt::AlignLeft, clock_text_);

    double left_x = margin + 54.0;
    if (notification_count_ > 0) {
        const QString badge = notification_count_ > 99 ? QStringLiteral("99+") : QString::number(notification_count_);
        const double badge_w = std::max(20.0, 10.0 + static_cast<double>(badge.size()) * 7.5);
        const QRectF badge_rect(left_x, (h - 18.0) / 2.0, badge_w, 18.0);
        painter.setPen(Qt::NoPen);
        painter.setBrush(shell::theme::ACCENT);
        painter.drawRoundedRect(badge_rect, 9.0, 9.0);
        QFont badge_font = font();
        badge_font.setPixelSize(11);
        badge_font.setWeight(QFont::Bold);
        painter.setFont(badge_font);
        painter.setPen(shell::theme::BACKGROUND);
        painter.drawText(badge_rect, Qt::AlignCenter, badge);
        left_x = badge_rect.right() + 6.0;
    }
    if (dnd_) {
        const QRectF dnd_rect(left_x, (h - 18.0) / 2.0, 48.0, 18.0);
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(0xE5, 0x6B, 0x5D, 190));
        painter.drawRoundedRect(dnd_rect, 9.0, 9.0);
        QFont dnd_font = font();
        dnd_font.setPixelSize(11);
        dnd_font.setWeight(QFont::DemiBold);
        painter.setFont(dnd_font);
        painter.setPen(shell::theme::TEXT_PRIMARY);
        painter.drawText(dnd_rect, Qt::AlignCenter, tr("DND"));
    }

    double right_x = static_cast<double>(width()) - margin;
    if (battery_present_) {
        const double bw = 24.0;
        const double bh = 12.0;
        const QRectF body(right_x - bw - 3.0, (h - bh) / 2.0, bw, bh);
        painter.setPen(QPen(shell::theme::TEXT_PRIMARY, 1.2));
        painter.setBrush(Qt::NoBrush);
        painter.drawRoundedRect(body, 3, 3);
        painter.setPen(Qt::NoPen);
        painter.setBrush(shell::theme::TEXT_PRIMARY);
        painter.drawRoundedRect(QRectF(body.right() + 1.0, h / 2.0 - 2.5, 2.0, 5.0), 1, 1);

        const QColor fill_col = (battery_percent_ <= 15.0 && !battery_charging_)
                                    ? shell::theme::DANGER
                                    : shell::theme::TEXT_PRIMARY;
        painter.setBrush(fill_col);
        painter.drawRoundedRect(QRectF(body.left() + 2.0, body.top() + 2.0,
                                       (bw - 4.0) * battery_percent_ / 100.0, bh - 4.0),
                                1.5, 1.5);
        if (battery_charging_) {
            shell::gfx::draw_glyph(painter, shell::layout::CHARGING_GLYPH,
                                   QRectF(body.center().x() - 7.0, h / 2.0 - 7.0, 14.0, 14.0),
                                   shell::theme::BACKGROUND, 2.4);
        }
        QFont pct_font = font();
        pct_font.setPixelSize(13);
        pct_font.setWeight(QFont::Medium);
        painter.setFont(pct_font);
        painter.setPen(shell::theme::TEXT_PRIMARY);
        const QString pct_str = QStringLiteral("%1%").arg(qRound(battery_percent_));
        const QRectF pct_rect(body.left() - 46.0, 0, 40.0, h);
        painter.drawText(pct_rect, Qt::AlignVCenter | Qt::AlignRight, pct_str);
        right_x = pct_rect.left() - 8.0;
    }

    const char *net_glyph = nullptr;
    switch (network_) {
    case NetworkKind::Wireless: net_glyph = shell::layout::WIFI_GLYPH; break;
    case NetworkKind::Wired: net_glyph = shell::layout::WIRED_GLYPH; break;
    case NetworkKind::None: net_glyph = shell::layout::NO_NET_GLYPH; break;
    case NetworkKind::Cellular:
    case NetworkKind::Unknown: break;
    }
    const double icon_sz = 18.0;
    if (net_glyph) {
        const QColor net_col = full_connectivity_ ? shell::theme::TEXT_PRIMARY : QColor(237, 245, 247, 120);
        shell::gfx::draw_glyph(painter, net_glyph,
                               QRectF(right_x - icon_sz, (h - icon_sz) / 2.0, icon_sz, icon_sz), net_col, 2.0);
    } else if (network_ == NetworkKind::Cellular) {
        painter.setPen(Qt::NoPen);
        painter.setBrush(shell::theme::TEXT_PRIMARY);
        for (int i = 0; i < 4; ++i) {
            const double bar_h = 4.0 + 3.0 * i;
            painter.drawRoundedRect(
                QRectF(right_x - icon_sz + static_cast<double>(i) * 4.6, (h + icon_sz) / 2.0 - bar_h - 1.0,
                       3.2, bar_h),
                1, 1);
        }
    }
    if (net_glyph || network_ == NetworkKind::Cellular)
        right_x -= icon_sz + 6.0;

    const int bt_level = bluetooth_level();
    if (bt_level > 0) {
        const double bt_sz = 16.0;
        const QColor bt_col = bt_level == 2 ? shell::theme::TEXT_PRIMARY : QColor(237, 245, 247, 140);
        shell::gfx::draw_glyph(painter, shell::layout::BLUETOOTH_GLYPH,
                               QRectF(right_x - bt_sz, (h - bt_sz) / 2.0, bt_sz, bt_sz), bt_col, 2.0);
    }
}

int StatusBar::bluetooth_level() const
{
    if (!bt_ || !bt_->has_adapter() || !bt_->powered())
        return 0;
    return bt_->devices().any_connected() ? 2 : 1;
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
