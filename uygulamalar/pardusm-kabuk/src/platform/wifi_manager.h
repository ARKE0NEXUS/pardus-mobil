// NetworkManager client over D-Bus + async nmcli (MS1.05: Wi-Fi, WPA3-SAE, hidden SSIDs,
// Enterprise eduroam PEAP / EAP-TLS, and Personal Hotspot AP).
#pragma once

#include "core/wifi_model.h"

#include <QObject>
#include <QString>

#include <vector>

class QProcess;

class WifiManager : public QObject
{
    Q_OBJECT

public:
    explicit WifiManager(QObject *parent = nullptr);
    ~WifiManager() override;

    void set_locked(bool locked) { locked_ = locked; }
    bool locked() const { return locked_; }
    bool has_hardware() const { return has_hardware_; }
    bool enabled() const { return enabled_; }
    bool scanning() const { return scanning_; }
    QString active_ssid() const { return active_ssid_; }
    bool hotspot_active() const { return hotspot_active_; }
    QString hotspot_ssid() const { return hotspot_ssid_; }
    QString hotspot_password() const { return hotspot_password_; }
    const std::vector<shell::wifi::WifiNetwork> &networks() const { return networks_; }

    void refresh();
    void set_enabled(bool on);
    void connect_network(const shell::wifi::WifiConnectSpec &spec);
    void disconnect_active();
    void start_hotspot(const QString &ssid, const QString &password);
    void stop_hotspot();

Q_SIGNALS:
    void state_changed();
    void operation_failed(const QString &message);

private:
    void probe_radio_and_scan();
    void finish_op(const QString &err);

    QProcess *scan_proc_ = nullptr;
    QProcess *op_proc_ = nullptr;
    std::vector<shell::wifi::WifiNetwork> networks_;
    QString active_ssid_;
    QString hotspot_ssid_ = QStringLiteral("Pardus-Mobil");
    QString hotspot_password_ = QStringLiteral("pardus1234");
    bool has_hardware_ = false;
    bool enabled_ = true;
    bool scanning_ = false;
    bool hotspot_active_ = false;
    bool locked_ = false;
};
