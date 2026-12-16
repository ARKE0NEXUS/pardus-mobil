#include "platform/bluetooth_manager.h"

#include "common/dbus_contract.h"
#include "common/log.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMetaType>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>
#include <QDBusVariant>
#include <QProcess>

#include <algorithm>

namespace {

using InterfaceMap = QMap<QString, QVariantMap>;
using ManagedObjects = QMap<QDBusObjectPath, InterfaceMap>;

const QString BLUEZ = QStringLiteral("org.bluez");
const QString ADAPTER_IFACE = QStringLiteral("org.bluez.Adapter1");
const QString DEVICE_IFACE = QStringLiteral("org.bluez.Device1");
const QString BATTERY_IFACE = QStringLiteral("org.bluez.Battery1");
const QString AGENT_MANAGER_IFACE = QStringLiteral("org.bluez.AgentManager1");
const QString OBJECT_MANAGER_IFACE = QStringLiteral("org.freedesktop.DBus.ObjectManager");
const QString AGENT_PATH = QStringLiteral("/tr/org/pardus/mobil/BluetoothAgent");
const QString REJECTED = QStringLiteral("org.bluez.Error.Rejected");

template <typename T>
T demarshal(const QVariant &v)
{
    if (v.canConvert<QDBusArgument>())
        return qdbus_cast<T>(v.value<QDBusArgument>());
    return v.value<T>();
}

QVariant unwrap(const QVariant &v)
{
    return v.canConvert<QDBusVariant>() ? v.value<QDBusVariant>().variant() : v;
}

}  // namespace

// ------------------------------------------------------------------ agent

BluetoothAgent::BluetoothAgent(BluetoothManager *manager) : QObject(manager), manager_(manager) {}

void BluetoothAgent::reject(const QString &reason)
{
    sendErrorReply(REJECTED, reason);
}

void BluetoothAgent::Release() {}

QString BluetoothAgent::RequestPinCode(const QDBusObjectPath &device)
{
    // Legacy (pre-2.1) audio accessories use a fixed PIN; only answer pairings we started.
    const shell::bt::Device *d = manager_->devices().find(device.path().toStdString());
    if (!manager_->locked() && d && manager_->busy(device.path())
        && shell::bt::kind_from_icon(d->icon) == shell::bt::DeviceKind::Audio)
        return QStringLiteral("0000");
    reject(QStringLiteral("PIN entry is not supported"));
    return {};
}

void BluetoothAgent::DisplayPinCode(const QDBusObjectPath &device, const QString &pincode)
{
    if (manager_->locked()) {
        reject(QStringLiteral("Screen locked"));
        return;
    }
    Q_EMIT manager_->pairing_display(manager_->device_name(device.path()), pincode);
}

uint BluetoothAgent::RequestPasskey(const QDBusObjectPath &)
{
    reject(QStringLiteral("Passkey entry is not supported"));
    return 0;
}

void BluetoothAgent::DisplayPasskey(const QDBusObjectPath &device, uint passkey, ushort)
{
    if (manager_->locked())
        return;
    Q_EMIT manager_->pairing_display(manager_->device_name(device.path()),
                                     QStringLiteral("%1").arg(passkey, 6, 10, QLatin1Char('0')));
}

void BluetoothAgent::RequestConfirmation(const QDBusObjectPath &device, uint passkey)
{
    if (manager_->locked()) {
        reject(QStringLiteral("Screen locked"));
        return;
    }
    setDelayedReply(true);
    manager_->begin_agent_request(message(), device.path(), static_cast<int>(passkey % 1000000U));
}

void BluetoothAgent::RequestAuthorization(const QDBusObjectPath &device)
{
    if (manager_->locked()) {
        reject(QStringLiteral("Screen locked"));
        return;
    }
    setDelayedReply(true);
    manager_->begin_agent_request(message(), device.path(), -1);
}

void BluetoothAgent::AuthorizeService(const QDBusObjectPath &device, const QString &)
{
    const shell::bt::Device *d = manager_->devices().find(device.path().toStdString());
    if (manager_->locked() || !d || !d->paired)
        reject(QStringLiteral("Device is not paired"));
}

void BluetoothAgent::Cancel()
{
    manager_->drop_agent_request(false);
}

// ------------------------------------------------------------------ manager

BluetoothManager::BluetoothManager(QObject *parent) : QObject(parent)
{
    discovery_timer_.setSingleShot(true);
    discovery_timer_.setInterval(DISCOVERY_MS);
    connect(&discovery_timer_, &QTimer::timeout, this, &BluetoothManager::stop_discovery);

    QDBusConnection bus = QDBusConnection::systemBus();
    if (!bus.isConnected())
        return;

    watcher_ = new QDBusServiceWatcher(BLUEZ, bus,
                                       QDBusServiceWatcher::WatchForRegistration
                                           | QDBusServiceWatcher::WatchForUnregistration,
                                       this);
    connect(watcher_, &QDBusServiceWatcher::serviceRegistered, this, [this] {
        load_objects();
        if (agent_wanted_)
            register_agent();
    });
    connect(watcher_, &QDBusServiceWatcher::serviceUnregistered, this, &BluetoothManager::reset);

    bus.connect(BLUEZ, QStringLiteral("/"), OBJECT_MANAGER_IFACE, QStringLiteral("InterfacesAdded"), this,
                SLOT(on_interfaces_added(QDBusMessage)));
    bus.connect(BLUEZ, QStringLiteral("/"), OBJECT_MANAGER_IFACE, QStringLiteral("InterfacesRemoved"), this,
                SLOT(on_interfaces_removed(QDBusMessage)));
    bus.connect(BLUEZ, QString(), shell::dbus::DBUS_PROPERTIES, QStringLiteral("PropertiesChanged"), this,
                SLOT(on_properties_changed(QDBusMessage)));
    load_objects();
}

BluetoothManager::~BluetoothManager()
{
    drop_agent_request(false);
    if (agent_registered_) {
        QDBusConnection bus = QDBusConnection::systemBus();
        QDBusMessage msg = QDBusMessage::createMethodCall(BLUEZ, QStringLiteral("/org/bluez"),
                                                          AGENT_MANAGER_IFACE, QStringLiteral("UnregisterAgent"));
        msg << QVariant::fromValue(QDBusObjectPath(AGENT_PATH));
        bus.call(msg, QDBus::NoBlock);
        bus.unregisterObject(AGENT_PATH);
    }
}

void BluetoothManager::set_locked(bool locked)
{
    locked_ = locked;
    if (locked_) {
        drop_agent_request(false);
        stop_discovery();
    }
}

QString BluetoothManager::device_name(const QString &path) const
{
    const shell::bt::Device *d = devices_.find(path.toStdString());
    return d ? QString::fromStdString(shell::bt::display_name(*d)) : tr("Unknown device");
}

void BluetoothManager::reset()
{
    drop_agent_request(false);
    adapter_path_.clear();
    powered_ = false;
    discovering_ = false;
    agent_registered_ = false;
    devices_.clear();
    busy_.clear();
    discovery_timer_.stop();
    Q_EMIT adapter_changed();
    Q_EMIT devices_changed();
}

void BluetoothManager::load_objects()
{
    QDBusConnection bus = QDBusConnection::systemBus();
    if (!bus.isConnected())
        return;
    QDBusMessage msg = QDBusMessage::createMethodCall(BLUEZ, QStringLiteral("/"), OBJECT_MANAGER_IFACE,
                                                      QStringLiteral("GetManagedObjects"));
    watch(bus.asyncCall(msg, 5000), [this](const QDBusMessage &reply) {
        if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().isEmpty())
            return;  // bluetoothd not running: stay quiet, the watcher re-runs us
        const auto objects = demarshal<ManagedObjects>(reply.arguments().constFirst());
        devices_.clear();
        adapter_path_.clear();
        for (auto it = objects.constBegin(); it != objects.constEnd(); ++it)
            apply_interfaces(it.key().path(), it.value());
        Q_EMIT adapter_changed();
        Q_EMIT devices_changed();
        if (agent_wanted_ && has_adapter())
            register_agent();
    });
}

void BluetoothManager::apply_interfaces(const QString &path, const InterfaceMap &interfaces)
{
    if (interfaces.contains(ADAPTER_IFACE))
        apply_adapter(path, interfaces.value(ADAPTER_IFACE));
    if (interfaces.contains(DEVICE_IFACE)) {
        // Devices on other adapters are ignored (phones have one controller).
        if (adapter_path_.isEmpty() || path.startsWith(adapter_path_ + QLatin1Char('/')))
            apply_device(path, interfaces.value(DEVICE_IFACE), false);
    }
    if (interfaces.contains(BATTERY_IFACE))
        apply_device(path, interfaces.value(BATTERY_IFACE), true);
}

void BluetoothManager::apply_adapter(const QString &path, const QVariantMap &props)
{
    if (!adapter_path_.isEmpty() && adapter_path_ != path)
        return;
    adapter_path_ = path;
    if (props.contains(QStringLiteral("Powered")))
        powered_ = unwrap(props.value(QStringLiteral("Powered"))).toBool();
    if (props.contains(QStringLiteral("Discovering"))) {
        discovering_ = unwrap(props.value(QStringLiteral("Discovering"))).toBool();
        if (!discovering_)
            discovery_timer_.stop();
    }
    if (!powered_)
        discovering_ = false;
}

void BluetoothManager::apply_device(const QString &path, const QVariantMap &props, bool battery)
{
    const std::string key = path.toStdString();
    shell::bt::Device device;
    if (const shell::bt::Device *existing = devices_.find(key))
        device = *existing;
    else if (battery)
        return;  // Battery1 before Device1: wait for the device itself
    device.path = key;

    for (auto it = props.constBegin(); it != props.constEnd(); ++it) {
        const QVariant v = unwrap(it.value());
        const QString &name = it.key();
        if (battery) {
            if (name == QLatin1String("Percentage"))
                device.battery = v.toInt();
        } else if (name == QLatin1String("Address")) {
            device.address = v.toString().toStdString();
        } else if (name == QLatin1String("Alias") || (name == QLatin1String("Name") && device.name.empty())) {
            device.name = v.toString().toStdString();
        } else if (name == QLatin1String("Icon")) {
            device.icon = v.toString().toStdString();
        } else if (name == QLatin1String("Paired")) {
            device.paired = v.toBool();
        } else if (name == QLatin1String("Connected")) {
            device.connected = v.toBool();
        } else if (name == QLatin1String("Trusted")) {
            device.trusted = v.toBool();
        } else if (name == QLatin1String("RSSI")) {
            device.rssi = v.toInt();
        }
    }
    devices_.upsert(device);
}

void BluetoothManager::on_interfaces_added(const QDBusMessage &msg)
{
    const QVariantList args = msg.arguments();
    if (args.size() < 2)
        return;
    const QString path = args.at(0).value<QDBusObjectPath>().path();
    const auto interfaces = demarshal<InterfaceMap>(args.at(1));
    const bool was_adapter = !adapter_path_.isEmpty();
    apply_interfaces(path, interfaces);
    if (!was_adapter && !adapter_path_.isEmpty()) {
        Q_EMIT adapter_changed();
        if (agent_wanted_)
            register_agent();
    }
    Q_EMIT devices_changed();
}

void BluetoothManager::on_interfaces_removed(const QDBusMessage &msg)
{
    const QVariantList args = msg.arguments();
    if (args.size() < 2)
        return;
    const QString path = args.at(0).value<QDBusObjectPath>().path();
    const QStringList interfaces = args.at(1).toStringList();
    if (path == adapter_path_ && interfaces.contains(ADAPTER_IFACE)) {
        reset();
        load_objects();  // another controller may remain
        return;
    }
    if (interfaces.contains(DEVICE_IFACE)) {
        devices_.remove(path.toStdString());
        busy_.remove(path);
        Q_EMIT devices_changed();
    } else if (interfaces.contains(BATTERY_IFACE)) {
        if (shell::bt::Device *d = devices_.find(path.toStdString())) {
            d->battery = -1;
            Q_EMIT devices_changed();
        }
    }
}

void BluetoothManager::on_properties_changed(const QDBusMessage &msg)
{
    const QVariantList args = msg.arguments();
    if (args.size() < 2)
        return;
    const QString iface = args.at(0).toString();
    const QString path = msg.path();
    const auto changed = demarshal<QVariantMap>(args.at(1));
    if (iface == ADAPTER_IFACE && path == adapter_path_) {
        apply_adapter(path, changed);
        Q_EMIT adapter_changed();
    } else if ((iface == DEVICE_IFACE || iface == BATTERY_IFACE) && devices_.find(path.toStdString())) {
        apply_device(path, changed, iface == BATTERY_IFACE);
        Q_EMIT devices_changed();
    }
}

void BluetoothManager::watch(const QDBusPendingCall &call, const std::function<void(const QDBusMessage &)> &handler)
{
    // Watchers are parented to `this`; the handler table keeps ownership explicit and
    // lets on_call_finished run through a member slot (no capturing functor objects).
    auto *w = new QDBusPendingCallWatcher(call, this);
    pending_calls_.emplace_back(w, handler);
    connect(w, &QDBusPendingCallWatcher::finished, this, &BluetoothManager::on_call_finished);
}

void BluetoothManager::on_call_finished(QDBusPendingCallWatcher *watcher)
{
    const auto it = std::find_if(pending_calls_.begin(), pending_calls_.end(),
                                 [watcher](const PendingCall &p) { return p.first == watcher; });
    watcher->deleteLater();
    if (it == pending_calls_.end())
        return;
    const Handler handler = std::move(it->second);
    pending_calls_.erase(it);
    if (handler)
        handler(watcher->reply());
}

// ------------------------------------------------------------------ operations

void BluetoothManager::set_busy(const QString &path, bool busy)
{
    if (path.isEmpty())
        return;
    if (busy)
        busy_.insert(path);
    else
        busy_.remove(path);
    Q_EMIT devices_changed();
}

void BluetoothManager::report_error(const QString &device_path, const QString &error)
{
    shell::log_line(QStringLiteral("bluetooth: %1 failed: %2").arg(device_path, error));
    const QString name = device_path.isEmpty() || device_path == adapter_path_ ? QString() : device_name(device_path);
    Q_EMIT operation_failed(name, error);
}

void BluetoothManager::call(const QString &path, const QString &iface, const QString &method,
                            const QVariantList &args, const QString &busy_path, int timeout_ms,
                            const Callback &on_success)
{
    QDBusConnection bus = QDBusConnection::systemBus();
    if (!bus.isConnected() || path.isEmpty())
        return;
    QDBusMessage msg = QDBusMessage::createMethodCall(BLUEZ, path, iface, method);
    msg.setArguments(args);
    set_busy(busy_path, true);
    watch(bus.asyncCall(msg, timeout_ms), [this, path, busy_path, on_success](const QDBusMessage &reply) {
        set_busy(busy_path, false);
        if (reply.type() == QDBusMessage::ErrorMessage)
            report_error(path, reply.errorName());
        else if (on_success)
            on_success();
    });
}

void BluetoothManager::set_property(const QString &path, const QString &iface, const QString &name,
                                    const QVariant &value, const Callback &on_success,
                                    const ErrorCallback &on_error)
{
    QDBusConnection bus = QDBusConnection::systemBus();
    if (!bus.isConnected() || path.isEmpty())
        return;
    QDBusMessage msg = QDBusMessage::createMethodCall(BLUEZ, path, shell::dbus::DBUS_PROPERTIES,
                                                      QStringLiteral("Set"));
    msg << iface << name << QVariant::fromValue(QDBusVariant(value));
    watch(bus.asyncCall(msg, 10000), [this, path, on_success, on_error](const QDBusMessage &reply) {
        if (reply.type() == QDBusMessage::ErrorMessage) {
            if (on_error)
                on_error(reply.errorName());
            else
                report_error(path, reply.errorName());
        } else if (on_success) {
            on_success();
        }
    });
}

void BluetoothManager::set_powered(bool on)
{
    if (!has_adapter() || locked_)
        return;
    const QString adapter = adapter_path_;
    set_property(adapter, ADAPTER_IFACE, QStringLiteral("Powered"), on, {}, [this, adapter, on](const QString &error) {
        if (!on || error != QLatin1String("org.bluez.Error.Blocked")) {
            report_error(adapter, error);
            return;
        }
        // Soft rfkill block (airplane mode): lift it for Bluetooth only, then retry once.
        auto *rfkill = new QProcess(this);
        connect(rfkill, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this,
                [this, rfkill, adapter](int code, QProcess::ExitStatus) {
                    rfkill->deleteLater();
                    if (code != 0) {
                        report_error(adapter, QStringLiteral("org.bluez.Error.Blocked"));
                        return;
                    }
                    set_property(adapter, ADAPTER_IFACE, QStringLiteral("Powered"), true);
                });
        rfkill->start(QStringLiteral("rfkill"), {QStringLiteral("unblock"), QStringLiteral("bluetooth")});
    });
}

void BluetoothManager::start_discovery()
{
    if (!powered_ || locked_)
        return;
    discovery_timer_.start();
    if (!discovering_)
        call(adapter_path_, ADAPTER_IFACE, QStringLiteral("StartDiscovery"), {}, {}, 5000);
}

void BluetoothManager::stop_discovery()
{
    discovery_timer_.stop();
    if (!discovering_ || adapter_path_.isEmpty())
        return;
    QDBusConnection bus = QDBusConnection::systemBus();
    QDBusMessage msg = QDBusMessage::createMethodCall(BLUEZ, adapter_path_, ADAPTER_IFACE,
                                                      QStringLiteral("StopDiscovery"));
    bus.asyncCall(msg, 5000);  // "not discovering" errors are harmless
}

void BluetoothManager::pair(const QString &device_path)
{
    if (locked_ || busy(device_path))
        return;
    stop_discovery();  // scanning slows down pairing on single-antenna chips
    call(device_path, DEVICE_IFACE, QStringLiteral("Pair"), {}, device_path, 60000, [this, device_path] {
        Q_EMIT pairing_finished();
        set_property(device_path, DEVICE_IFACE, QStringLiteral("Trusted"), true);
        connect_device(device_path);
    });
}

void BluetoothManager::connect_device(const QString &device_path)
{
    if (locked_ || busy(device_path))
        return;
    call(device_path, DEVICE_IFACE, QStringLiteral("Connect"), {}, device_path, 30000);
}

void BluetoothManager::disconnect_device(const QString &device_path)
{
    if (locked_ || busy(device_path))
        return;
    call(device_path, DEVICE_IFACE, QStringLiteral("Disconnect"), {}, device_path, 15000);
}

void BluetoothManager::forget(const QString &device_path)
{
    if (locked_ || adapter_path_.isEmpty())
        return;
    call(adapter_path_, ADAPTER_IFACE, QStringLiteral("RemoveDevice"),
         {QVariant::fromValue(QDBusObjectPath(device_path))}, device_path, 10000);
}

// ------------------------------------------------------------------ agent plumbing

void BluetoothManager::enable_agent()
{
    agent_wanted_ = true;
    if (has_adapter())
        register_agent();
}

void BluetoothManager::register_agent()
{
    QDBusConnection bus = QDBusConnection::systemBus();
    if (!bus.isConnected() || agent_registered_)
        return;
    if (!agent_) {
        agent_ = new BluetoothAgent(this);
        if (!bus.registerObject(AGENT_PATH, agent_, QDBusConnection::ExportAllSlots)) {
            shell::log_line(QStringLiteral("bluetooth: cannot export pairing agent"));
            return;
        }
    }
    const QString manager_path = QStringLiteral("/org/bluez");
    QDBusMessage reg = QDBusMessage::createMethodCall(BLUEZ, manager_path, AGENT_MANAGER_IFACE,
                                                      QStringLiteral("RegisterAgent"));
    reg << QVariant::fromValue(QDBusObjectPath(AGENT_PATH)) << QStringLiteral("DisplayYesNo");
    watch(bus.asyncCall(reg, 5000), [this, manager_path](const QDBusMessage &reply) {
        const bool already = reply.errorName() == QLatin1String("org.bluez.Error.AlreadyExists");
        if (reply.type() == QDBusMessage::ErrorMessage && !already) {
            shell::log_line(QStringLiteral("bluetooth: RegisterAgent failed: %1").arg(reply.errorName()));
            return;
        }
        agent_registered_ = true;
        QDBusMessage def = QDBusMessage::createMethodCall(BLUEZ, manager_path, AGENT_MANAGER_IFACE,
                                                          QStringLiteral("RequestDefaultAgent"));
        def << QVariant::fromValue(QDBusObjectPath(AGENT_PATH));
        QDBusConnection::systemBus().asyncCall(def, 5000);
    });
}

void BluetoothManager::begin_agent_request(const QDBusMessage &msg, const QString &device_path, int passkey)
{
    drop_agent_request(false);  // one prompt at a time; a new request supersedes the old one
    pending_request_ = msg;
    has_pending_request_ = true;
    Q_EMIT pairing_request(device_name(device_path), passkey);
}

void BluetoothManager::drop_agent_request(bool accept)
{
    if (!has_pending_request_)
        return;
    has_pending_request_ = false;
    QDBusConnection bus = QDBusConnection::systemBus();
    if (accept)
        bus.send(pending_request_.createReply());
    else
        bus.send(pending_request_.createErrorReply(REJECTED, QStringLiteral("Rejected by user")));
    pending_request_ = QDBusMessage();
    Q_EMIT pairing_finished();
}

void BluetoothManager::answer_pairing(bool accept)
{
    drop_agent_request(accept && !locked_);
}
