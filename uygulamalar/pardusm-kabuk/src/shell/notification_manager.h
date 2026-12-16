// Notification daemon coordinator (--notifications): owns NotificationBox, D-Bus server,
// drawer controller, NotificationPopup banner, and QuickSettingsDrawer overlay.
#pragma once

#include "core/notification_store.h"

#include <QObject>
#include <QStringList>
#include <QVariantMap>

#include <cstdint>
#include <memory>
#include <vector>

class NotificationManager;
class NotificationPopup;
class QDBusPendingCallWatcher;
class QuickSettingsDrawer;

// org.freedesktop.Notifications 1.2 D-Bus adapter
class NotificationServer : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.Notifications")

public:
    explicit NotificationServer(NotificationManager *manager, QObject *parent = nullptr);

public Q_SLOTS:
    Q_SCRIPTABLE QStringList GetCapabilities() const;
    Q_SCRIPTABLE uint Notify(const QString &app_name, uint replaces_id, const QString &app_icon,
                             const QString &summary, const QString &body, const QStringList &actions,
                             const QVariantMap &hints, int expire_timeout);
    Q_SCRIPTABLE void CloseNotification(uint id);
    Q_SCRIPTABLE QString GetServerInformation(QString &vendor, QString &version, QString &spec_version) const;

Q_SIGNALS:
    Q_SCRIPTABLE void NotificationClosed(uint id, uint reason);
    Q_SCRIPTABLE void ActionInvoked(uint id, const QString &action_key);

private:
    NotificationManager *manager_;
};

// Internal drawer control D-Bus adapter (tr.org.pardus.mobil.Bildirim)
class DrawerController : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "tr.org.pardus.mobil.Bildirim")

public:
    explicit DrawerController(NotificationManager *manager, QObject *parent = nullptr);

public Q_SLOTS:
    Q_SCRIPTABLE void CekmeceAc();
    Q_SCRIPTABLE void CekmeceKapat();
    Q_SCRIPTABLE void CekmeceDegistir();
    Q_SCRIPTABLE int BildirimSayisi() const;
    Q_SCRIPTABLE bool RahatsizEtme() const;

Q_SIGNALS:
    Q_SCRIPTABLE void DurumDegisti(int count, bool dnd);

private:
    NotificationManager *manager_;
};

class NotificationManager : public QObject
{
    Q_OBJECT

public:
    explicit NotificationManager(bool register_dbus = true, QObject *parent = nullptr);
    ~NotificationManager() override;

    void setup_layers();
    std::uint32_t receive_notification(shell::notify::Notification item, std::uint32_t replaces_id = 0);
    void close_notification(std::uint32_t id, std::uint32_t reason);
    void clear_all(bool include_persistent = false);
    void open_drawer();
    void close_drawer();
    void toggle_drawer();
    void set_do_not_disturb(bool enabled);

    const shell::notify::NotificationBox &box() const { return box_; }
    NotificationPopup *popup() const { return popup_.get(); }
    QuickSettingsDrawer *drawer() const { return drawer_.get(); }
    bool is_layer_shell() const { return layer_shell_; }
    bool is_dbus_ready() const { return dbus_ready_; }
    bool is_locked() const { return locked_; }

public Q_SLOTS:
    void set_locked(bool locked);

private:
    void emit_status();

    shell::notify::NotificationBox box_;
    NotificationServer *fdo_server_ = nullptr;
    DrawerController *drawer_ctrl_ = nullptr;
    std::unique_ptr<NotificationPopup> popup_;
    std::unique_ptr<QuickSettingsDrawer> drawer_;
    std::vector<QDBusPendingCallWatcher *> pending_calls_;
    bool layer_shell_ = false;
    bool dbus_ready_ = false;
    bool locked_ = false;
};
