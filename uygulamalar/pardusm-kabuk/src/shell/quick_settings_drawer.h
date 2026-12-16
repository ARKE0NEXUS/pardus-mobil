// Pull-down Quick Settings grid, brightness/volume sliders, and notification history drawer.
// Delegates hardware calls to SystemControls and enforces lock-screen gating (K2.15).
#pragma once

#include "core/notification_store.h"

#include <QWidget>

#include <cstdint>
#include <vector>

class BluetoothManager;
class BluetoothPanel;
class QKeyEvent;
class QLabel;
class QPushButton;
class QScrollArea;
class QSlider;
class QStackedWidget;
class QVBoxLayout;
class SystemControls;

class QuickSettingsDrawer : public QWidget
{
    Q_OBJECT

public:
    explicit QuickSettingsDrawer(QWidget *parent = nullptr);

    void update_notifications(const std::vector<shell::notify::Notification> &items, bool dnd);
    void set_locked(bool locked);
    bool is_locked() const { return locked_; }
    bool sensitive_controls_enabled() const;
    void refresh_system_states();
    void show_bluetooth_page();
    void show_main_page();
    bool bluetooth_page_visible() const;
    BluetoothManager *bluetooth() const { return bt_; }

Q_SIGNALS:
    void close_requested();
    void dismiss_notification(std::uint32_t id);
    void clear_all_requested();
    void action_invoked(std::uint32_t id, const QString &action_key);
    void dnd_toggled(bool enabled);
    // A Bluetooth pairing request needs an answer: the manager should open the drawer.
    void attention_requested();

protected:
    void paintEvent(QPaintEvent *) override;
    void keyPressEvent(QKeyEvent *ev) override;
    void hideEvent(QHideEvent *ev) override;

private:
    QPushButton *create_tile(const QString &label, const QString &accessible_name, QWidget *parent);
    void style_tile(QPushButton *btn, bool active);
    void toggle_wifi();
    void toggle_bluetooth();
    void toggle_airplane();
    void toggle_theme();
    void toggle_flashlight();
    void update_bluetooth_tile();

    SystemControls *controls_ = nullptr;
    BluetoothManager *bt_ = nullptr;
    QStackedWidget *stack_ = nullptr;
    QWidget *main_page_ = nullptr;
    BluetoothPanel *bt_panel_ = nullptr;
    QPushButton *bt_more_btn_ = nullptr;
    QPushButton *wifi_btn_ = nullptr;
    QPushButton *bt_btn_ = nullptr;
    QPushButton *airplane_btn_ = nullptr;
    QPushButton *dnd_btn_ = nullptr;
    QPushButton *theme_btn_ = nullptr;
    QPushButton *torch_btn_ = nullptr;
    QSlider *brightness_slider_ = nullptr;
    QSlider *volume_slider_ = nullptr;
    QLabel *notifications_header_ = nullptr;
    QPushButton *clear_all_btn_ = nullptr;
    QWidget *list_container_ = nullptr;
    QVBoxLayout *list_layout_ = nullptr;
    QScrollArea *scroll_area_ = nullptr;

    bool wifi_on_ = true;
    bool airplane_on_ = false;
    bool dnd_on_ = false;
    bool dark_theme_ = true;
    bool torch_on_ = false;
    bool locked_ = false;
};
