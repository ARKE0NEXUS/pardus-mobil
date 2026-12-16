// Asynchronous bridge to NetworkManager, systemd-logind, PipeWire (wpctl),
// gsettings, and sysfs backlight/torch hardware controls (K2.03, K2.08, K2.12).
#pragma once

#include <QObject>
#include <QString>

#include <vector>

class QDBusPendingCallWatcher;
class QProcess;

class SystemControls : public QObject
{
    Q_OBJECT

public:
    explicit SystemControls(QObject *parent = nullptr);
    ~SystemControls() override;

    bool has_flashlight() const { return !torch_path_.isEmpty(); }
    bool has_brightness() const { return max_brightness_ > 0; }
    int current_brightness_percent() const;

    void refresh_states();

    void set_wifi(bool enabled);
    void set_wwan(bool enabled);
    void set_airplane_mode(bool enabled);
    void set_dark_theme(bool enabled);
    void set_flashlight(bool enabled);
    void set_brightness(int percent);
    void set_volume(int percent);
    void set_osk_visible(bool visible);
    void media_control(const QString &action);
    void open_app(const QString &program, const QStringList &args = {});
    void request_lock();

Q_SIGNALS:
    void wifi_state_changed(bool enabled);
    void wwan_state_changed(bool enabled);
    void volume_state_changed(int percent, bool muted);

private:
    void query_nm_bool(const QString &property, bool cellular);
    void set_nm_bool(const QString &property, bool enabled);
    void query_volume();
    void find_logind_session();
    void write_raw_brightness(int raw_value);

    QString torch_path_;
    QString backlight_path_;
    QString backlight_name_;
    QString logind_session_path_;
    int max_brightness_ = 0;

    std::vector<QDBusPendingCallWatcher *> pending_calls_;
    QProcess *volume_probe_ = nullptr;
};
