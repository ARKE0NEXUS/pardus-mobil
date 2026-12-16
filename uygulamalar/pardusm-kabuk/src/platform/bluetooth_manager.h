// BlueZ client over the system D-Bus (MS1.06, SY4.07, K2.03).
//
// Tracks the first org.bluez.Adapter1 and every org.bluez.Device1 through
// ObjectManager + PropertiesChanged (no polling), and drives power, discovery,
// pairing, connection and removal asynchronously. Optionally registers an
// org.bluez.Agent1 ("DisplayYesNo") so pairing codes are confirmed in the shell;
// while the screen is locked every agent request is rejected.
#pragma once

#include "core/bluetooth_model.h"

#include <QDBusContext>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QMap>
#include <QObject>
#include <QSet>
#include <QString>
#include <QTimer>
#include <QVariantMap>

#include <functional>
#include <utility>
#include <vector>

class QDBusPendingCall;
class QDBusPendingCallWatcher;
class QDBusServiceWatcher;


class BluetoothManager;

// org.bluez.Agent1 implementation; method calls arrive from bluetoothd.
class BluetoothAgent : public QObject, protected QDBusContext
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.bluez.Agent1")

public:
    explicit BluetoothAgent(BluetoothManager *manager);

public Q_SLOTS:
    void Release();
    QString RequestPinCode(const QDBusObjectPath &device);
    void DisplayPinCode(const QDBusObjectPath &device, const QString &pincode);
    uint RequestPasskey(const QDBusObjectPath &device);
    void DisplayPasskey(const QDBusObjectPath &device, uint passkey, ushort entered);
    void RequestConfirmation(const QDBusObjectPath &device, uint passkey);
    void RequestAuthorization(const QDBusObjectPath &device);
    void AuthorizeService(const QDBusObjectPath &device, const QString &uuid);
    void Cancel();

private:
    void reject(const QString &reason);
    BluetoothManager *manager_;
};

class BluetoothManager : public QObject
{
    Q_OBJECT

public:
    static constexpr int DISCOVERY_MS = 30000;

    explicit BluetoothManager(QObject *parent = nullptr);
    ~BluetoothManager() override;

    // Registers the pairing agent as the default agent (only one shell process should).
    void enable_agent();
    void set_locked(bool locked);
    bool locked() const { return locked_; }

    bool has_adapter() const { return !adapter_path_.isEmpty(); }
    bool powered() const { return powered_; }
    bool discovering() const { return discovering_; }
    bool busy(const QString &device_path) const { return busy_.contains(device_path); }
    const shell::bt::DeviceList &devices() const { return devices_; }
    QString device_name(const QString &path) const;

    void set_powered(bool on);
    void start_discovery();
    void stop_discovery();
    void pair(const QString &device_path);
    void connect_device(const QString &device_path);
    void disconnect_device(const QString &device_path);
    void forget(const QString &device_path);
    void set_audio_profile(const QString &address, bool handsfree);
    void send_file_obex(const QString &address);

    // Answers the pending RequestConfirmation / RequestAuthorization / RequestPinCode / RequestPasskey.
    void answer_pairing(bool accept);
    void answer_pin(const QString &text);

Q_SIGNALS:
    void adapter_changed();   // presence, Powered or Discovering changed
    void devices_changed();   // any device added, removed or updated
    void operation_failed(const QString &device_name, const QString &dbus_error);
    // passkey < 0: authorization without a code (Just Works initiated by the remote side).
    void pairing_request(const QString &device_name, int passkey);
    void pairing_pin_request(const QString &device_name, bool numeric_passkey);
    // Code the user types on the remote keyboard; empty strings clear the prompt.
    void pairing_display(const QString &device_name, const QString &code);
    void low_battery_warning(const QString &device_name, int percent);
    void pairing_finished();

private Q_SLOTS:
    void on_interfaces_added(const QDBusMessage &msg);
    void on_interfaces_removed(const QDBusMessage &msg);
    void on_properties_changed(const QDBusMessage &msg);
    void on_call_finished(QDBusPendingCallWatcher *watcher);

private:
    friend class BluetoothAgent;
    using Callback = std::function<void()>;
    using ErrorCallback = std::function<void(const QString &)>;

    void load_objects();
    void reset();
    void apply_interfaces(const QString &path, const QMap<QString, QVariantMap> &interfaces);
    void apply_adapter(const QString &path, const QVariantMap &props);
    void apply_device(const QString &path, const QVariantMap &props, bool battery);
    void register_agent();
    void set_property(const QString &path, const QString &iface, const QString &name, const QVariant &value,
                      const Callback &on_success = {}, const ErrorCallback &on_error = {});
    void call(const QString &path, const QString &iface, const QString &method, const QVariantList &args,
              const QString &busy_path, int timeout_ms, const Callback &on_success = {});
    void watch(const QDBusPendingCall &call, const std::function<void(const QDBusMessage &)> &handler);
    void set_busy(const QString &path, bool busy);
    void report_error(const QString &device_path, const QString &error);
    void begin_agent_request(const QDBusMessage &msg, const QString &device_path, int passkey);
    void begin_pin_request(const QDBusMessage &msg, const QString &device_path, bool numeric_passkey);
    void drop_agent_request(bool accept);

    enum class ReplyMode { None, Confirm, PinCode, Passkey };

    QDBusServiceWatcher *watcher_ = nullptr;
    using Handler = std::function<void(const QDBusMessage &)>;
    using PendingCall = std::pair<QDBusPendingCallWatcher *, Handler>;
    std::vector<PendingCall> pending_calls_;
    BluetoothAgent *agent_ = nullptr;
    QString adapter_path_;
    bool powered_ = false;
    bool discovering_ = false;
    bool locked_ = false;
    bool agent_wanted_ = false;
    bool agent_registered_ = false;
    shell::bt::DeviceList devices_;
    QSet<QString> busy_;
    QSet<QString> low_battery_notified_;
    QTimer discovery_timer_;
    QDBusMessage pending_request_;
    ReplyMode reply_mode_ = ReplyMode::None;
    bool has_pending_request_ = false;
};
