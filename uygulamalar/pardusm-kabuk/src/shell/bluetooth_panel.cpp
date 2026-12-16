#include "shell/bluetooth_panel.h"

#include "common/theme.h"
#include "platform/bluetooth_manager.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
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

const char *ROW_STYLE = "QFrame#btRow { background: rgba(16,38,41,235); border: 1px solid rgba(77,166,178,70);"
                        " border-radius: 16px; }";

}  // namespace

BluetoothPanel::BluetoothPanel(BluetoothManager *manager, QWidget *parent) : QWidget(parent), manager_(manager)
{
    setAccessibleName(tr("Bluetooth settings"));
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(12);

    auto *top = new QHBoxLayout;
    auto *back_btn = new QPushButton(tr("‹ Back"), this);
    back_btn->setAccessibleName(tr("Back to quick settings"));
    back_btn->setMinimumHeight(40);
    back_btn->setStyleSheet(shell::theme::secondary_button_style(14));
    connect(back_btn, &QPushButton::clicked, this, &BluetoothPanel::back_requested);
    auto *title = new QLabel(tr("Bluetooth"), this);
    title->setStyleSheet(QStringLiteral("color: #EDF5F7; font-size: 20px; font-weight: 600;"));
    power_btn_ = new QPushButton(this);
    power_btn_->setMinimumHeight(40);
    power_btn_->setMinimumWidth(86);
    connect(power_btn_, &QPushButton::clicked, this, [this] { manager_->set_powered(!manager_->powered()); });
    top->addWidget(back_btn);
    top->addWidget(title, 1);
    top->addWidget(power_btn_);
    root->addLayout(top);

    status_lbl_ = new QLabel(this);
    status_lbl_->setWordWrap(true);
    status_lbl_->setStyleSheet(QStringLiteral("color: #C3EAF1; font-size: 13px;"));
    root->addWidget(status_lbl_);

    prompt_ = new QFrame(this);
    prompt_->setObjectName(QStringLiteral("btPrompt"));
    prompt_->setStyleSheet(QStringLiteral(
        "QFrame#btPrompt { background: rgba(77,166,178,60); border: 1px solid rgba(77,166,178,200);"
        " border-radius: 18px; }"));
    auto *prompt_layout = new QVBoxLayout(prompt_);
    prompt_layout->setContentsMargins(16, 12, 16, 12);
    prompt_title_ = new QLabel(prompt_);
    prompt_title_->setWordWrap(true);
    prompt_title_->setStyleSheet(QStringLiteral("color: #EDF5F7; font-size: 14px; border: none;"));
    prompt_code_ = new QLabel(prompt_);
    prompt_code_->setAlignment(Qt::AlignHCenter);
    prompt_code_->setStyleSheet(QStringLiteral(
        "color: #EDF5F7; font-size: 30px; font-weight: 600; letter-spacing: 4px; border: none;"));
    auto *prompt_btns = new QHBoxLayout;
    prompt_reject_ = new QPushButton(tr("Cancel"), prompt_);
    prompt_reject_->setAccessibleName(tr("Reject pairing"));
    prompt_reject_->setMinimumHeight(44);
    prompt_reject_->setStyleSheet(shell::theme::secondary_button_style(14));
    prompt_accept_ = new QPushButton(tr("Pair"), prompt_);
    prompt_accept_->setAccessibleName(tr("Accept pairing"));
    prompt_accept_->setMinimumHeight(44);
    prompt_accept_->setStyleSheet(shell::theme::primary_button_style(14));
    connect(prompt_reject_, &QPushButton::clicked, this, [this] { manager_->answer_pairing(false); hide_prompt(); });
    connect(prompt_accept_, &QPushButton::clicked, this, [this] { manager_->answer_pairing(true); hide_prompt(); });
    prompt_btns->addWidget(prompt_reject_);
    prompt_btns->addWidget(prompt_accept_);
    prompt_layout->addWidget(prompt_title_);
    prompt_layout->addWidget(prompt_code_);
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
        "QScrollArea { background: transparent; } QScrollArea > QWidget > QWidget { background: transparent; }"
        " QScrollBar:vertical { width: 4px; background: transparent; margin: 0; }"
        " QScrollBar::handle:vertical { background: rgba(143,200,208,110); border-radius: 2px; min-height: 24px; }"
        " QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }"
        " QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: transparent; }"));
    list_container_ = new QWidget(scroll);
    list_container_->setAutoFillBackground(false);
    list_layout_ = new QVBoxLayout(list_container_);
    list_layout_->setContentsMargins(0, 0, 0, 0);
    list_layout_->setSpacing(8);
    scroll->setWidget(list_container_);
    root->addWidget(scroll, 1);

    scan_btn_ = new QPushButton(this);
    scan_btn_->setMinimumHeight(48);
    scan_btn_->setStyleSheet(shell::theme::primary_button_style(15));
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
    lbl->setStyleSheet(QStringLiteral("color: #8FC8D0; font-size: 13px; font-weight: 600; padding-top: 6px;"));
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
    const bool busy = manager_->busy(path);
    const bool locked = manager_->locked();

    auto *layout = new QHBoxLayout(row);
    layout->setContentsMargins(14, 8, 10, 8);
    layout->setSpacing(8);
    auto *text_col = new QVBoxLayout;
    text_col->setSpacing(2);
    auto *name_lbl = new QLabel(name, row);
    name_lbl->setStyleSheet(QStringLiteral("color: #EDF5F7; font-size: 15px; font-weight: 600; border: none;"));
    name_lbl->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);  // long names must not push buttons out
    QStringList details{kind_label(shell::bt::kind_from_icon(d->icon))};
    if (busy)
        details << (d->paired ? tr("Working…") : tr("Pairing…"));
    else if (d->connected)
        details << tr("Connected");
    else if (d->paired)
        details << tr("Paired");
    if (d->battery >= 0)
        details << tr("Battery %1%").arg(d->battery);
    auto *detail_lbl = new QLabel(details.join(QStringLiteral(" · ")), row);
    detail_lbl->setStyleSheet(QStringLiteral("color: #C3EAF1; font-size: 12px; border: none;"));
    detail_lbl->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    text_col->addWidget(name_lbl);
    text_col->addWidget(detail_lbl);
    layout->addLayout(text_col, 1);

    auto add_btn = [&](const QString &label, const QString &accessible, const QString &style, const auto &slot) {
        auto *btn = new QPushButton(label, row);
        btn->setAccessibleName(accessible);
        btn->setMinimumHeight(38);
        btn->setStyleSheet(style);
        btn->setEnabled(!busy && !locked);
        connect(btn, &QPushButton::clicked, this, slot);
        layout->addWidget(btn);
    };

    if (!d->paired) {
        add_btn(tr("Pair"), tr("Pair with %1").arg(name), shell::theme::action_button_style(13),
                [this, path] { last_error_.clear(); manager_->pair(path); });
        return row;
    }
    if (d->connected)
        add_btn(tr("Disconnect"), tr("Disconnect %1").arg(name), shell::theme::action_button_style(13),
                [this, path] { manager_->disconnect_device(path); });
    else
        add_btn(tr("Connect"), tr("Connect %1").arg(name), shell::theme::action_button_style(13),
                [this, path] { last_error_.clear(); manager_->connect_device(path); });
    add_btn(QStringLiteral("×"), tr("Forget %1").arg(name), shell::theme::round_close_style(14),
            [this, path] { manager_->forget(path); });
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
        empty->setStyleSheet(QStringLiteral("color: rgba(195,234,241,140); font-size: 13px; padding: 8px 4px;"));
        list_layout_->addWidget(empty);
    }
    for (const auto &d : available)
        list_layout_->addWidget(make_row(QString::fromStdString(d.path)));
    list_layout_->addStretch(1);
}

void BluetoothPanel::show_prompt(const QString &title, const QString &code, bool needs_answer)
{
    prompt_title_->setText(title);
    prompt_code_->setText(code);
    prompt_code_->setVisible(!code.isEmpty());
    prompt_accept_->setVisible(needs_answer);
    prompt_reject_->setText(needs_answer ? tr("Cancel") : tr("Close"));
    prompt_->show();
}

void BluetoothPanel::hide_prompt()
{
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
