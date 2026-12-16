#include "platform/system_controls.h"

#include "common/dbus_contract.h"
#include "core/brightness.h"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusVariant>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>

#include <algorithm>

namespace {

QString read_sysfs(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return QString::fromLatin1(file.readAll()).trimmed();
}

void write_sysfs(const QString &path, const QString &value)
{
    QFile file(path);
    if (file.open(QIODevice::WriteOnly))
        file.write(value.toLatin1());
}

QString first_sysfs_device(const QString &root, const QStringList &patterns)
{
    QDir dir(root);
    if (!dir.exists())
        return {};
    const QStringList names = dir.entryList(patterns, QDir::Dirs | QDir::NoDotAndDotDot);
    return names.isEmpty() ? QString() : dir.filePath(names.first());
}

}  // namespace

SystemControls::SystemControls(QObject *parent) : QObject(parent)
{
    torch_path_ = first_sysfs_device(QStringLiteral("/sys/class/leds"),
                                     {QStringLiteral("*flash*"), QStringLiteral("*torch*")});

    backlight_path_ = first_sysfs_device(QStringLiteral("/sys/class/backlight"), {QStringLiteral("*")});
    if (!backlight_path_.isEmpty()) {
        backlight_name_ = QFileInfo(backlight_path_).fileName();
        max_brightness_ = read_sysfs(backlight_path_ + QStringLiteral("/max_brightness")).toInt();
    }

    find_logind_session();
}

int SystemControls::current_brightness_percent() const
{
    if (backlight_path_.isEmpty() || max_brightness_ <= 0)
        return 50;
    const int current = read_sysfs(backlight_path_ + QStringLiteral("/brightness")).toInt();
    return shell::brightness::raw_to_percent(current, max_brightness_);
}

void SystemControls::refresh_states()
{
    query_wifi();
    query_volume();
}

void SystemControls::find_logind_session()
{
    QDBusConnection sys_bus = QDBusConnection::systemBus();
    if (!sys_bus.isConnected())
        return;
    QDBusMessage msg = QDBusMessage::createMethodCall(
        shell::dbus::LOGIN_SERVICE, shell::dbus::LOGIN_PATH, shell::dbus::LOGIN_MANAGER,
        QStringLiteral("GetSessionByPID"));
    msg << static_cast<quint32>(QCoreApplication::applicationPid());
    auto *watcher = new QDBusPendingCallWatcher(sys_bus.asyncCall(msg, 2000), this);
    pending_calls_.push_back(watcher);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *w) {
        pending_calls_.erase(std::remove(pending_calls_.begin(), pending_calls_.end(), w), pending_calls_.end());
        const QDBusPendingReply<QDBusObjectPath> reply = *w;
        if (reply.isValid())
            logind_session_path_ = reply.value().path();
        w->deleteLater();
    });
}

void SystemControls::query_wifi()
{
    QDBusConnection sys_bus = QDBusConnection::systemBus();
    if (!sys_bus.isConnected())
        return;
    QDBusMessage msg = QDBusMessage::createMethodCall(
        shell::dbus::NM_SERVICE, shell::dbus::NM_PATH, shell::dbus::DBUS_PROPERTIES, QStringLiteral("Get"));
    msg << shell::dbus::NM_SERVICE << QStringLiteral("WirelessEnabled");
    auto *watcher = new QDBusPendingCallWatcher(sys_bus.asyncCall(msg, 2000), this);
    pending_calls_.push_back(watcher);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *w) {
        pending_calls_.erase(std::remove(pending_calls_.begin(), pending_calls_.end(), w), pending_calls_.end());
        const QDBusPendingReply<QDBusVariant> reply = *w;
        if (!reply.isError())
            Q_EMIT wifi_state_changed(reply.value().variant().toBool());
        w->deleteLater();
    });
}

void SystemControls::query_volume()
{
    if (volume_probe_ && volume_probe_->state() != QProcess::NotRunning)
        return;
    if (!volume_probe_) {
        volume_probe_ = new QProcess(this);
        connect(volume_probe_, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this,
                [this](int exit_code, QProcess::ExitStatus exit_status) {
                    if (exit_status != QProcess::NormalExit || exit_code != 0)
                        return;
                    const std::string output = volume_probe_->readAllStandardOutput().toStdString();
                    if (const auto status = shell::brightness::parse_wpctl_volume(output))
                        Q_EMIT volume_state_changed(status->percent, status->muted);
                });
    }
    volume_probe_->start(QStringLiteral("wpctl"),
                         {QStringLiteral("get-volume"), QStringLiteral("@DEFAULT_AUDIO_SINK@")});
}

void SystemControls::set_wifi(bool enabled)
{
    QDBusConnection sys_bus = QDBusConnection::systemBus();
    if (!sys_bus.isConnected())
        return;
    QDBusMessage msg = QDBusMessage::createMethodCall(
        shell::dbus::NM_SERVICE, shell::dbus::NM_PATH, shell::dbus::DBUS_PROPERTIES, QStringLiteral("Set"));
    msg << shell::dbus::NM_SERVICE << QStringLiteral("WirelessEnabled") << QVariant::fromValue(QDBusVariant(enabled));
    sys_bus.asyncCall(msg);
}

void SystemControls::set_bluetooth(bool enabled)
{
    QProcess::startDetached(QStringLiteral("bluetoothctl"),
                            {QStringLiteral("power"), enabled ? QStringLiteral("on") : QStringLiteral("off")});
}

void SystemControls::set_airplane_mode(bool enabled)
{
    QProcess::startDetached(QStringLiteral("nmcli"),
                            {QStringLiteral("radio"), QStringLiteral("all"),
                             enabled ? QStringLiteral("off") : QStringLiteral("on")});
}

void SystemControls::set_dark_theme(bool enabled)
{
    QProcess::startDetached(QStringLiteral("gsettings"),
                            {QStringLiteral("set"), QStringLiteral("org.gnome.desktop.interface"),
                             QStringLiteral("color-scheme"),
                             enabled ? QStringLiteral("prefer-dark") : QStringLiteral("default")});
}

void SystemControls::set_flashlight(bool enabled)
{
    if (torch_path_.isEmpty())
        return;
    const int max_val = std::max(1, read_sysfs(torch_path_ + QStringLiteral("/max_brightness")).toInt());
    write_sysfs(torch_path_ + QStringLiteral("/brightness"), QString::number(enabled ? max_val : 0));
}

void SystemControls::set_brightness(int percent)
{
    if (backlight_path_.isEmpty() || max_brightness_ <= 0)
        return;
    const int raw = shell::brightness::percent_to_raw(percent, max_brightness_);
    write_raw_brightness(raw);
}

void SystemControls::write_raw_brightness(int raw_value)
{
    // K2.08: prefer systemd-logind SetBrightness D-Bus call (unprivileged user safe),
    // falling back to sysfs only when session path is unavailable.
    QDBusConnection sys_bus = QDBusConnection::systemBus();
    if (sys_bus.isConnected() && !logind_session_path_.isEmpty() && !backlight_name_.isEmpty()) {
        QDBusMessage msg = QDBusMessage::createMethodCall(
            shell::dbus::LOGIN_SERVICE, logind_session_path_, shell::dbus::LOGIN_SESSION,
            QStringLiteral("SetBrightness"));
        msg << QStringLiteral("backlight") << backlight_name_ << static_cast<quint32>(std::max(1, raw_value));
        sys_bus.asyncCall(msg);
        return;
    }
    write_sysfs(backlight_path_ + QStringLiteral("/brightness"), QString::number(raw_value));
}

void SystemControls::set_volume(int percent)
{
    QProcess::startDetached(QStringLiteral("wpctl"),
                            {QStringLiteral("set-volume"), QStringLiteral("@DEFAULT_AUDIO_SINK@"),
                             QStringLiteral("%1%").arg(std::clamp(percent, 0, 100))});
}
