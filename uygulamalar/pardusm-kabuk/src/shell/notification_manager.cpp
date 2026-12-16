#include "shell/notification_manager.h"

#include "common/dbus_contract.h"
#include "common/log.h"
#include "platform/layer_shell.h"
#include "shell/notification_popup.h"
#include "shell/quick_settings_drawer.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusVariant>
#include <QDateTime>

#include <algorithm>
#include <utility>

namespace {

QVariant read_hint(const QVariantMap &hints, const QString &key, const QVariant &fallback)
{
    if (!hints.contains(key))
        return fallback;
    QVariant val = hints.value(key);
    if (val.canConvert<QDBusVariant>())
        val = val.value<QDBusVariant>().variant();
    return val.isValid() ? val : fallback;
}

}  // namespace

NotificationServer::NotificationServer(NotificationManager *manager, QObject *parent)
    : QObject(parent), manager_(manager)
{
}

QStringList NotificationServer::GetCapabilities() const
{
    return {QStringLiteral("body"), QStringLiteral("actions"), QStringLiteral("persistence"),
            QStringLiteral("icon-static")};
}

uint NotificationServer::Notify(const QString &app_name, uint replaces_id, const QString &app_icon,
                                const QString &summary, const QString &body, const QStringList &actions,
                                const QVariantMap &hints, int expire_timeout)
{
    shell::notify::Notification item;
    item.app_name = app_name.toStdString();
    item.icon = app_icon.toStdString();
    item.summary = summary.toStdString();
    item.body = body.toStdString();
    item.timeout_ms = expire_timeout;
    item.timestamp_ms = QDateTime::currentMSecsSinceEpoch();
    item.urgency = shell::notify::parse_urgency(read_hint(hints, QStringLiteral("urgency"), 1).toInt());
    item.persistent = read_hint(hints, QStringLiteral("resident"), false).toBool();

    std::vector<std::string> action_pairs;
    action_pairs.reserve(static_cast<std::size_t>(actions.size()));
    for (const QString &s : actions)
        action_pairs.push_back(s.toStdString());
    item.actions = shell::notify::parse_actions(action_pairs);

    return manager_->receive_notification(std::move(item), replaces_id);
}

void NotificationServer::CloseNotification(uint id)
{
    manager_->close_notification(id, 3);
}

QString NotificationServer::GetServerInformation(QString &vendor, QString &version, QString &spec_version) const
{
    vendor = QStringLiteral("Pardus Mobile");
    version = QStringLiteral(SHELL_VERSION);
    spec_version = QStringLiteral("1.2");
    return QStringLiteral("Pardus Mobile");
}

DrawerController::DrawerController(NotificationManager *manager, QObject *parent)
    : QObject(parent), manager_(manager)
{
}

void DrawerController::CekmeceAc()
{
    manager_->open_drawer();
}

void DrawerController::CekmeceKapat()
{
    manager_->close_drawer();
}

void DrawerController::CekmeceDegistir()
{
    manager_->toggle_drawer();
}

int DrawerController::BildirimSayisi() const
{
    return static_cast<int>(manager_->box().count());
}

bool DrawerController::RahatsizEtme() const
{
    return manager_->box().do_not_disturb();
}

NotificationManager::NotificationManager(bool register_dbus, QObject *parent)
    : QObject(parent),
      popup_(std::make_unique<NotificationPopup>()),
      drawer_(std::make_unique<QuickSettingsDrawer>())
{
    fdo_server_ = new NotificationServer(this, this);
    drawer_ctrl_ = new DrawerController(this, this);

    connect(popup_.get(), &NotificationPopup::closed, this, [this](std::uint32_t id, std::uint32_t reason) {
        if (reason == 2)
            close_notification(id, 2);
        else
            Q_EMIT fdo_server_->NotificationClosed(id, reason);
    });
    connect(popup_.get(), &NotificationPopup::action_invoked, this, [this](std::uint32_t id, const QString &key) {
        Q_EMIT fdo_server_->ActionInvoked(id, key);
    });
    connect(popup_.get(), &NotificationPopup::drawer_requested, this, &NotificationManager::open_drawer);

    connect(drawer_.get(), &QuickSettingsDrawer::close_requested, this, &NotificationManager::close_drawer);
    connect(drawer_.get(), &QuickSettingsDrawer::dismiss_notification, this,
            [this](std::uint32_t id) { close_notification(id, 2); });
    connect(drawer_.get(), &QuickSettingsDrawer::clear_all_requested, this, [this] { clear_all(false); });
    connect(drawer_.get(), &QuickSettingsDrawer::action_invoked, this, [this](std::uint32_t id, const QString &key) {
        Q_EMIT fdo_server_->ActionInvoked(id, key);
        close_drawer();
    });
    connect(drawer_.get(), &QuickSettingsDrawer::dnd_toggled, this, &NotificationManager::set_do_not_disturb);
    connect(drawer_.get(), &QuickSettingsDrawer::attention_requested, this, [this] {
        if (!drawer_->isVisible() && !locked_)
            open_drawer();
    });

    drawer_->update_notifications(box_.all(), box_.do_not_disturb());

    if (register_dbus) {
        QDBusConnection bus = QDBusConnection::sessionBus();
        if (bus.isConnected()) {
            const bool fdo_ok = bus.registerService(shell::dbus::FDO_NOTIFY_SERVICE)
                                && bus.registerObject(shell::dbus::FDO_NOTIFY_PATH, fdo_server_,
                                                      QDBusConnection::ExportScriptableSlots
                                                          | QDBusConnection::ExportScriptableSignals);
            const bool drawer_ok = bus.registerService(shell::dbus::NOTIFY_SERVICE)
                                   && bus.registerObject(shell::dbus::NOTIFY_PATH, drawer_ctrl_,
                                                         QDBusConnection::ExportScriptableSlots
                                                             | QDBusConnection::ExportScriptableSignals);
            dbus_ready_ = fdo_ok && drawer_ok;

            bus.connect(shell::dbus::LOCK_SERVICE, shell::dbus::LOCK_PATH, shell::dbus::LOCK_SERVICE,
                        QStringLiteral("KilitDegisti"), this, SLOT(set_locked(bool)));
            QDBusMessage query = QDBusMessage::createMethodCall(
                shell::dbus::LOCK_SERVICE, shell::dbus::LOCK_PATH, shell::dbus::LOCK_SERVICE,
                QStringLiteral("KilitliMi"));
            auto *watcher = new QDBusPendingCallWatcher(bus.asyncCall(query, 2000), this);
            pending_calls_.push_back(watcher);
            connect(watcher, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *w) {
                pending_calls_.erase(std::remove(pending_calls_.begin(), pending_calls_.end(), w),
                                     pending_calls_.end());
                const QDBusPendingReply<bool> reply = *w;
                if (reply.isValid())
                    set_locked(reply.value());
                w->deleteLater();
            });
        }
    }
}

NotificationManager::~NotificationManager() = default;

void NotificationManager::setup_layers()
{
    const bool popup_ok = shell::layer::setup(popup_.get(), shell::layer::SurfaceRole::Notification);
    const bool drawer_ok = shell::layer::setup(drawer_.get(), shell::layer::SurfaceRole::Drawer);
    layer_shell_ = popup_ok && drawer_ok;
    shell::log_line(QStringLiteral("PARDUSM-NOTIFY ready: layer-shell=%1 dbus=%2")
                        .arg(layer_shell_ ? QStringLiteral("yes") : QStringLiteral("no"),
                             dbus_ready_ ? QStringLiteral("yes") : QStringLiteral("no")));
}

void NotificationManager::set_locked(bool locked)
{
    locked_ = locked;
    drawer_->set_locked(locked_);
    if (locked_)
        popup_->dismiss();
    drawer_->update_notifications(box_.all(), box_.do_not_disturb());
}

std::uint32_t NotificationManager::receive_notification(shell::notify::Notification item, std::uint32_t replaces_id)
{
    const std::uint32_t id = box_.push(std::move(item), replaces_id);
    if (const auto stored = box_.find(id)) {
        shell::log_line(QStringLiteral("PARDUSM-NOTIFY received: id=%1 app=%2 urgency=%3")
                            .arg(id)
                            .arg(QString::fromStdString(stored->app_name))
                            .arg(static_cast<int>(stored->urgency)));
        if (box_.should_show_popup(*stored) && !drawer_->isVisible())
            popup_->present(*stored, box_.effective_timeout_ms(*stored), locked_);
    }
    drawer_->update_notifications(box_.all(), box_.do_not_disturb());
    emit_status();
    return id;
}

void NotificationManager::close_notification(std::uint32_t id, std::uint32_t reason)
{
    if (popup_->active_id() == id)
        popup_->dismiss();
    if (box_.close(id)) {
        drawer_->update_notifications(box_.all(), box_.do_not_disturb());
        Q_EMIT fdo_server_->NotificationClosed(id, reason);
        emit_status();
    }
}

void NotificationManager::clear_all(bool include_persistent)
{
    box_.clear_all(include_persistent);
    if (include_persistent)
        popup_->dismiss();
    drawer_->update_notifications(box_.all(), box_.do_not_disturb());
    emit_status();
}

void NotificationManager::open_drawer()
{
    popup_->dismiss();
    drawer_->refresh_system_states();
    drawer_->update_notifications(box_.all(), box_.do_not_disturb());
    drawer_->show();
    shell::log_line(QStringLiteral("PARDUSM-NOTIFY drawer: open"));
}

void NotificationManager::close_drawer()
{
    if (!drawer_->isVisible())
        return;
    drawer_->hide();
    shell::log_line(QStringLiteral("PARDUSM-NOTIFY drawer: closed"));
}

void NotificationManager::toggle_drawer()
{
    if (drawer_->isVisible())
        close_drawer();
    else
        open_drawer();
}

void NotificationManager::set_do_not_disturb(bool enabled)
{
    box_.set_do_not_disturb(enabled);
    if (enabled)
        popup_->dismiss();
    drawer_->update_notifications(box_.all(), box_.do_not_disturb());
    emit_status();
}

void NotificationManager::emit_status()
{
    Q_EMIT drawer_ctrl_->DurumDegisti(static_cast<int>(box_.count()), box_.do_not_disturb());
}
