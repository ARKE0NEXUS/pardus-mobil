// Pull-down Spatial Control Center (hero connectivity pills, media card, liquid vertical
// capsule sliders, 4-column orb grid, notifications) + integrated Light Grouped Settings stack.
#pragma once

#include "core/notification_store.h"

#include <QString>
#include <QWidget>

#include <cstdint>
#include <vector>

class BluetoothManager;
class BluetoothPanel;
class CameraPanel;
class QFrame;
class QKeyEvent;
class QLabel;
class QLineEdit;
class QPushButton;
class QScrollArea;
class QSlider;
class QStackedWidget;
class QVBoxLayout;
class SystemControls;
class WifiManager;
class WifiPanel;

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
    void show_wifi_page(bool hotspot = false);
    void show_camera_page();
    void show_settings_page();
    void show_main_page();
    bool bluetooth_page_visible() const;
    bool wifi_page_visible() const;
    bool camera_page_visible() const;
    bool settings_page_visible() const;
    BluetoothManager *bluetooth() const { return bt_; }
    WifiManager *wifi() const { return wifi_mgr_; }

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
    struct SearchableSetting {
        QWidget *row = nullptr;
        QFrame *card = nullptr;
        QFrame *divider = nullptr;
        QString keywords;
    };

    QWidget *build_settings_page(QWidget *parent);
    void style_tile(QPushButton *btn, bool active);
    void filter_settings(const QString &query);
    void toggle_wifi();
    void toggle_wwan();
    void toggle_bluetooth();
    void toggle_airplane();
    void toggle_dnd();
    void toggle_theme();
    void toggle_flashlight();
    void update_bluetooth_tile();
    void sync_settings_page();

    SystemControls *controls_ = nullptr;
    BluetoothManager *bt_ = nullptr;
    WifiManager *wifi_mgr_ = nullptr;
    QStackedWidget *stack_ = nullptr;
    QWidget *main_page_ = nullptr;
    BluetoothPanel *bt_panel_ = nullptr;
    WifiPanel *wifi_panel_ = nullptr;
    CameraPanel *camera_panel_ = nullptr;
    QWidget *settings_page_ = nullptr;

    // Control Center controls
    QLabel *date_label_ = nullptr;
    QPushButton *top_settings_btn_ = nullptr;
    QPushButton *wifi_btn_ = nullptr;
    QPushButton *wwan_btn_ = nullptr;
    QPushButton *bt_more_btn_ = nullptr;
    QPushButton *bt_btn_ = nullptr;
    QPushButton *airplane_btn_ = nullptr;
    QPushButton *dnd_btn_ = nullptr;
    QPushButton *torch_btn_ = nullptr;
    QPushButton *theme_btn_ = nullptr;
    QPushButton *hotspot_btn_ = nullptr;
    QPushButton *camera_btn_ = nullptr;
    QPushButton *lock_orb_btn_ = nullptr;
    QSlider *brightness_slider_ = nullptr;
    QSlider *volume_slider_ = nullptr;

    // Synchronized controls inside the built-in Light Grouped Mobile Settings page
    QLineEdit *settings_search_ = nullptr;
    QPushButton *s_wifi_btn_ = nullptr;
    QPushButton *s_wwan_btn_ = nullptr;
    QLabel *s_wifi_val_ = nullptr;
    QLabel *s_bt_val_ = nullptr;
    QLabel *s_hotspot_val_ = nullptr;
    QPushButton *s_bt_status_btn_ = nullptr;
    QPushButton *s_hotspot_btn_ = nullptr;
    QPushButton *s_airplane_btn_ = nullptr;
    QPushButton *s_dnd_btn_ = nullptr;
    QPushButton *s_theme_btn_ = nullptr;
    QPushButton *s_torch_btn_ = nullptr;
    QSlider *s_brightness_slider_ = nullptr;
    QSlider *s_volume_slider_ = nullptr;
    std::vector<SearchableSetting> searchable_settings_;
    std::vector<QFrame *> settings_cards_;

    QLabel *notifications_header_ = nullptr;
    QPushButton *clear_all_btn_ = nullptr;
    QWidget *list_container_ = nullptr;
    QVBoxLayout *list_layout_ = nullptr;
    QScrollArea *scroll_area_ = nullptr;

    bool wifi_on_ = true;
    bool wwan_on_ = true;
    bool airplane_on_ = false;
    bool dnd_on_ = false;
    bool dark_theme_ = false;
    bool torch_on_ = false;
    bool locked_ = false;
};
