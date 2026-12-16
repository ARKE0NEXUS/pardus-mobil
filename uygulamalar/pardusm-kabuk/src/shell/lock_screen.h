// Lock screen overlay surface (--lock): PAM password/PIN check off the UI thread,
// exponential persistent brute-force lockout, hardware power-key & logind integration,
// idle auto-dim on lock screen, and Emergency (112) medical card access.
#pragma once

#include "core/idle_manager.h"
#include "core/spring.h"

#include <QAbstractButton>
#include <QDBusUnixFileDescriptor>
#include <QElapsedTimer>
#include <QTimer>
#include <QWidget>

#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

class CameraPanel;
class EmergencyPanel;
class PowerKeyListener;
class QCloseEvent;
class QDBusPendingCallWatcher;
class QLabel;
class QLineEdit;
class QPushButton;
class SystemControls;

// Circular keypad button compressing with spring animation on press.
class KeypadButton : public QAbstractButton
{
    Q_OBJECT

public:
    KeypadButton(const QString &label, const char *glyph_path, int diameter, QWidget *parent = nullptr);
    QSize sizeHint() const override { return {diameter_, diameter_}; }
    void set_diameter(int diameter);

protected:
    void paintEvent(QPaintEvent *) override;

private:
    const char *glyph_path_;
    int diameter_;
    shell::core::Spring spring_;
    shell::core::SpringValue scale_{1.0, 1.0};
    QTimer timer_;
    QElapsedTimer clock_;
};

class LockScreen : public QWidget
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "tr.org.pardus.mobil.Kilit")

public:
    explicit LockScreen(QWidget *parent = nullptr);
    ~LockScreen() override;

    void set_layer_shell(bool enabled) { layer_shell_ = enabled; }
    bool is_locked() const { return locked_; }
    void set_emergency_mode(bool active);
    void set_camera_mode(bool active);
    bool is_emergency_active() const { return emergency_active_; }
    bool is_camera_active() const { return camera_active_; }

public Q_SLOTS:
    // Preserved D-Bus slot/signal signatures for logind & IPC compatibility.
    Q_SCRIPTABLE void kilitle();
    Q_SCRIPTABLE void disaridan_ac();
    Q_SCRIPTABLE bool KilitliMi() const { return locked_; }

Q_SIGNALS:
    Q_SCRIPTABLE void KilitDegisti(bool locked);

protected:
    bool event(QEvent *ev) override;
    void paintEvent(QPaintEvent *) override;
    void keyPressEvent(QKeyEvent *ev) override;
    void resizeEvent(QResizeEvent *ev) override;
    void closeEvent(QCloseEvent *ev) override;

private Q_SLOTS:
    void on_auth_finished(quint64 attempt_id, bool authenticated);

private:
    struct SharedRef {
        std::mutex lock;
        LockScreen *target = nullptr;
    };

    void connect_logind_session();
    void update_locked_hint(bool locked);
    void append_digit(QChar digit);
    void backspace();
    void submit_pin();
    void unlock();
    void scrub_buffers();
    void set_inputs_enabled(bool enabled);
    void set_password_mode(bool active);
    void update_clock();
    void set_status_message(const QString &text, bool is_error = false);
    void tick_penalty();
    void tick_idle();
    void notify_user_activity();
    void trigger_shake();
    void log_ready_status();

    std::shared_ptr<SharedRef> shared_ref_;
    std::uint64_t attempt_seq_ = 0;
    QString pin_buffer_;
    bool locked_ = false;
    bool checking_auth_ = false;
    bool layer_shell_ = false;
    bool password_mode_ = false;
    bool emergency_active_ = false;
    bool camera_active_ = false;
    bool dimmed_by_idle_ = false;
    int pre_dim_brightness_ = 50;
    int failure_count_ = 0;
    int penalty_sec_ = 0;
    std::string state_path_;
    QString logind_session_path_;
    QDBusUnixFileDescriptor power_inhibitor_fd_;
    std::vector<QDBusPendingCallWatcher *> pending_calls_;

    QLabel *clock_label_ = nullptr;
    QLabel *date_label_ = nullptr;
    QLabel *status_label_ = nullptr;
    QLabel *mode_toggle_label_ = nullptr;
    QWidget *pin_dots_ = nullptr;
    QWidget *keypad_widget_ = nullptr;
    QLineEdit *password_input_ = nullptr;
    EmergencyPanel *emergency_panel_ = nullptr;
    CameraPanel *camera_panel_ = nullptr;
    QPushButton *emergency_button_ = nullptr;
    QPushButton *camera_quick_btn_ = nullptr;
    PowerKeyListener *power_key_ = nullptr;
    SystemControls *system_controls_ = nullptr;
    shell::idle::IdleManager idle_manager_;

    QTimer clock_timer_;
    QTimer penalty_timer_;
    QTimer idle_timer_;
    QTimer shake_timer_;
    QElapsedTimer shake_clock_;
    QElapsedTimer monotonic_clock_;
    shell::core::Spring shake_spring_{900.0, 0.16};
    shell::core::SpringValue shake_offset_;
};
