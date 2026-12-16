// Inter-process D-Bus contract for the Pardus Mobile shell (single source of truth).
//
// The shell runs as 6 separate Wayland client processes that do not share memory; they
// coordinate strictly over these session D-Bus interfaces (preserved for external
// compatibility with scripts, systemd units, and tests):
//
//   Process (mode) | Session D-Bus Service            | Key Methods / Signals
//   ---------------|----------------------------------|--------------------------------------
//   home (default) | tr.org.pardus.mobil.Kabuk        | AnaEkranaDon(), UygulamayaDon()
//   --lock         | tr.org.pardus.mobil.Kilit        | KilitliMi(), KilitDegisti(bool)
//   --notifications| org.freedesktop.Notifications    | Notify(), CloseNotification()
//                  | tr.org.pardus.mobil.Bildirim     | CekmeceAc/Kapat/Degistir(), DurumDegisti
//   --recents      | tr.org.pardus.mobil.Son          | Ac(), Kapat(), Degistir(), AcikSayisi()
//   --panel        | (client)                         | Bildirim + NetworkManager + UPower + BlueZ
//   --nav          | (client)                         | Kabuk + Son + wlr-foreign-toplevel
//
// System D-Bus services: org.freedesktop.login1, org.freedesktop.NetworkManager,
// org.freedesktop.UPower, org.bluez (Adapter1/Device1/Battery1 + Agent1 exported by
// --notifications at /tr/org/pardus/mobil/BluetoothAgent).
#pragma once

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCall>
#include <QString>

namespace shell::dbus {

// --- Session D-Bus interfaces ---
inline const QString SHELL_SERVICE = QStringLiteral("tr.org.pardus.mobil.Kabuk");
inline const QString SHELL_PATH = QStringLiteral("/tr/org/pardus/mobil/Kabuk");

inline const QString LOCK_SERVICE = QStringLiteral("tr.org.pardus.mobil.Kilit");
inline const QString LOCK_PATH = QStringLiteral("/tr/org/pardus/mobil/Kilit");

inline const QString NOTIFY_SERVICE = QStringLiteral("tr.org.pardus.mobil.Bildirim");
inline const QString NOTIFY_PATH = QStringLiteral("/tr/org/pardus/mobil/Bildirim");

inline const QString RECENTS_SERVICE = QStringLiteral("tr.org.pardus.mobil.Son");
inline const QString RECENTS_PATH = QStringLiteral("/tr/org/pardus/mobil/Son");

inline const QString FDO_NOTIFY_SERVICE = QStringLiteral("org.freedesktop.Notifications");
inline const QString FDO_NOTIFY_PATH = QStringLiteral("/org/freedesktop/Notifications");

// --- Standard system D-Bus interfaces ---
inline const QString DBUS_PROPERTIES = QStringLiteral("org.freedesktop.DBus.Properties");

inline const QString LOGIN_SERVICE = QStringLiteral("org.freedesktop.login1");
inline const QString LOGIN_PATH = QStringLiteral("/org/freedesktop/login1");
inline const QString LOGIN_MANAGER = QStringLiteral("org.freedesktop.login1.Manager");
inline const QString LOGIN_SESSION = QStringLiteral("org.freedesktop.login1.Session");

inline const QString NM_SERVICE = QStringLiteral("org.freedesktop.NetworkManager");
inline const QString NM_PATH = QStringLiteral("/org/freedesktop/NetworkManager");

inline const QString UPOWER_SERVICE = QStringLiteral("org.freedesktop.UPower");
inline const QString UPOWER_PATH = QStringLiteral("/org/freedesktop/UPower/devices/DisplayDevice");
inline const QString UPOWER_DEVICE = QStringLiteral("org.freedesktop.UPower.Device");

// Sends a fire-and-forget asynchronous method call over the session D-Bus.
inline void call_session_async(const QString &service, const QString &path, const QString &method)
{
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected())
        return;
    QDBusMessage msg = QDBusMessage::createMethodCall(service, path, service, method);
    bus.asyncCall(msg);
}

inline void notify_shell(const QString &method)
{
    call_session_async(SHELL_SERVICE, SHELL_PATH, method);
}

inline void notify_recents(const QString &method)
{
    call_session_async(RECENTS_SERVICE, RECENTS_PATH, method);
}

inline void notify_drawer(const QString &method)
{
    call_session_async(NOTIFY_SERVICE, NOTIFY_PATH, method);
}

}  // namespace shell::dbus
