#include "shell/bluetooth_panel.h"

#include "common/theme.h"
#include "platform/bluetooth_manager.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QIntValidator>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QSizePolicy>
#include <QVBoxLayout>

namespace {

QString kind_label(shell::bt::DeviceKind kind)
{
    switch (kind) {
    case shell::bt::DeviceKind::Audio: return BluetoothPanel::tr("Audio");
    case shell::bt::DeviceKind::Phone: return BluetoothPanel::tr("Phone");
    case shell::bt::DeviceKind::Computer: return BluetoothPanel::tr("Computer");
    case shell::bt::DeviceKind::Input: return BluetoothPanel::tr("Input device");
    case shell::bt::DeviceKind::Wearable: return BluetoothPanel::tr("Wearable");
    case shell::bt::DeviceKind::Other: break;
    }
    return BluetoothPanel::tr("Device");
}

QString error_text(const QString &dbus_error)
{
    const QString e = dbus_error.section(QLatin1Char('.'), -1);
    if (e == QLatin1String("AuthenticationFailed") || e == QLatin1String("AuthenticationRejected"))
        return BluetoothPanel::tr("Pairing was rejected");
    if (e == QLatin1String("AuthenticationCanceled") || e == QLatin1String("AuthenticationTimeout"))
        return BluetoothPanel::tr("Pairing was cancelled");
    if (e == QLatin1String("Blocked"))
        return BluetoothPanel::tr("Bluetooth is blocked (airplane mode)");
    if (e == QLatin1String("NoReply") || e == QLatin1String("Timeout"))
        return BluetoothPanel::tr("The device did not respond");
    if (e == QLatin1String("InProgress"))
        return BluetoothPanel::tr("Another operation is in progress");
    if (e == QLatin1String("NotReady"))
        return BluetoothPanel::tr("Bluetooth is not ready yet");
    return BluetoothPanel::tr("Could not reach the device");
}

const char *ROW_STYLE = "QFrame#btRow { background: #FFFFFF; border: 1px solid rgba(19,34,43,14);"
                        " border-radius: 18px; }";

}  // namespace

BluetoothPanel::BluetoothPanel(BluetoothManager *manager, QWidget *parent) : QWidget(parent), manager_(manager)
{
    setAccessibleName(tr("Bluetooth settings"));
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(10);

    auto *nav = new QHBoxLayout;
    auto *back_btn = new QPushButton(tr("‹ Back"), this);
    back_btn->setAccessibleName(tr("Back to quick settings"));
    back_btn->setCursor(Qt::PointingHandCursor);
    back_btn->setStyleSheet(QStringLiteral(
        "QPushButton { color: #007AFF; background: transparent; border: none;"
        " padding: 4px 2px; font-size: 14px; font-weight: 600; }"));
    connect(back_btn, &QPushButton::clicked, this, &BluetoothPanel::back_requested);
    nav->addWidget(back_btn);
    nav->addStretch(1);
    root->addLayout(nav);

    auto *top = new QHBoxLayout;
    auto *title = new QLabel(tr("Bluetooth"), this);
    title->setStyleSheet(QStringLiteral("color: #0F172A; font-size: 26px; font-weight: 700;"));
    power_btn_ = new QPushButton(this);
    power_btn_->setMinimumHeight(36);
    power_btn_->setMinimumWidth(82);
    connect(power_btn_, &QPushButton::clicked, this, [this] { manager_->set_powered(!manager_->powered()); });
    top->addWidget(title, 1);
    top->addWidget(power_btn_);
    root->addLayout(top);

    auto *status_card = new QFrame(this);
    status_card->setObjectName(QStringLiteral("btStatusCard"));
    status_card->setStyleSheet(QStringLiteral(
        "QFrame#btStatusCard { background: #FFFFFF; border: 1px solid rgba(19,34,43,12);"
        " border-radius: 18px; }"));
    auto *status_box = new QVBoxLayout(status_card);
    status_box->setContentsMargins(14, 12, 14, 12);
    status_lbl_ = new QLabel(status_card);
    status_lbl_->setWordWrap(true);
    status_lbl_->setStyleSheet(QStringLiteral("color: #475569; font-size: 13px; border: none;"));
    status_box->addWidget(status_lbl_);
    root->addWidget(status_card);

    prompt_ = new QFrame(this);
    prompt_->setObjectName(QStringLiteral("btPrompt"));
    prompt_->setStyleSheet(QStringLiteral(
        "QFrame#btPrompt { background: #FFFFFF; border: 1.5px solid #007AFF; border-radius: 20px; }"));
    auto *prompt_layout = new QVBoxLayout(prompt_);
    prompt_layout->setContentsMargins(16, 12, 16, 12);
    prompt_layout->setSpacing(8);
    prompt_title_ = new QLabel(prompt_);
    prompt_title_->setWordWrap(true);
    prompt_title_->setStyleSheet(QStringLiteral("color: #0F172A; font-size: 14px; font-weight: 500; border: none;"));
    prompt_code_ = new QLabel(prompt_);
    prompt_code_->setAlignment(Qt::AlignHCenter);
    prompt_code_->setStyleSheet(QStringLiteral(
        "color: #007AFF; font-size: 30px; font-weight: 700; letter-spacing: 4px; border: none;"));

    prompt_pin_edit_ = new QLineEdit(prompt_);
    prompt_pin_edit_->setAccessibleName(tr("Bluetooth PIN or passkey"));
    prompt_pin_edit_->setPlaceholderText(tr("Enter PIN (e.g. 0000)"));
    prompt_pin_edit_->setMinimumHeight(40);
    prompt_pin_edit_->setStyleSheet(shell::theme::search_field_style());
    prompt_pin_edit_->hide();

    auto *prompt_btns = new QHBoxLayout;
    prompt_reject_ = new QPushButton(tr("Cancel"), prompt_);
    prompt_reject_->setAccessibleName(tr("Reject pairing"));
    prompt_reject_->setMinimumHeight(42);
    prompt_reject_->setStyleSheet(shell::theme::secondary_button_style(14));
    prompt_accept_ = new QPushButton(tr("Pair"), prompt_);
    prompt_accept_->setAccessibleName(tr("Accept pairing"));
    prompt_accept_->setMinimumHeight(42);
    prompt_accept_->setStyleSheet(shell::theme::primary_button_style(14));
    connect(prompt_reject_, &QPushButton::clicked, this, [this] {
        manager_->answer_pairing(false);
        hide_prompt();
    });
    connect(prompt_accept_, &QPushButton::clicked, this, [this] {
        if (pin_mode_)
            manager_->answer_pin(prompt_pin_edit_->text());
        else
            manager_->answer_pairing(true);
        hide_prompt();
    });
    prompt_btns->addWidget(prompt_reject_);
    prompt_btns->addWidget(prompt_accept_);
    prompt_layout->addWidget(prompt_title_);
    prompt_layout->addWidget(prompt_code_);
    prompt_layout->addWidget(prompt_pin_edit_);
    prompt_layout->addLayout(prompt_btns);
    prompt_->hide();
    root->addWidget(prompt_);

    auto *scroll = new QScrollArea(this);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setAutoFillBackground(false);
    scroll->viewport()->setAutoFillBackground(false);
    scroll->setStyleSheet(QStringLiteral(
        "QScrollArea { background: transparent; } QScrollArea > QWidget > QWidget { background: transparent; }"));
    list_container_ = new QWidget(scroll);
    list_container_->setAutoFillBackground(false);
    list_layout_ = new QVBoxLayout(list_container_);
    list_layout_->setContentsMargins(0, 0, 0, 0);
    list_layout_->setSpacing(8);
    scroll->setWidget(list_container_);
    root->addWidget(scroll, 1);

    scan_btn_ = new QPushButton(this);
    scan_btn_->setMinimumHeight(46);
    scan_btn_->setStyleSheet(shell::theme::primary_button_style(14));
    connect(scan_btn_, &QPushButton::clicked, this, [this] {
        if (manager_->discovering())
            manager_->stop_discovery();
        else
            manager_->start_discovery();
    });
    root->addWidget(scan_btn_);

    connect(manager_, &BluetoothManager::adapter_changed, this, &BluetoothPanel::refresh);
    connect(manager_, &BluetoothManager::devices_changed, this, &BluetoothPanel::rebuild_devices);
    connect(manager_, &BluetoothManager::operation_failed, this, [this](const QString &name, const QString &error) {
        if (name.isEmpty())
            last_error_ = tr("Bluetooth could not complete the request (%1)").arg(error.section(QLatin1Char('.'), -1));
        else
            last_error_ = tr("%1: %2").arg(name, error_text(error));
        hide_prompt();
        refresh();
    });
    connect(manager_, &BluetoothManager::pairing_request, this, [this](const QString &name, int passkey) {
        if (passkey >= 0)
            show_prompt(tr("Pair with %1? Check that the same code is shown on both devices.").arg(name),
                        QStringLiteral("%1").arg(passkey, 6, 10, QLatin1Char('0')), true);
        else
            show_prompt(tr("%1 wants to pair with this phone.").arg(name), QString(), true);
        Q_EMIT attention_requested();
    });
    connect(manager_, &BluetoothManager::pairing_pin_request, this, [this](const QString &name, bool numeric_passkey) {
        const QString title_msg = numeric_passkey
                                      ? tr("Enter 6-digit passkey for %1.").arg(name)
                                      : tr("Enter PIN shown on %1.").arg(name);
        show_prompt(title_msg, QString(), true, true, numeric_passkey);
        Q_EMIT attention_requested();
    });
    connect(manager_, &BluetoothManager::pairing_display, this, [this](const QString &name, const QString &code) {
        show_prompt(tr("Type this code on %1, then press Enter.").arg(name), code, false);
    });
    connect(manager_, &BluetoothManager::pairing_finished, this, &BluetoothPanel::hide_prompt);

    refresh();
}

QString BluetoothPanel::status_text() const
{
    return status_lbl_->text();
}

bool BluetoothPanel::prompt_visible() const
{
    return !prompt_->isHidden();
}

void BluetoothPanel::refresh()
{
    const bool adapter = manager_->has_adapter();
    const bool on = manager_->powered();
    power_btn_->setEnabled(adapter && !manager_->locked());
    power_btn_->setText(on ? tr("On") : tr("Off"));
    power_btn_->setAccessibleName(on ? tr("Turn Bluetooth off") : tr("Turn Bluetooth on"));
    power_btn_->setStyleSheet(shell::theme::quick_tile_style(on));

    scan_btn_->setVisible(adapter && on);
    scan_btn_->setEnabled(!manager_->locked());
    scan_btn_->setText(manager_->discovering() ? tr("Stop searching") : tr("Search for devices"));
    scan_btn_->setAccessibleName(scan_btn_->text());

    QString status;
    if (!adapter)
        status = tr("No Bluetooth adapter found. The service may be stopped or the firmware missing.");
    else if (!on)
        status = tr("Bluetooth is off.");
    else if (manager_->discovering())
        status = tr("Searching for nearby devices…");
    else
        status = tr("Visible devices appear below. Tap Search to find new ones.");
    if (!last_error_.isEmpty())
        status = last_error_ + QStringLiteral("\n") + status;
    status_lbl_->setText(status);
    rebuild_devices();
}

QLabel *BluetoothPanel::make_section(const QString &text)
{
    auto *lbl = new QLabel(text, list_container_);
    lbl->setStyleSheet(QStringLiteral("color: #64748B; font-size: 12px; font-weight: 600; padding: 6px 4px 2px 4px;"));
    return lbl;
}

QWidget *BluetoothPanel::make_row(const QString &path)
{
    const shell::bt::Device *d = manager_->devices().find(path.toStdString());
    auto *row = new QFrame(list_container_);
    row->setObjectName(QStringLiteral("btRow"));
    row->setStyleSheet(QString::fromLatin1(ROW_STYLE));
    if (!d)
        return row;

    const QString name = QString::fromStdString(shell::bt::display_name(*d));
    const QString mac = QString::fromStdString(d->address);
    const bool busy = manager_->busy(path);
    const bool locked = manager_->locked();
    const auto kind = shell::bt::kind_from_icon(d->icon);

    auto *outer = new QVBoxLayout(row);
    outer->setContentsMargins(14, 10, 12, 10);
    outer->setSpacing(6);

    auto *layout = new QHBoxLayout;
    layout->setSpacing(8);
    auto *text_col = new QVBoxLayout;
    text_col->setSpacing(2);
    auto *name_lbl = new QLabel(name, row);
    name_lbl->setStyleSheet(QStringLiteral("color: #0F172A; font-size: 14.5px; font-weight: 600; border: none;"));
    name_lbl->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);

    QStringList details{kind_label(kind)};
    if (d->low_energy)
        details << QStringLiteral("BLE");
    if (busy)
        details << (d->paired ? tr("Working…") : tr("Pairing…"));
    else if (d->connected)
        details << tr("Connected");
    else if (d->paired)
        details << tr("Paired");
    if (d->battery >= 0) {
        details << (shell::bt::is_low_battery(*d) ? tr("Low battery %1%").arg(d->battery)
                                                 : tr("Battery %1%").arg(d->battery));
    }
    auto *detail_lbl = new QLabel(details.join(QStringLiteral(" · ")), row);
    detail_lbl->setStyleSheet(shell::bt::is_low_battery(*d)
                                  ? QStringLiteral("color: #CE3F34; font-size: 12px; font-weight: 600; border: none;")
                                  : QStringLiteral("color: #64748B; font-size: 12px; border: none;"));
    detail_lbl->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    text_col->addWidget(name_lbl);
    text_col->addWidget(detail_lbl);
    layout->addLayout(text_col, 1);

    auto add_btn = [&](QHBoxLayout *target, const QString &label, const QString &accessible, const QString &style,
                       const auto &slot) {
        auto *btn = new QPushButton(label, row);
        btn->setAccessibleName(accessible);
        btn->setMinimumHeight(34);
        btn->setStyleSheet(style);
        btn->setEnabled(!busy && !locked);
        connect(btn, &QPushButton::clicked, this, slot);
        target->addWidget(btn);
    };

    if (!d->paired) {
        add_btn(layout, tr("Pair"), tr("Pair with %1").arg(name), shell::theme::action_button_style(12),
                [this, path] { last_error_.clear(); manager_->pair(path); });
        outer->addLayout(layout);
        return row;
    }
    if (d->connected)
        add_btn(layout, tr("Disconnect"), tr("Disconnect %1").arg(name), shell::theme::action_button_style(12),
                [this, path] { manager_->disconnect_device(path); });
    else
        add_btn(layout, tr("Connect"), tr("Connect %1").arg(name), shell::theme::action_button_style(12),
                [this, path] { last_error_.clear(); manager_->connect_device(path); });
    add_btn(layout, QStringLiteral("×"), tr("Forget %1").arg(name), shell::theme::round_close_style(14),
            [this, path] { manager_->forget(path); });
    outer->addLayout(layout);

    if (d->connected && (kind == shell::bt::DeviceKind::Audio || kind == shell::bt::DeviceKind::Phone
                         || kind == shell::bt::DeviceKind::Computer)) {
        auto *extras = new QHBoxLayout;
        extras->setSpacing(6);
        if (kind == shell::bt::DeviceKind::Audio) {
            add_btn(extras, tr("Hi-Fi Audio"), tr("Switch %1 to A2DP").arg(name),
                    shell::theme::secondary_button_style(11),
                    [this, mac] { manager_->set_audio_profile(mac, false); });
            add_btn(extras, tr("Calls (HFP)"), tr("Switch %1 to handsfree calls").arg(name),
                    shell::theme::secondary_button_style(11),
                    [this, mac] { manager_->set_audio_profile(mac, true); });
        }
        if (kind == shell::bt::DeviceKind::Phone || kind == shell::bt::DeviceKind::Computer) {
            add_btn(extras, tr("Send file"), tr("Send file to %1 over OBEX").arg(name),
                    shell::theme::action_button_style(11),
                    [this, mac] { manager_->send_file_obex(mac); });
        }
        extras->addStretch(1);
        outer->addLayout(extras);
    }
    return row;
}

void BluetoothPanel::rebuild_devices()
{
    shell::theme::clear_layout(list_layout_);
    if (!manager_->has_adapter() || !manager_->powered()) {
        list_layout_->addStretch(1);
        return;
    }
    const auto paired = manager_->devices().paired();
    const auto available = manager_->devices().available();
    if (!paired.empty()) {
        list_layout_->addWidget(make_section(tr("Paired devices")));
        for (const auto &d : paired)
            list_layout_->addWidget(make_row(QString::fromStdString(d.path)));
    }
    list_layout_->addWidget(make_section(tr("Available devices")));
    if (available.empty()) {
        auto *empty = new QLabel(manager_->discovering() ? tr("Looking…") : tr("No new devices found"),
                                 list_container_);
        empty->setStyleSheet(QStringLiteral("color: #64748B; font-size: 13px; padding: 8px 4px;"));
        list_layout_->addWidget(empty);
    }
    for (const auto &d : available)
        list_layout_->addWidget(make_row(QString::fromStdString(d.path)));
    list_layout_->addStretch(1);
}

void BluetoothPanel::show_prompt(const QString &title, const QString &code, bool needs_answer, bool pin_entry,
                                 bool numeric_only)
{
    pin_mode_ = pin_entry;
    prompt_title_->setText(title);
    prompt_code_->setText(code);
    prompt_code_->setVisible(!code.isEmpty());
    prompt_pin_edit_->clear();
    prompt_pin_edit_->setValidator(numeric_only ? new QIntValidator(0, 999999, prompt_pin_edit_) : nullptr);
    prompt_pin_edit_->setPlaceholderText(numeric_only ? tr("6-digit passkey") : tr("Enter PIN (e.g. 0000)"));
    prompt_pin_edit_->setVisible(pin_entry);
    prompt_accept_->setVisible(needs_answer);
    prompt_accept_->setText(pin_entry ? tr("Confirm") : tr("Pair"));
    prompt_reject_->setText(needs_answer ? tr("Cancel") : tr("Close"));
    prompt_->show();
    if (pin_entry)
        prompt_pin_edit_->setFocus();
}

void BluetoothPanel::hide_prompt()
{
    pin_mode_ = false;
    prompt_pin_edit_->hide();
    prompt_->hide();
}

void BluetoothPanel::showEvent(QShowEvent *ev)
{
    last_error_.clear();
    refresh();
    if (manager_->powered() && !manager_->locked())
        manager_->start_discovery();
    QWidget::showEvent(ev);
}

void BluetoothPanel::hideEvent(QHideEvent *ev)
{
    manager_->stop_discovery();
    QWidget::hideEvent(ev);
}
