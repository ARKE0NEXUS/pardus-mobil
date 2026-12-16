#include "shell/lock_screen.h"

#include "common/dbus_contract.h"
#include "common/log.h"
#include "common/painter_utils.h"
#include "common/theme.h"
#include "common/translator.h"
#include "core/brightness.h"
#include "core/layout_catalog.h"
#include "core/lock_state.h"
#include "core/text_util.h"
#include "platform/pam_auth.h"
#include "platform/power_key.h"
#include "platform/system_controls.h"
#include "shell/camera_panel.h"
#include "shell/emergency_panel.h"

#include <QCloseEvent>
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDateTime>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPushButton>
#include <QVBoxLayout>

#include <algorithm>
#include <strings.h>
#include <thread>

namespace {

constexpr qint64 POWER_OFF_HOLD_MS = 2000;
constexpr int LOCK_DIM_SEC = 20;
constexpr int LOCK_MAX_SEC = 60;

const char *keypad_sublabel(const QString &digit)
{
    if (digit == QLatin1String("2")) return "ABC";
    if (digit == QLatin1String("3")) return "DEF";
    if (digit == QLatin1String("4")) return "GHI";
    if (digit == QLatin1String("5")) return "JKL";
    if (digit == QLatin1String("6")) return "MNO";
    if (digit == QLatin1String("7")) return "PQRS";
    if (digit == QLatin1String("8")) return "TUV";
    if (digit == QLatin1String("9")) return "WXYZ";
    return nullptr;
}

class PinDotsIndicator : public QWidget
{
public:
    explicit PinDotsIndicator(QWidget *parent) : QWidget(parent) { setFixedHeight(28); }

    void set_state(int count, double offset_px)
    {
        count_ = count;
        offset_px_ = offset_px;
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const int slots = std::max(count_, 4);
        const double dot_size = 12.0;
        const double gap = 14.0;
        const double total_w = static_cast<double>(slots) * dot_size + static_cast<double>(slots - 1) * gap;
        double x = (width() - total_w) / 2.0 + offset_px_;
        for (int i = 0; i < slots; ++i) {
            const QRectF r(x, (height() - dot_size) / 2.0, dot_size, dot_size);
            if (i < count_) {
                painter.setPen(Qt::NoPen);
                painter.setBrush(shell::theme::ACCENT);
            } else {
                painter.setPen(QPen(QColor(0x13, 0x22, 0x2B, 68), 1.6));
                painter.setBrush(QColor(255, 255, 255, 95));
            }
            painter.drawEllipse(r);
            x += dot_size + gap;
        }
    }

private:
    int count_ = 0;
    double offset_px_ = 0.0;
};

}  // namespace

KeypadButton::KeypadButton(const QString &label, const char *glyph_path, int diameter, QWidget *parent)
    : QAbstractButton(parent), glyph_path_(glyph_path), diameter_(diameter)
{
    setText(label);
    setAccessibleName(label);
    setFocusPolicy(Qt::NoFocus);
    setAttribute(Qt::WA_InputMethodEnabled, false);
    setFixedSize(diameter, diameter);
    timer_.setTimerType(Qt::PreciseTimer);
    timer_.setInterval(16);
    connect(&timer_, &QTimer::timeout, this, [this] {
        if (spring_.advance(scale_, static_cast<double>(clock_.restart()) / 1000.0, 0.0008))
            timer_.stop();
        update();
    });
    const auto set_target = [this](double target) {
        scale_.target = target;
        if (!timer_.isActive()) {
            clock_.start();
            timer_.start();
        }
    };
    connect(this, &QAbstractButton::pressed, this, [set_target] { set_target(0.88); });
    connect(this, &QAbstractButton::released, this, [set_target] { set_target(1.0); });
}

void KeypadButton::set_diameter(int diameter)
{
    diameter_ = diameter;
    setFixedSize(qRound(diameter * 1.24), qRound(diameter * 0.72));
    update();
}

void KeypadButton::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    const QPointF center(width() / 2.0, height() / 2.0);
    painter.translate(center);
    painter.scale(scale_.value, scale_.value);
    painter.translate(-center);

    const QRectF bounds = QRectF(rect()).adjusted(2, 2, -2, -2);
    const bool is_confirm = (glyph_path_ == shell::layout::CONFIRM_GLYPH);
    const bool is_delete = (glyph_path_ == shell::layout::BACKSPACE_GLYPH);

    // Subtle elevation underneath architectural rectangular keycap (no iOS circles!)
    if (isEnabled() && !isDown()) {
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(0x0F, 0x17, 0x2A, is_confirm ? 28 : 14));
        painter.drawRoundedRect(bounds.translated(0, 1.5), 14.0, 14.0);
    }

    if (is_confirm) {
        QLinearGradient fill(bounds.topLeft(), bounds.bottomRight());
        fill.setColorAt(0.0, isDown() ? QColor(0x03, 0x69, 0xA1) : QColor(0x0E, 0xA5, 0xE9));
        fill.setColorAt(1.0, isDown() ? QColor(0x07, 0x59, 0x85) : QColor(0x02, 0x84, 0xC7));
        painter.setPen(QPen(QColor(255, 255, 255, 130), 1.0));
        painter.setBrush(isEnabled() ? QBrush(fill) : QBrush(QColor(0x02, 0x84, 0xC7, 90)));
    } else if (is_delete) {
        painter.setPen(QPen(QColor(15, 23, 42, 20), 1.0));
        painter.setBrush(QColor(255, 255, 255, isDown() ? 235 : 185));
    } else {
        painter.setPen(QPen(QColor(15, 23, 42, 16), 1.0));
        painter.setBrush(isDown() ? QColor(0xE0, 0xF2, 0xFE, 245)
                                  : QColor(255, 255, 255, isEnabled() ? 232 : 130));
    }
    painter.drawRoundedRect(bounds, 14.0, 14.0);

    const QColor fg = is_confirm ? Qt::white
                                 : (isEnabled() ? (is_delete ? shell::theme::TEXT_SECONDARY : shell::theme::TEXT_PRIMARY)
                                                : QColor(0x0F, 0x17, 0x2A, 90));
    if (glyph_path_) {
        const double glyph_sz = std::min(bounds.width(), bounds.height()) * 0.44;
        shell::gfx::draw_glyph(
            painter, glyph_path_,
            QRectF(center.x() - glyph_sz / 2.0, center.y() - glyph_sz / 2.0, glyph_sz, glyph_sz), fg, 2.2);
    } else {
        const char *sub = keypad_sublabel(text());
        QFont f = font();
        f.setPixelSize(qRound(bounds.height() * 0.48));
        f.setWeight(QFont::DemiBold);
        painter.setFont(f);
        painter.setPen(fg);
        if (sub) {
            painter.drawText(bounds.adjusted(14, 0, -bounds.width() * 0.36, 0), Qt::AlignLeft | Qt::AlignVCenter,
                             text());
            QFont sf = font();
            sf.setPixelSize(std::max(9, qRound(bounds.height() * 0.21)));
            sf.setWeight(QFont::Bold);
            sf.setLetterSpacing(QFont::AbsoluteSpacing, 0.8);
            painter.setFont(sf);
            painter.setPen(shell::theme::TEXT_MUTED);
            painter.drawText(bounds.adjusted(bounds.width() * 0.42, 0, -12, 0), Qt::AlignRight | Qt::AlignVCenter,
                             QLatin1String(sub));
        } else {
            painter.drawText(bounds, Qt::AlignCenter, text());
        }
    }
}

LockScreen::LockScreen(QWidget *parent)
    : QWidget(parent),
      shared_ref_(std::make_shared<SharedRef>()),
      idle_manager_({LOCK_DIM_SEC, LOCK_MAX_SEC, true}, 0)
{
    shared_ref_->target = this;
    monotonic_clock_.start();

    setWindowTitle(tr("Pardus Mobile lock screen"));
    setAttribute(Qt::WA_OpaquePaintEvent);
    setAttribute(Qt::WA_AcceptTouchEvents);
    setAttribute(Qt::WA_InputMethodEnabled, false);
    resize(390, 844);

    QPalette pal = palette();
    pal.setColor(QPalette::WindowText, shell::theme::TEXT_PRIMARY);
    setPalette(pal);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(24, 48, 24, 20);
    root->setSpacing(0);

    date_label_ = new QLabel(this);
    date_label_->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    QFont date_font = font();
    date_font.setPixelSize(16);
    date_font.setWeight(QFont::DemiBold);
    date_font.setLetterSpacing(QFont::AbsoluteSpacing, 0.3);
    date_label_->setFont(date_font);
    QPalette date_pal = date_label_->palette();
    date_pal.setColor(QPalette::WindowText, QColor(0x02, 0x84, 0xC7));
    date_label_->setPalette(date_pal);

    clock_label_ = new QLabel(this);
    clock_label_->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    QFont clock_font = font();
    clock_font.setPixelSize(68);
    clock_font.setWeight(QFont::Bold);
    clock_font.setLetterSpacing(QFont::AbsoluteSpacing, -2.0);
    clock_label_->setFont(clock_font);

    root->addWidget(clock_label_);
    root->addSpacing(2);
    root->addWidget(date_label_);
    root->addStretch(1);

    status_label_ = new QLabel(this);
    status_label_->setAlignment(Qt::AlignHCenter | Qt::AlignVCenter);
    QFont status_font = font();
    status_font.setPixelSize(14);
    status_font.setWeight(QFont::DemiBold);
    status_label_->setFont(status_font);
    status_label_->setStyleSheet(QStringLiteral(
        "QLabel { color: #0F172A; background: rgba(255,255,255,175);"
        " border: 1px solid rgba(255,255,255,240); border-radius: 14px; padding: 5px 16px; }"));
    root->addWidget(status_label_, 0, Qt::AlignHCenter);
    root->addSpacing(14);

    pin_dots_ = new PinDotsIndicator(this);
    root->addWidget(pin_dots_);

    password_input_ = new QLineEdit(this);
    password_input_->setEchoMode(QLineEdit::Password);
    password_input_->setAlignment(Qt::AlignCenter);
    password_input_->setMaximumWidth(360);
    password_input_->setPlaceholderText(tr("Password"));
    password_input_->setAccessibleName(tr("Password"));
    password_input_->setStyleSheet(shell::theme::password_field_style());
    password_input_->hide();
    connect(password_input_, &QLineEdit::returnPressed, this, [this] {
        notify_user_activity();
        if (checking_auth_ || penalty_sec_ > 0)
            return;
        pin_buffer_ = password_input_->text();
        submit_pin();
    });
    auto *pw_row = new QHBoxLayout;
    pw_row->addStretch(1);
    pw_row->addWidget(password_input_, 1);
    pw_row->addStretch(1);
    root->addLayout(pw_row);
    root->addSpacing(20);

    keypad_widget_ = new QWidget(this);
    keypad_widget_->setAttribute(Qt::WA_InputMethodEnabled, false);
    auto *pad_grid = new QGridLayout(keypad_widget_);
    pad_grid->setContentsMargins(0, 0, 0, 0);
    pad_grid->setHorizontalSpacing(10);
    pad_grid->setVerticalSpacing(10);
    constexpr int KEY_DIAMETER = 74;
    for (int digit = 1; digit <= 9; ++digit) {
        auto *key_btn = new KeypadButton(QString::number(digit), nullptr, KEY_DIAMETER, keypad_widget_);
        key_btn->setAccessibleName(tr("Key %1").arg(digit));
        connect(key_btn, &QAbstractButton::clicked, this, [this, digit] { append_digit(QChar(u'0' + digit)); });
        pad_grid->addWidget(key_btn, (digit - 1) / 3, (digit - 1) % 3);
    }
    auto *del_btn = new KeypadButton(tr("Delete"), shell::layout::BACKSPACE_GLYPH, KEY_DIAMETER, keypad_widget_);
    connect(del_btn, &QAbstractButton::clicked, this, &LockScreen::backspace);
    auto *zero_btn = new KeypadButton(QStringLiteral("0"), nullptr, KEY_DIAMETER, keypad_widget_);
    zero_btn->setAccessibleName(tr("Key %1").arg(0));
    connect(zero_btn, &QAbstractButton::clicked, this, [this] { append_digit(QChar(u'0')); });
    auto *ok_btn = new KeypadButton(tr("Unlock"), shell::layout::CONFIRM_GLYPH, KEY_DIAMETER, keypad_widget_);
    connect(ok_btn, &QAbstractButton::clicked, this, &LockScreen::submit_pin);

    pad_grid->addWidget(del_btn, 3, 0);
    pad_grid->addWidget(zero_btn, 3, 1);
    pad_grid->addWidget(ok_btn, 3, 2);

    auto *pad_row = new QHBoxLayout;
    pad_row->addStretch(1);
    pad_row->addWidget(keypad_widget_);
    pad_row->addStretch(1);
    root->addLayout(pad_row);
    root->addSpacing(18);

    emergency_panel_ = new EmergencyPanel(this);
    emergency_panel_->hide();
    connect(emergency_panel_, &EmergencyPanel::close_requested, this, [this] { set_emergency_mode(false); });
    auto *emg_row = new QHBoxLayout;
    emg_row->addStretch(1);
    emg_row->addWidget(emergency_panel_, 1);
    emg_row->addStretch(1);
    root->addLayout(emg_row);

    camera_panel_ = new CameraPanel(true, this);
    camera_panel_->setMaximumWidth(460);
    camera_panel_->hide();
    connect(camera_panel_, &CameraPanel::back_requested, this, [this] { set_camera_mode(false); });
    auto *cam_row = new QHBoxLayout;
    cam_row->addStretch(1);
    cam_row->addWidget(camera_panel_, 1);
    cam_row->addStretch(1);
    root->addLayout(cam_row);

    auto *bottom_row = new QHBoxLayout;
    bottom_row->setContentsMargins(10, 0, 10, 0);
    bottom_row->setSpacing(10);
    const bool show_alpha_toggle = shell::lock::is_alpha_password_enabled();
    mode_toggle_label_ = new QLabel(
        QStringLiteral("<a href='#' style='color:#007AFF; font-weight:600; text-decoration:none'>%1</a>")
            .arg(tr("Use password")),
        this);
    mode_toggle_label_->setAlignment(Qt::AlignHCenter | Qt::AlignVCenter);
    mode_toggle_label_->setFont(status_font);
    mode_toggle_label_->setMinimumHeight(36);
    mode_toggle_label_->setStyleSheet(QStringLiteral(
        "QLabel { background: rgba(255,255,255,215); border: 1px solid rgba(255,255,255,245);"
        " border-radius: 18px; padding: 6px 16px; font-size: 13px; }"));
    mode_toggle_label_->setVisible(show_alpha_toggle);
    connect(mode_toggle_label_, &QLabel::linkActivated, this, [this] {
        notify_user_activity();
        set_password_mode(!password_mode_);
    });

    emergency_button_ = new QPushButton(tr("Emergency (112)"), this);
    emergency_button_->setAccessibleName(tr("Emergency and medical info"));
    emergency_button_->setFocusPolicy(Qt::NoFocus);
    emergency_button_->setMinimumHeight(36);
    emergency_button_->setStyleSheet(shell::theme::danger_pill_style());
    connect(emergency_button_, &QPushButton::clicked, this, [this] {
        notify_user_activity();
        set_emergency_mode(!emergency_active_);
    });

    camera_quick_btn_ = new QPushButton(this);
    camera_quick_btn_->setAccessibleName(tr("Quick camera"));
    camera_quick_btn_->setToolTip(tr("Quick camera"));
    camera_quick_btn_->setFocusPolicy(Qt::NoFocus);
    camera_quick_btn_->setFixedSize(40, 40);
    camera_quick_btn_->setIcon(shell::gfx::glyph_icon(shell::layout::CAMERA_GLYPH, 19, shell::theme::TEXT_PRIMARY));
    camera_quick_btn_->setIconSize(QSize(19, 19));
    camera_quick_btn_->setStyleSheet(QStringLiteral(
        "QPushButton { background: rgba(255,255,255,232); border: 1px solid rgba(15,23,42,16);"
        " border-radius: 12px; }"
        "QPushButton:pressed { background: #E0F2FE; }"));
    connect(camera_quick_btn_, &QPushButton::clicked, this, [this] {
        notify_user_activity();
        set_camera_mode(!camera_active_);
    });

    bottom_row->addWidget(emergency_button_);
    bottom_row->addStretch(1);
    if (show_alpha_toggle) {
        bottom_row->addWidget(mode_toggle_label_);
        bottom_row->addStretch(1);
    }
    bottom_row->addWidget(camera_quick_btn_);
    root->addLayout(bottom_row);

    system_controls_ = new SystemControls(this);

    update_clock();
    clock_timer_.setInterval(2000);
    connect(&clock_timer_, &QTimer::timeout, this, &LockScreen::update_clock);
    clock_timer_.start();

    penalty_timer_.setInterval(1000);
    connect(&penalty_timer_, &QTimer::timeout, this, &LockScreen::tick_penalty);

    idle_timer_.setInterval(2000);
    connect(&idle_timer_, &QTimer::timeout, this, &LockScreen::tick_idle);

    shake_timer_.setTimerType(Qt::PreciseTimer);
    shake_timer_.setInterval(16);
    connect(&shake_timer_, &QTimer::timeout, this, [this] {
        if (shake_spring_.advance(shake_offset_, static_cast<double>(shake_clock_.restart()) / 1000.0, 0.4))
            shake_timer_.stop();
        static_cast<PinDotsIndicator *>(pin_dots_)->set_state(static_cast<int>(pin_buffer_.size()), shake_offset_.value);
    });

    power_key_ = new PowerKeyListener(this);
    connect(power_key_, &PowerKeyListener::released, this, [this](qint64 held_ms) {
        if (held_ms >= POWER_OFF_HOLD_MS) {
            shell::log_line(QStringLiteral("PARDUSM-LOCK long power press: shutting down"));
            QDBusMessage msg = QDBusMessage::createMethodCall(
                shell::dbus::LOGIN_SERVICE, shell::dbus::LOGIN_PATH, shell::dbus::LOGIN_MANAGER,
                QStringLiteral("PowerOff"));
            msg << !locked_;
            QDBusConnection::systemBus().asyncCall(msg);
        } else {
            kilitle();
        }
    });

    state_path_ = shell::lock::default_state_path();
    const shell::lock::LockPenaltyState saved = shell::lock::read_from_file(state_path_);
    failure_count_ = saved.failures;
    penalty_sec_ = shell::lock::remaining_penalty_seconds(saved, QDateTime::currentSecsSinceEpoch());
    if (penalty_sec_ > 0) {
        set_inputs_enabled(false);
        set_status_message(tr("Too many failed attempts: wait %1s").arg(penalty_sec_), true);
        penalty_timer_.start();
    } else {
        set_status_message(tr("Enter your PIN"));
    }

    QDBusConnection session_bus = QDBusConnection::sessionBus();
    if (session_bus.isConnected()) {
        session_bus.registerService(shell::dbus::LOCK_SERVICE);
        session_bus.registerObject(shell::dbus::LOCK_PATH, this,
                                   QDBusConnection::ExportScriptableSlots | QDBusConnection::ExportScriptableSignals);
    }

    QTimer::singleShot(0, this, &LockScreen::connect_logind_session);
    QTimer::singleShot(1500, this, &LockScreen::log_ready_status);
}

LockScreen::~LockScreen()
{
    {
        const std::lock_guard<std::mutex> guard(shared_ref_->lock);
        shared_ref_->target = nullptr;
    }
    scrub_buffers();
}

void LockScreen::scrub_buffers()
{
    if (!pin_buffer_.isEmpty()) {
        ::explicit_bzero(static_cast<void *>(pin_buffer_.data()),
                         static_cast<std::size_t>(pin_buffer_.size()) * sizeof(QChar));
        pin_buffer_.clear();
    }
    if (password_input_) {
        QString txt = password_input_->text();
        if (!txt.isEmpty())
            ::explicit_bzero(static_cast<void *>(txt.data()), static_cast<std::size_t>(txt.size()) * sizeof(QChar));
        password_input_->clear();
    }
}

void LockScreen::set_inputs_enabled(bool enabled)
{
    keypad_widget_->setEnabled(enabled);
    password_input_->setEnabled(enabled);
}

void LockScreen::connect_logind_session()
{
    QDBusConnection sys_bus = QDBusConnection::systemBus();
    if (!sys_bus.isConnected())
        return;

    QDBusMessage msg = QDBusMessage::createMethodCall(
        shell::dbus::LOGIN_SERVICE, shell::dbus::LOGIN_PATH, shell::dbus::LOGIN_MANAGER,
        QStringLiteral("GetSessionByPID"));
    msg << static_cast<quint32>(QCoreApplication::applicationPid());
    auto *sess_watcher = new QDBusPendingCallWatcher(sys_bus.asyncCall(msg, 3000), this);
    pending_calls_.push_back(sess_watcher);
    connect(sess_watcher, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *w) {
        pending_calls_.erase(std::remove(pending_calls_.begin(), pending_calls_.end(), w), pending_calls_.end());
        const QDBusPendingReply<QDBusObjectPath> reply = *w;
        w->deleteLater();
        if (reply.isValid()) {
            logind_session_path_ = reply.value().path();
            QDBusConnection bus = QDBusConnection::systemBus();
            bus.connect(shell::dbus::LOGIN_SERVICE, logind_session_path_, shell::dbus::LOGIN_SESSION,
                        QStringLiteral("Lock"), this, SLOT(kilitle()));
            bus.connect(shell::dbus::LOGIN_SERVICE, logind_session_path_, shell::dbus::LOGIN_SESSION,
                        QStringLiteral("Unlock"), this, SLOT(disaridan_ac()));
            update_locked_hint(locked_);
        } else {
            shell::log_line(
                QStringLiteral("PARDUSM-LOCK warning: logind session not found: %1").arg(reply.error().message()));
        }
    });

    if (power_key_->device_count() > 0) {
        QDBusMessage inhibit = QDBusMessage::createMethodCall(
            shell::dbus::LOGIN_SERVICE, shell::dbus::LOGIN_PATH, shell::dbus::LOGIN_MANAGER,
            QStringLiteral("Inhibit"));
        inhibit << QStringLiteral("handle-power-key") << QStringLiteral("Pardus Mobile shell")
                << QStringLiteral("Power button locks screen; long press shuts down") << QStringLiteral("block");
        auto *inhibit_watcher = new QDBusPendingCallWatcher(sys_bus.asyncCall(inhibit, 3000), this);
        pending_calls_.push_back(inhibit_watcher);
        connect(inhibit_watcher, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *w) {
            pending_calls_.erase(std::remove(pending_calls_.begin(), pending_calls_.end(), w), pending_calls_.end());
            const QDBusPendingReply<QDBusUnixFileDescriptor> reply = *w;
            w->deleteLater();
            if (reply.isValid())
                power_inhibitor_fd_ = reply.value();
            else
                shell::log_line(
                    QStringLiteral("PARDUSM-LOCK warning: could not inhibit power key: %1").arg(reply.error().message()));
        });
    }
}

void LockScreen::update_locked_hint(bool locked)
{
    if (logind_session_path_.isEmpty())
        return;
    QDBusMessage msg = QDBusMessage::createMethodCall(
        shell::dbus::LOGIN_SERVICE, logind_session_path_, shell::dbus::LOGIN_SESSION,
        QStringLiteral("SetLockedHint"));
    msg << locked;
    QDBusConnection::systemBus().asyncCall(msg);
}

void LockScreen::notify_user_activity()
{
    const auto action = idle_manager_.record_activity(monotonic_clock_.elapsed());
    if (action.restore_brightness && dimmed_by_idle_ && system_controls_->has_brightness()) {
        system_controls_->set_brightness(pre_dim_brightness_);
    }
    dimmed_by_idle_ = false;
}

void LockScreen::tick_idle()
{
    if (!locked_)
        return;
    const auto action = idle_manager_.tick(monotonic_clock_.elapsed());
    if (action.dim_screen && !dimmed_by_idle_ && system_controls_->has_brightness()) {
        pre_dim_brightness_ = system_controls_->current_brightness_percent();
        system_controls_->set_brightness(shell::brightness::MIN_PERCENT);
        dimmed_by_idle_ = true;
    }
}

void LockScreen::kilitle()
{
    if (locked_)
        return;
    ++attempt_seq_;
    locked_ = true;
    checking_auth_ = false;
    dimmed_by_idle_ = false;
    idle_manager_.record_activity(monotonic_clock_.elapsed());
    idle_timer_.start();
    set_camera_mode(false);
    set_emergency_mode(false);
    set_password_mode(false);
    set_inputs_enabled(penalty_sec_ == 0);
    if (penalty_sec_ == 0)
        set_status_message(tr("Enter your PIN"));
    show();
    raise();
    activateWindow();
    setFocus();
    if (system_controls_)
        system_controls_->set_osk_visible(false);
    update_locked_hint(true);
    Q_EMIT KilitDegisti(true);
    shell::log_line(QStringLiteral("PARDUSM-LOCK locked"));
}

void LockScreen::disaridan_ac()
{
    if (locked_) {
        shell::log_line(QStringLiteral("PARDUSM-LOCK unlocked externally (logind)"));
        unlock();
    }
}

void LockScreen::unlock()
{
    ++attempt_seq_;
    locked_ = false;
    checking_auth_ = false;
    idle_timer_.stop();
    notify_user_activity();
    failure_count_ = 0;
    penalty_sec_ = 0;
    penalty_timer_.stop();
    shell::lock::clear_file(state_path_);
    set_inputs_enabled(true);
    scrub_buffers();
    static_cast<PinDotsIndicator *>(pin_dots_)->set_state(0, 0.0);
    hide();
    update_locked_hint(false);
    Q_EMIT KilitDegisti(false);
}

void LockScreen::append_digit(QChar digit)
{
    notify_user_activity();
    if (!locked_ || checking_auth_ || penalty_sec_ > 0 || pin_buffer_.size() >= 32)
        return;
    pin_buffer_.append(digit);
    static_cast<PinDotsIndicator *>(pin_dots_)->set_state(static_cast<int>(pin_buffer_.size()), shake_offset_.value);
}

void LockScreen::backspace()
{
    notify_user_activity();
    if (checking_auth_ || pin_buffer_.isEmpty())
        return;
    pin_buffer_.chop(1);
    static_cast<PinDotsIndicator *>(pin_dots_)->set_state(static_cast<int>(pin_buffer_.size()), shake_offset_.value);
}

void LockScreen::submit_pin()
{
    notify_user_activity();
    if (!locked_ || checking_auth_ || penalty_sec_ > 0 || pin_buffer_.isEmpty())
        return;
    checking_auth_ = true;
    set_inputs_enabled(false);
    set_status_message(tr("Checking…"));
    const std::uint64_t id = ++attempt_seq_;
    const std::string username = shell::auth::current_username();
    std::string password = pin_buffer_.toStdString();
    scrub_buffers();
    static_cast<PinDotsIndicator *>(pin_dots_)->set_state(0, 0.0);

    auto ref = shared_ref_;
    std::thread([ref = std::move(ref), id, username, password = std::move(password)]() mutable {
        const bool ok = shell::auth::verify_password(username, password);
        if (!password.empty())
            ::explicit_bzero(password.data(), password.size());
        const std::lock_guard<std::mutex> guard(ref->lock);
        if (ref->target) {
            QMetaObject::invokeMethod(ref->target, "on_auth_finished", Qt::QueuedConnection,
                                      Q_ARG(quint64, static_cast<quint64>(id)), Q_ARG(bool, ok));
        }
    }).detach();
}

void LockScreen::on_auth_finished(quint64 attempt_id, bool authenticated)
{
    if (!locked_ || attempt_id != attempt_seq_)
        return;
    checking_auth_ = false;
    if (authenticated) {
        shell::log_line(QStringLiteral("PARDUSM-LOCK unlocked"));
        unlock();
        return;
    }
    const std::int64_t now_sec = QDateTime::currentSecsSinceEpoch();
    const shell::lock::LockPenaltyState updated = shell::lock::record_failed_attempt({failure_count_, 0}, now_sec);
    failure_count_ = updated.failures;
    shell::lock::write_to_file(state_path_, updated);
    scrub_buffers();
    trigger_shake();
    shell::log_line(QStringLiteral("PARDUSM-LOCK wrong password (attempt %1)").arg(failure_count_));
    const int wait_sec = shell::lock::remaining_penalty_seconds(updated, now_sec);
    if (wait_sec > 0) {
        penalty_sec_ = wait_sec;
        set_inputs_enabled(false);
        set_status_message(tr("Too many failed attempts: wait %1s").arg(penalty_sec_), true);
        penalty_timer_.start();
    } else {
        set_inputs_enabled(true);
        set_status_message(password_mode_ ? tr("Incorrect password") : tr("Incorrect PIN"), true);
        if (password_mode_)
            password_input_->setFocus();
    }
}

void LockScreen::tick_penalty()
{
    if (penalty_sec_ > 0)
        --penalty_sec_;
    if (penalty_sec_ <= 0) {
        penalty_sec_ = 0;
        penalty_timer_.stop();
        set_inputs_enabled(!checking_auth_);
        set_status_message(password_mode_ ? tr("Enter your password") : tr("Enter your PIN"));
        if (password_mode_ && !checking_auth_)
            password_input_->setFocus();
        return;
    }
    set_status_message(tr("Too many failed attempts: wait %1s").arg(penalty_sec_), true);
}

void LockScreen::trigger_shake()
{
    shake_offset_ = shell::core::SpringValue(0.0, 0.0);
    shake_offset_.velocity = 1400.0;
    shake_clock_.start();
    shake_timer_.start();
}

void LockScreen::set_password_mode(bool active)
{
    password_mode_ = active;
    scrub_buffers();
    static_cast<PinDotsIndicator *>(pin_dots_)->set_state(0, 0.0);
    keypad_widget_->setVisible(!active);
    pin_dots_->setVisible(!active);
    password_input_->setVisible(active);
    setAttribute(Qt::WA_InputMethodEnabled, active);
    if (system_controls_)
        system_controls_->set_osk_visible(active);
    if (mode_toggle_label_) {
        mode_toggle_label_->setText(
            QStringLiteral("<a href='#' style='color:#007AFF; font-weight:600; text-decoration:none'>%1</a>")
                .arg(active ? tr("Use PIN pad") : tr("Use password")));
    }
    if (active && penalty_sec_ == 0 && !checking_auth_)
        password_input_->setFocus();
    else if (!active)
        setFocus();
    if (penalty_sec_ == 0 && !checking_auth_)
        set_status_message(active ? tr("Enter your password") : tr("Enter your PIN"));
}

void LockScreen::set_emergency_mode(bool active)
{
    emergency_active_ = active;
    if (active) {
        camera_active_ = false;
        camera_panel_->hide();
        emergency_panel_->refresh();
        status_label_->hide();
        keypad_widget_->hide();
        pin_dots_->hide();
        password_input_->hide();
        emergency_panel_->show();
    } else {
        emergency_panel_->hide();
        status_label_->show();
        keypad_widget_->setVisible(!password_mode_);
        pin_dots_->setVisible(!password_mode_);
        password_input_->setVisible(password_mode_);
    }
}

void LockScreen::set_camera_mode(bool active)
{
    camera_active_ = active;
    if (active) {
        emergency_active_ = false;
        emergency_panel_->hide();
        status_label_->hide();
        keypad_widget_->hide();
        pin_dots_->hide();
        password_input_->hide();
        camera_panel_->set_locked_mode(true);
        camera_panel_->show();
    } else {
        camera_panel_->hide();
        status_label_->show();
        keypad_widget_->setVisible(!password_mode_);
        pin_dots_->setVisible(!password_mode_);
        password_input_->setVisible(password_mode_);
    }
}

void LockScreen::update_clock()
{
    const QDateTime now = QDateTime::currentDateTime();
    clock_label_->setText(
        QString::fromStdString(shell::text::format_time(now.time().hour(), now.time().minute())));
    const QDate d = now.date();
    date_label_->setText(QString::fromStdString(
        shell::text::format_date(d.dayOfWeek(), d.day(), d.month(), shell::i18n::is_turkish_locale())));
}

void LockScreen::set_status_message(const QString &text, bool is_error)
{
    status_label_->setText(text);
    status_label_->setStyleSheet(
        is_error ? QStringLiteral(
                       "QLabel { color: #DC2626; background: rgba(254,240,238,242);"
                       " border: 1px solid rgba(239,68,68,180); border-radius: 14px; padding: 5px 16px; }")
                 : QStringLiteral(
                       "QLabel { color: #0F172A; background: rgba(255,255,255,180);"
                       " border: 1px solid rgba(255,255,255,245); border-radius: 14px; padding: 5px 16px; }"));
}

bool LockScreen::event(QEvent *ev)
{
    if (ev->type() == QEvent::TouchBegin || ev->type() == QEvent::MouseButtonPress)
        notify_user_activity();
    return QWidget::event(ev);
}

void LockScreen::keyPressEvent(QKeyEvent *ev)
{
    notify_user_activity();
    if (emergency_active_) {
        if (ev->key() == Qt::Key_Escape)
            set_emergency_mode(false);
        return;
    }
    if (password_mode_) {
        QWidget::keyPressEvent(ev);
        return;
    }
    const int k = ev->key();
    if (k >= Qt::Key_0 && k <= Qt::Key_9)
        append_digit(QChar(u'0' + (k - Qt::Key_0)));
    else if (k == Qt::Key_Backspace)
        backspace();
    else if (k == Qt::Key_Return || k == Qt::Key_Enter)
        submit_pin();
    else
        QWidget::keyPressEvent(ev);
}

void LockScreen::resizeEvent(QResizeEvent *ev)
{
    QWidget::resizeEvent(ev);
    const int short_side = std::min(width(), height());
    const int by_short = short_side >= 900 ? 100 : (short_side >= 600 ? 84 : 70);
    const int by_height = std::max(54, (height() - 250) / 5);
    const int diameter = std::min(by_short, by_height);
    for (KeypadButton *btn : keypad_widget_->findChildren<KeypadButton *>())
        btn->set_diameter(diameter);
    if (auto *grid = qobject_cast<QGridLayout *>(keypad_widget_->layout())) {
        grid->setVerticalSpacing(diameter < 68 ? 8 : 10);
        grid->setHorizontalSpacing(diameter < 68 ? 8 : 12);
    }
    QFont clock_font = clock_label_->font();
    clock_font.setPixelSize(short_side >= 900 ? 96 : (height() < 700 ? 54 : 68));
    clock_label_->setFont(clock_font);
    if (auto *vbox = qobject_cast<QVBoxLayout *>(layout()))
        vbox->setContentsMargins(24, std::max(38, height() * 6 / 100), 24, std::max(16, height() * 3 / 100));
}

void LockScreen::closeEvent(QCloseEvent *ev)
{
    if (locked_) {
        ev->ignore();
        return;
    }
    QWidget::closeEvent(ev);
}

void LockScreen::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    shell::gfx::paint_daylight_wallpaper(painter, size(), true);
    painter.setRenderHint(QPainter::Antialiasing);

    const double w = width();
    const double h = height();
    const double cy = std::max(28.0, h * 0.052);
    const QRectF pill(w - 58.0, cy - 16.0, 34.0, 34.0);
    painter.setBrush(QColor(255, 255, 255, 212));
    painter.setPen(QPen(QColor(15, 23, 42, 18), 1.0));
    painter.drawRoundedRect(pill, 10.0, 10.0);
    shell::gfx::draw_glyph(painter, shell::layout::LOCK_GLYPH,
                           QRectF(pill.center().x() - 8.5, pill.center().y() - 8.5, 17.0, 17.0),
                           shell::theme::ACCENT, 2.0);
}

void LockScreen::log_ready_status()
{
    shell::log_line(QStringLiteral("PARDUSM-LOCK ready: layer-shell=%1 locked=%2 session=%3 power-key=%4 user=%5")
                        .arg(layer_shell_ ? QStringLiteral("yes") : QStringLiteral("no"),
                             locked_ ? QStringLiteral("yes") : QStringLiteral("no"),
                             logind_session_path_.isEmpty() ? QStringLiteral("-") : logind_session_path_)
                        .arg(power_key_->device_count())
                        .arg(QString::fromStdString(shell::auth::current_username())));
}
