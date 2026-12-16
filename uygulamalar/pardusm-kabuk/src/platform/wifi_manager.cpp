#include "platform/wifi_manager.h"

#include "common/dbus_contract.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusVariant>
#include <QDir>
#include <QProcess>
#include <QStringList>

namespace {

QStringList to_qstringlist(const std::vector<std::string> &args)
{
    QStringList out;
    out.reserve(static_cast<int>(args.size()));
    for (const auto &s : args)
        out << QString::fromStdString(s);
    return out;
}

}  // namespace

WifiManager::WifiManager(QObject *parent) : QObject(parent)
{
    const QDir net_dir(QStringLiteral("/sys/class/net"));
    for (const QString &iface : net_dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        if (QDir(net_dir.filePath(iface) + QStringLiteral("/wireless")).exists()
            || QDir(net_dir.filePath(iface) + QStringLiteral("/phy80211")).exists()) {
            has_hardware_ = true;
            break;
        }
    }
    refresh();
}

WifiManager::~WifiManager()
{
    for (QProcess *proc : {scan_proc_, op_proc_}) {
        if (proc && proc->state() != QProcess::NotRunning) {
            proc->kill();
            proc->waitForFinished(100);
        }
    }
}

void WifiManager::refresh()
{
    probe_radio_and_scan();
}

void WifiManager::probe_radio_and_scan()
{
    if (scan_proc_ && scan_proc_->state() != QProcess::NotRunning)
        return;
    if (!scan_proc_) {
        scan_proc_ = new QProcess(this);
        connect(scan_proc_, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this,
                [this](int code, QProcess::ExitStatus status) {
                    scanning_ = false;
                    if (status == QProcess::NormalExit && code == 0) {
                        const std::string out = scan_proc_->readAllStandardOutput().toStdString();
                        networks_ = shell::wifi::parse_nmcli_scan(out);
                        active_ssid_.clear();
                        for (const auto &net : networks_) {
                            if (net.active) {
                                active_ssid_ = QString::fromStdString(net.ssid);
                                break;
                            }
                        }
                        if (!networks_.empty())
                            has_hardware_ = true;
                    }
                    Q_EMIT state_changed();
                });
    }
    scanning_ = true;
    Q_EMIT state_changed();
    scan_proc_->start(
        QStringLiteral("nmcli"),
        {QStringLiteral("-t"), QStringLiteral("-f"), QStringLiteral("IN-USE,SSID,BSSID,SIGNAL,FREQ,SECURITY"),
         QStringLiteral("device"), QStringLiteral("wifi"), QStringLiteral("list"), QStringLiteral("--rescan"),
         QStringLiteral("auto")});
}

void WifiManager::set_enabled(bool on)
{
    if (locked_)
        return;
    enabled_ = on;
    QDBusConnection sys = QDBusConnection::systemBus();
    if (sys.isConnected()) {
        QDBusMessage msg = QDBusMessage::createMethodCall(
            shell::dbus::NM_SERVICE, shell::dbus::NM_PATH, shell::dbus::DBUS_PROPERTIES, QStringLiteral("Set"));
        msg << shell::dbus::NM_SERVICE << QStringLiteral("WirelessEnabled")
            << QVariant::fromValue(QDBusVariant(on));
        sys.asyncCall(msg);
    }
    Q_EMIT state_changed();
    if (on)
        refresh();
}

void WifiManager::connect_network(const shell::wifi::WifiConnectSpec &spec)
{
    if (locked_ || spec.ssid.empty())
        return;
    const QString con_name = QStringLiteral("pardusm-") + QString::fromStdString(spec.ssid);
    const std::vector<std::string> raw_args = shell::wifi::build_nmcli_connect_args(spec, con_name.toStdString());
    if (raw_args.empty())
        return;

    if (op_proc_ && op_proc_->state() != QProcess::NotRunning)
        op_proc_->kill();
    if (!op_proc_) {
        op_proc_ = new QProcess(this);
        connect(op_proc_, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this,
                [this](int code, QProcess::ExitStatus status) {
                    if (status == QProcess::NormalExit && code == 0) {
                        finish_op({});
                    } else {
                        const QString err = QString::fromUtf8(op_proc_->readAllStandardError()).trimmed();
                        finish_op(err.isEmpty() ? tr("Could not connect to Wi-Fi network") : err);
                    }
                });
    }
    op_proc_->start(QStringLiteral("nmcli"), to_qstringlist(raw_args));
}

void WifiManager::disconnect_active()
{
    if (locked_)
        return;
    if (active_ssid_.isEmpty())
        return;
    QProcess::startDetached(QStringLiteral("nmcli"),
                            {QStringLiteral("connection"), QStringLiteral("down"), active_ssid_});
    active_ssid_.clear();
    Q_EMIT state_changed();
}

void WifiManager::start_hotspot(const QString &ssid, const QString &password)
{
    if (locked_ || ssid.trimmed().isEmpty())
        return;
    hotspot_ssid_ = ssid.trimmed();
    hotspot_password_ = password;
    if (password.size() >= 8) {
        QProcess::startDetached(QStringLiteral("nmcli"),
                                {QStringLiteral("device"), QStringLiteral("wifi"), QStringLiteral("hotspot"),
                                 QStringLiteral("ssid"), hotspot_ssid_, QStringLiteral("password"), hotspot_password_});
    } else {
        QProcess::startDetached(QStringLiteral("nmcli"),
                                {QStringLiteral("device"), QStringLiteral("wifi"), QStringLiteral("hotspot"),
                                 QStringLiteral("ssid"), hotspot_ssid_});
    }
    hotspot_active_ = true;
    Q_EMIT state_changed();
}

void WifiManager::stop_hotspot()
{
    if (locked_)
        return;
    QProcess::startDetached(QStringLiteral("nmcli"),
                            {QStringLiteral("connection"), QStringLiteral("down"), QStringLiteral("Hotspot")});
    hotspot_active_ = false;
    Q_EMIT state_changed();
}

void WifiManager::finish_op(const QString &err)
{
    if (!err.isEmpty())
        Q_EMIT operation_failed(err);
    refresh();
}
