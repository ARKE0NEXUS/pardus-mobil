// Top status bar: clock, notification badge, DND indicator, Bluetooth, network status, battery.
// Queries NetworkManager, UPower, BlueZ, and notification state asynchronously over D-Bus.
#pragma once

#include <QTimer>
#include <QWidget>

#include <vector>

class BluetoothManager;
class QDBusPendingCallWatcher;
class QMouseEvent;

class StatusBar : public QWidget
{
    Q_OBJECT

public:
    static constexpr int HEIGHT = 34;  // Logical px

    explicit StatusBar(QWidget *parent = nullptr);
    void set_layer_shell(bool enabled) { layer_shell_ = enabled; }
    int notification_count() const { return notification_count_; }
    bool do_not_disturb() const { return dnd_; }
    // 0 = off or no adapter, 1 = on, 2 = a device is connected
    int bluetooth_level() const;
    // Headless test/preview override when NetworkManager/UPower D-Bus daemons are absent.
    void set_preview_indicators(bool wired_or_wifi, bool cellular, bool bluetooth, bool battery, double percent,
                                bool charging);

public Q_SLOTS:
    // Slot connected to D-Bus signal tr.org.pardus.mobil.Bildirim::DurumDegisti
    void set_notification_state(int count, bool dnd);

protected:
    bool event(QEvent *ev) override;
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *ev) override;
    void mouseReleaseEvent(QMouseEvent *ev) override;
    void showEvent(QShowEvent *ev) override;

private:
    enum class NetworkKind { Unknown, None, Wired, Wireless, Cellular };

    void refresh_all();
    void bind_notifications();
    void toggle_drawer();
    void fetch_dbus_property(const QString &service, const QString &path, const QString &iface,
                             const QString &prop, void (StatusBar::*handler)(const QVariant &));
    void handle_network_type(const QVariant &v);
    void handle_connectivity(const QVariant &v);
    void handle_battery_present(const QVariant &v);
    void handle_battery_percent(const QVariant &v);
    void handle_battery_state(const QVariant &v);
    void log_ready_status();

    BluetoothManager *bt_ = nullptr;
    QTimer poll_timer_;
    QString clock_text_;
    std::vector<QDBusPendingCallWatcher *> pending_calls_;
    NetworkKind network_ = NetworkKind::Unknown;
    bool full_connectivity_ = true;
    bool battery_present_ = false;
    double battery_percent_ = 0.0;
    bool battery_charging_ = false;
    int bt_override_ = -1;
    bool cellular_override_ = false;
    int notification_count_ = 0;
    bool dnd_ = false;
    bool pressed_ = false;
    bool layer_shell_ = false;
    bool first_show_ = true;
};
