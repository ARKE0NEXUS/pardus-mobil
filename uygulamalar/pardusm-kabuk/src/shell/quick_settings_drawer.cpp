#include "shell/quick_settings_drawer.h"

#include "common/theme.h"
#include "platform/bluetooth_manager.h"
#include "platform/system_controls.h"
#include "shell/bluetooth_panel.h"

#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSlider>
#include <QStackedWidget>
#include <QVBoxLayout>

QuickSettingsDrawer::QuickSettingsDrawer(QWidget *parent)
    : QWidget(parent), controls_(new SystemControls(this)), bt_(new BluetoothManager(this))
{
    setWindowTitle(tr("Pardus Mobile quick settings and notifications"));
    setAccessibleName(tr("Quick settings and notification drawer"));
    setAttribute(Qt::WA_TranslucentBackground);
    resize(390, 720);

    auto *outer = new QHBoxLayout(this);
    outer->setContentsMargins(16, 40, 16, 28);
    outer->addStretch(1);

    stack_ = new QStackedWidget(this);
    stack_->setMaximumWidth(560);
    stack_->setMinimumWidth(320);
    auto *column = new QWidget(stack_);
    main_page_ = column;
    auto *root = new QVBoxLayout(column);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(14);
    stack_->addWidget(column);
    bt_panel_ = new BluetoothPanel(bt_, stack_);
    stack_->addWidget(bt_panel_);
    stack_->setCurrentWidget(main_page_);
    outer->addWidget(stack_, 10);
    outer->addStretch(1);

    auto *top_row = new QHBoxLayout;
    auto *header = new QLabel(tr("Quick Settings"), column);
    header->setStyleSheet(QStringLiteral("color: #EDF5F7; font-size: 20px; font-weight: 600;"));
    auto *close_btn = new QPushButton(tr("Close"), column);
    close_btn->setAccessibleName(tr("Close drawer"));
    close_btn->setMinimumHeight(40);
    close_btn->setStyleSheet(shell::theme::secondary_button_style(14));
    connect(close_btn, &QPushButton::clicked, this, &QuickSettingsDrawer::close_requested);
    top_row->addWidget(header, 1);
    top_row->addWidget(close_btn);
    root->addLayout(top_row);

    auto *tile_grid = new QGridLayout;
    tile_grid->setSpacing(10);
    wifi_btn_ = create_tile(tr("Wi-Fi"), tr("Toggle Wi-Fi"), column);
    bt_btn_ = create_tile(tr("Bluetooth"), tr("Toggle Bluetooth"), column);
    airplane_btn_ = create_tile(tr("Airplane mode"), tr("Toggle airplane mode"), column);
    dnd_btn_ = create_tile(tr("Do not disturb"), tr("Toggle do not disturb mode"), column);
    theme_btn_ = create_tile(tr("Dark theme"), tr("Toggle dark theme"), column);
    torch_btn_ = create_tile(tr("Flashlight"), tr("Toggle flashlight"), column);

    tile_grid->addWidget(wifi_btn_, 0, 0);
    tile_grid->addWidget(bt_btn_, 0, 1);
    tile_grid->addWidget(airplane_btn_, 0, 2);
    tile_grid->addWidget(dnd_btn_, 1, 0);
    tile_grid->addWidget(theme_btn_, 1, 1);
    tile_grid->addWidget(torch_btn_, 1, 2);
    root->addLayout(tile_grid);

    bt_more_btn_ = new QPushButton(tr("Bluetooth devices ›"), column);
    bt_more_btn_->setAccessibleName(tr("Open Bluetooth devices"));
    bt_more_btn_->setMinimumHeight(40);
    bt_more_btn_->setStyleSheet(shell::theme::secondary_button_style(14));
    connect(bt_more_btn_, &QPushButton::clicked, this, &QuickSettingsDrawer::show_bluetooth_page);
    root->addWidget(bt_more_btn_);

    connect(bt_panel_, &BluetoothPanel::back_requested, this, &QuickSettingsDrawer::show_main_page);
    connect(bt_panel_, &BluetoothPanel::attention_requested, this, [this] {
        show_bluetooth_page();
        Q_EMIT attention_requested();
    });
    connect(bt_, &BluetoothManager::adapter_changed, this, &QuickSettingsDrawer::update_bluetooth_tile);
    connect(bt_, &BluetoothManager::devices_changed, this, &QuickSettingsDrawer::update_bluetooth_tile);
    bt_->enable_agent();

    connect(wifi_btn_, &QPushButton::clicked, this, &QuickSettingsDrawer::toggle_wifi);
    connect(bt_btn_, &QPushButton::clicked, this, &QuickSettingsDrawer::toggle_bluetooth);
    connect(airplane_btn_, &QPushButton::clicked, this, &QuickSettingsDrawer::toggle_airplane);
    connect(dnd_btn_, &QPushButton::clicked, this, [this] {
        dnd_on_ = !dnd_on_;
        style_tile(dnd_btn_, dnd_on_);
        Q_EMIT dnd_toggled(dnd_on_);
    });
    connect(theme_btn_, &QPushButton::clicked, this, &QuickSettingsDrawer::toggle_theme);
    connect(torch_btn_, &QPushButton::clicked, this, &QuickSettingsDrawer::toggle_flashlight);

    if (!controls_->has_flashlight())
        torch_btn_->setEnabled(false);

    if (controls_->has_brightness()) {
        auto *bright_row = new QHBoxLayout;
        auto *bright_lbl = new QLabel(tr("Brightness"), column);
        bright_lbl->setFixedWidth(74);
        bright_lbl->setStyleSheet(QStringLiteral("color: #C3EAF1; font-size: 13px;"));
        brightness_slider_ = new QSlider(Qt::Horizontal, column);
        brightness_slider_->setRange(5, 100);
        brightness_slider_->setAccessibleName(tr("Screen brightness"));
        brightness_slider_->setStyleSheet(shell::theme::slider_style());
        brightness_slider_->setValue(controls_->current_brightness_percent());
        connect(brightness_slider_, &QSlider::valueChanged, controls_, &SystemControls::set_brightness);
        bright_row->addWidget(bright_lbl);
        bright_row->addWidget(brightness_slider_, 1);
        root->addLayout(bright_row);
    }

    auto *vol_row = new QHBoxLayout;
    auto *vol_lbl = new QLabel(tr("Volume"), column);
    vol_lbl->setFixedWidth(74);
    vol_lbl->setStyleSheet(QStringLiteral("color: #C3EAF1; font-size: 13px;"));
    volume_slider_ = new QSlider(Qt::Horizontal, column);
    volume_slider_->setRange(0, 100);
    volume_slider_->setValue(70);
    volume_slider_->setAccessibleName(tr("Audio volume"));
    volume_slider_->setStyleSheet(shell::theme::slider_style());
    connect(volume_slider_, &QSlider::sliderReleased, this, [this] { controls_->set_volume(volume_slider_->value()); });
    vol_row->addWidget(vol_lbl);
    vol_row->addWidget(volume_slider_, 1);
    root->addLayout(vol_row);

    connect(controls_, &SystemControls::wifi_state_changed, this, [this](bool enabled) {
        wifi_on_ = enabled;
        style_tile(wifi_btn_, wifi_on_);
    });
    connect(controls_, &SystemControls::volume_state_changed, this, [this](int percent, bool /*muted*/) {
        if (!volume_slider_->isSliderDown()) {
            const QSignalBlocker blocker(volume_slider_);
            volume_slider_->setValue(percent);
        }
    });

    auto *notif_row = new QHBoxLayout;
    notifications_header_ = new QLabel(tr("Notifications"), column);
    notifications_header_->setStyleSheet(QStringLiteral("color: #EDF5F7; font-size: 16px; font-weight: 600;"));
    clear_all_btn_ = new QPushButton(tr("Clear all"), column);
    clear_all_btn_->setAccessibleName(tr("Clear all notifications"));
    clear_all_btn_->setMinimumHeight(36);
    clear_all_btn_->setStyleSheet(QStringLiteral(
        "QPushButton { color: #8FC8D0; background: transparent; border: 1px solid rgba(143,200,208,90);"
        " border-radius: 12px; padding: 4px 12px; font-size: 13px; }"));
    connect(clear_all_btn_, &QPushButton::clicked, this, &QuickSettingsDrawer::clear_all_requested);
    notif_row->addWidget(notifications_header_, 1);
    notif_row->addWidget(clear_all_btn_);
    root->addLayout(notif_row);

    scroll_area_ = new QScrollArea(column);
    scroll_area_->setFrameShape(QFrame::NoFrame);
    scroll_area_->setWidgetResizable(true);
    scroll_area_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll_area_->setAutoFillBackground(false);
    scroll_area_->viewport()->setAutoFillBackground(false);
    scroll_area_->setStyleSheet(QStringLiteral("QScrollArea { background: transparent; } QScrollArea > QWidget > QWidget { background: transparent; }"));

    list_container_ = new QWidget(scroll_area_);
    list_container_->setAutoFillBackground(false);
    list_layout_ = new QVBoxLayout(list_container_);
    list_layout_->setContentsMargins(0, 0, 0, 0);
    list_layout_->setSpacing(10);
    scroll_area_->setWidget(list_container_);
    root->addWidget(scroll_area_, 1);

    style_tile(wifi_btn_, wifi_on_);
    update_bluetooth_tile();
    style_tile(airplane_btn_, airplane_on_);
    style_tile(dnd_btn_, dnd_on_);
    style_tile(theme_btn_, dark_theme_);
    style_tile(torch_btn_, torch_on_);
}

QPushButton *QuickSettingsDrawer::create_tile(const QString &label, const QString &accessible_name, QWidget *parent)
{
    auto *btn = new QPushButton(label, parent);
    btn->setAccessibleName(accessible_name);
    btn->setMinimumHeight(54);
    return btn;
}

void QuickSettingsDrawer::style_tile(QPushButton *btn, bool active)
{
    if (btn)
        btn->setStyleSheet(shell::theme::quick_tile_style(active));
}

void QuickSettingsDrawer::set_locked(bool locked)
{
    locked_ = locked;
    const bool unlocked = !locked_;
    bt_->set_locked(locked_);
    if (locked_)
        show_main_page();
    wifi_btn_->setEnabled(unlocked);
    bt_btn_->setEnabled(unlocked);
    bt_more_btn_->setEnabled(unlocked);
    bt_more_btn_->setAccessibleName(unlocked ? tr("Open Bluetooth devices") : tr("Bluetooth devices (unlock first)"));
    airplane_btn_->setEnabled(unlocked);
    wifi_btn_->setAccessibleName(unlocked ? tr("Toggle Wi-Fi") : tr("Wi-Fi (unlock first)"));
    bt_btn_->setAccessibleName(unlocked ? tr("Toggle Bluetooth") : tr("Bluetooth (unlock first)"));
    airplane_btn_->setAccessibleName(unlocked ? tr("Toggle airplane mode") : tr("Airplane mode (unlock first)"));
}

bool QuickSettingsDrawer::sensitive_controls_enabled() const
{
    return wifi_btn_->isEnabled() && bt_btn_->isEnabled() && bt_more_btn_->isEnabled()
           && airplane_btn_->isEnabled();
}

void QuickSettingsDrawer::show_bluetooth_page()
{
    if (locked_)
        return;
    stack_->setCurrentWidget(bt_panel_);
}

void QuickSettingsDrawer::show_main_page()
{
    stack_->setCurrentWidget(main_page_);
}

bool QuickSettingsDrawer::bluetooth_page_visible() const
{
    return stack_->currentWidget() == bt_panel_;
}

void QuickSettingsDrawer::update_bluetooth_tile()
{
    const bool on = bt_->powered();
    QString label = tr("Bluetooth");
    if (!bt_->has_adapter()) {
        label = tr("Bluetooth\nunavailable");
    } else if (on) {
        for (const auto &d : bt_->devices().paired()) {
            if (d.connected) {
                QString name = QString::fromStdString(shell::bt::display_name(d));
                if (name.size() > 12)
                    name = name.left(11) + QStringLiteral("…");
                label += QStringLiteral("\n") + name;
                break;
            }
        }
    }
    bt_btn_->setText(label);
    style_tile(bt_btn_, on);
}

void QuickSettingsDrawer::refresh_system_states()
{
    controls_->refresh_states();
    if (brightness_slider_ && !brightness_slider_->isSliderDown()) {
        const QSignalBlocker blocker(brightness_slider_);
        brightness_slider_->setValue(controls_->current_brightness_percent());
    }
}

void QuickSettingsDrawer::toggle_wifi()
{
    if (locked_)
        return;
    wifi_on_ = !wifi_on_;
    style_tile(wifi_btn_, wifi_on_);
    controls_->set_wifi(wifi_on_);
}

void QuickSettingsDrawer::toggle_bluetooth()
{
    if (locked_)
        return;
    if (!bt_->has_adapter()) {
        show_bluetooth_page();  // explains why there is nothing to switch on
        return;
    }
    bt_->set_powered(!bt_->powered());  // tile follows the adapter's real state
}

void QuickSettingsDrawer::toggle_airplane()
{
    if (locked_)
        return;
    airplane_on_ = !airplane_on_;
    style_tile(airplane_btn_, airplane_on_);
    controls_->set_airplane_mode(airplane_on_);
    if (airplane_on_)
        bt_->set_powered(false);  // nmcli radio covers Wi-Fi/WWAN only
}

void QuickSettingsDrawer::toggle_theme()
{
    dark_theme_ = !dark_theme_;
    style_tile(theme_btn_, dark_theme_);
    controls_->set_dark_theme(dark_theme_);
}

void QuickSettingsDrawer::toggle_flashlight()
{
    if (!controls_->has_flashlight())
        return;
    torch_on_ = !torch_on_;
    style_tile(torch_btn_, torch_on_);
    controls_->set_flashlight(torch_on_);
}

void QuickSettingsDrawer::update_notifications(const std::vector<shell::notify::Notification> &items, bool dnd)
{
    dnd_on_ = dnd;
    style_tile(dnd_btn_, dnd_on_);
    notifications_header_->setText(items.empty() ? tr("Notifications")
                                                 : tr("Notifications (%1)").arg(items.size()));
    clear_all_btn_->setVisible(!items.empty());

    shell::theme::clear_layout(list_layout_);
    if (items.empty()) {
        auto *empty = new QLabel(tr("No notifications"), list_container_);
        empty->setAlignment(Qt::AlignHCenter);
        empty->setStyleSheet(QStringLiteral("color: rgba(195,234,241,140); font-size: 14px; padding: 28px 0;"));
        list_layout_->addWidget(empty);
        list_layout_->addStretch(1);
        return;
    }

    for (const auto &item : items) {
        auto *card = new QFrame(list_container_);
        const bool critical = (item.urgency == shell::notify::Urgency::Critical);
        card->setStyleSheet(shell::theme::notification_card_style(critical));
        auto *card_layout = new QVBoxLayout(card);
        card_layout->setContentsMargins(14, 10, 12, 10);
        card_layout->setSpacing(4);

        auto *top = new QHBoxLayout;
        auto *app_lbl = new QLabel(QString::fromStdString(item.app_name), card);
        app_lbl->setStyleSheet(QStringLiteral("color: #8FC8D0; font-size: 12px; font-weight: 600; border: none;"));
        auto *del_btn = new QPushButton(QStringLiteral("×"), card);
        del_btn->setAccessibleName(tr("Remove notification"));
        del_btn->setFixedSize(28, 28);
        del_btn->setStyleSheet(shell::theme::round_close_style(14));
        const std::uint32_t id = item.id;
        connect(del_btn, &QPushButton::clicked, this, [this, id] { Q_EMIT dismiss_notification(id); });
        top->addWidget(app_lbl, 1);
        top->addWidget(del_btn);
        card_layout->addLayout(top);

        const bool redact = locked_ && !critical;
        auto *sum_lbl = new QLabel(
            redact ? tr("Content hidden on lock screen") : QString::fromStdString(item.summary), card);
        sum_lbl->setWordWrap(true);
        sum_lbl->setStyleSheet(QStringLiteral("color: #EDF5F7; font-size: 14px; font-weight: 600; border: none;"));
        card_layout->addWidget(sum_lbl);

        if (!redact && !item.body.empty()) {
            auto *body_lbl = new QLabel(QString::fromStdString(item.body), card);
            body_lbl->setWordWrap(true);
            body_lbl->setStyleSheet(QStringLiteral("color: #C3EAF1; font-size: 13px; border: none;"));
            card_layout->addWidget(body_lbl);
        }

        if (!redact && !item.actions.empty()) {
            auto *actions_row = new QHBoxLayout;
            actions_row->setSpacing(8);
            for (const auto &action : item.actions) {
                const QString label = QString::fromStdString(action.label);
                auto *act_btn = new QPushButton(label, card);
                act_btn->setAccessibleName(label);
                act_btn->setMinimumHeight(34);
                act_btn->setStyleSheet(shell::theme::action_button_style(12));
                const QString key = QString::fromStdString(action.key);
                connect(act_btn, &QPushButton::clicked, this, [this, id, key] { Q_EMIT action_invoked(id, key); });
                actions_row->addWidget(act_btn);
            }
            actions_row->addStretch(1);
            card_layout->addLayout(actions_row);
        }
        list_layout_->addWidget(card);
    }
    list_layout_->addStretch(1);
}

void QuickSettingsDrawer::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.fillRect(rect(), shell::theme::DRAWER_SCRIM);
}

void QuickSettingsDrawer::keyPressEvent(QKeyEvent *ev)
{
    if (ev->key() == Qt::Key_Escape) {
        if (bluetooth_page_visible())
            show_main_page();
        else
            Q_EMIT close_requested();
        return;
    }
    QWidget::keyPressEvent(ev);
}

void QuickSettingsDrawer::hideEvent(QHideEvent *ev)
{
    // A pending pairing prompt keeps the Bluetooth page; otherwise reopen on the grid.
    if (!bt_panel_->prompt_visible())
        show_main_page();
    QWidget::hideEvent(ev);
}
