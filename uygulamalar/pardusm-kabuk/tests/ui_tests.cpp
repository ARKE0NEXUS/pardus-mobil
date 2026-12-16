// Headless (QT_QPA_PLATFORM=offscreen) unit tests for Qt 6 Widgets shell surfaces (GL6.02).
// Exercises NotificationManager, QuickSettingsDrawer, StatusBar, NavBar, HomeScreen,
// RecentAppsView, LockScreen, EmergencyPanel, BluetoothPanel, and TsTranslator XML i18n catalog.
#include "common/translator.h"
#include "platform/toplevel_tracker.h"
#include "platform/bluetooth_manager.h"
#include "shell/bluetooth_panel.h"
#include "shell/home_screen.h"
#include "shell/lock_screen.h"
#include "shell/nav_bar.h"
#include "shell/notification_manager.h"
#include "shell/notification_popup.h"
#include "shell/quick_settings_drawer.h"
#include "shell/recent_apps_view.h"
#include "shell/status_bar.h"

#include <QApplication>
#include <QKeyEvent>
#include <QLineEdit>
#include <QPixmap>
#include <QPushButton>

#include <cstdio>

namespace {

int failures = 0;

void check_impl(bool cond, const char *expr, int line)
{
    if (!cond) {
        std::fprintf(stderr, "  FAIL (line %d): %s\n", line, expr);
        ++failures;
    }
}

#define CHECK(x) check_impl((x), #x, __LINE__)

void test_notifications_and_drawer()
{
    NotificationManager manager(false);
    CHECK(manager.popup() != nullptr);
    CHECK(manager.drawer() != nullptr);
    CHECK(!manager.popup()->isVisible());
    CHECK(!manager.drawer()->isVisible());

    const std::uint32_t id1 = manager.receive_notification(
        {0, "Messages", "", "Hello", "Test message", {{"reply", "Reply"}},
         shell::notify::Urgency::Normal, 5000, 100, false});
    CHECK(id1 > 0);
    CHECK(manager.box().count() == 1);
    CHECK(manager.popup()->isVisible());
    CHECK(manager.popup()->active_id() == id1);
    CHECK(!manager.popup()->grab().isNull());

    manager.set_do_not_disturb(true);
    CHECK(!manager.popup()->isVisible());
    const std::uint32_t id2 = manager.receive_notification(
        {0, "Mail", "", "New mail", "", {}, shell::notify::Urgency::Normal, 5000, 200, false});
    CHECK(id2 > id1);
    CHECK(!manager.popup()->isVisible());

    const std::uint32_t id3 = manager.receive_notification(
        {0, "AFAD", "", "Emergency Alert", "Take shelter", {},
         shell::notify::Urgency::Critical, 0, 300, true});
    CHECK(manager.popup()->isVisible());
    CHECK(manager.popup()->active_id() == id3);

    manager.open_drawer();
    CHECK(manager.drawer()->isVisible());
    CHECK(!manager.popup()->isVisible());
    CHECK(!manager.drawer()->grab().isNull());

    const auto buttons = manager.drawer()->findChildren<QPushButton *>();
    CHECK(buttons.size() >= 8);
    for (const QPushButton *btn : buttons)
        CHECK(!btn->accessibleName().isEmpty());

    manager.clear_all(false);
    CHECK(manager.box().count() == 1);
    CHECK(manager.box().find(id3).has_value());

    manager.close_notification(id3, 2);
    CHECK(manager.box().count() == 0);

    manager.close_drawer();
    CHECK(!manager.drawer()->isVisible());

    manager.set_do_not_disturb(false);
    manager.set_locked(true);
    CHECK(manager.is_locked());
    CHECK(!manager.drawer()->sensitive_controls_enabled());
    manager.receive_notification(
        {0, "Messages", "", "Secret Code 1234", "Private body", {},
         shell::notify::Urgency::Normal, 5000, 400, false});
    CHECK(manager.popup()->visible_summary() == QStringLiteral("New notification"));
    manager.receive_notification(
        {0, "AFAD", "", "Earthquake Alert", "Drop, cover, hold", {},
         shell::notify::Urgency::Critical, 0, 500, true});
    CHECK(manager.popup()->visible_summary() == QStringLiteral("Earthquake Alert"));
    manager.set_locked(false);
    CHECK(manager.drawer()->sensitive_controls_enabled());
}

void test_status_panel_and_nav_bar()
{
    StatusBar panel;
    CHECK(!panel.accessibleName().isEmpty());
    panel.resize(390, StatusBar::HEIGHT);
    panel.set_notification_state(3, false);
    CHECK(panel.notification_count() == 3);
    CHECK(!panel.do_not_disturb());
    CHECK(!panel.grab().isNull());

    panel.set_notification_state(120, true);
    CHECK(panel.notification_count() == 120);
    CHECK(panel.do_not_disturb());
    CHECK(!panel.grab().isNull());

    ToplevelTracker tracker;
    NavBar nav(&tracker);
    nav.resize(390, NavBar::HEIGHT);
    CHECK(!nav.accessibleName().isEmpty());
    CHECK(!nav.grab().isNull());
}

void test_home_screen_adaptive_layout()
{
    ToplevelTracker tracker;
    HomeScreen home(&tracker);
    const auto *search = home.findChild<QLineEdit *>();
    CHECK(search != nullptr);
    if (search)
        CHECK(search->focusPolicy() == Qt::ClickFocus);

    home.resize(390, 844);
    CHECK(!home.grab().isNull());
    home.resize(1920, 1080);
    CHECK(!home.grab().isNull());
}

void test_recent_apps_view()
{
    RecentAppsView recents(nullptr, false);
    CHECK(!recents.accessibleName().isEmpty());
    CHECK(recents.card_count() == 0);
    CHECK(!recents.grab().isNull());

    shell::core::WindowList list;
    list.update(10, "org.gnome.Calls", "Calls", false, false);
    list.update(20, "tr.org.pardus.mobil.Merkez", "Center", true, false);
    recents.model().set_pinned(10, true);
    recents.refresh_from_list(list);
    CHECK(recents.card_count() == 2);
    CHECK(!recents.grab().isNull());

    const auto buttons = recents.findChildren<QPushButton *>();
    CHECK(buttons.size() >= 6);
    for (const QPushButton *btn : buttons)
        CHECK(!btn->accessibleName().isEmpty());

    recents.Ac();
    CHECK(recents.isVisible());
    recents.Kapat();
    CHECK(!recents.isVisible());
}

void test_lock_screen_emergency_panel()
{
    LockScreen lock;
    lock.kilitle();
    CHECK(lock.is_locked());
    CHECK(!lock.is_emergency_active());
    CHECK(!lock.grab().isNull());

    lock.set_emergency_mode(true);
    CHECK(lock.is_locked());
    CHECK(lock.is_emergency_active());
    CHECK(!lock.grab().isNull());

    const auto buttons = lock.findChildren<QPushButton *>();
    CHECK(buttons.size() >= 3);
    for (const QPushButton *btn : buttons)
        CHECK(!btn->accessibleName().isEmpty());

    lock.set_emergency_mode(false);
    CHECK(lock.is_locked());
    CHECK(!lock.is_emergency_active());

    lock.set_camera_mode(true);
    CHECK(lock.is_locked());
    CHECK(lock.is_camera_active());
    CHECK(!lock.grab().isNull());
    lock.set_camera_mode(false);
    CHECK(!lock.is_camera_active());
}

void test_bluetooth_page()
{
    // No BlueZ on the test bus: the page must explain why and keep every control labelled.
    QuickSettingsDrawer drawer;
    drawer.resize(390, 720);
    drawer.show();
    CHECK(drawer.bluetooth() != nullptr);
    CHECK(!drawer.bluetooth_page_visible());
    drawer.show_bluetooth_page();
    CHECK(drawer.bluetooth_page_visible());
    auto *panel = drawer.findChild<BluetoothPanel *>();
    CHECK(panel != nullptr);
    if (panel) {
        CHECK(!panel->status_text().isEmpty());
        CHECK(!panel->prompt_visible());
        for (const QPushButton *btn : panel->findChildren<QPushButton *>())
            CHECK(!btn->accessibleName().isEmpty());
    }
    CHECK(!drawer.grab().isNull());

    QKeyEvent esc(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
    QApplication::sendEvent(&drawer, &esc);
    CHECK(!drawer.bluetooth_page_visible());

    drawer.show_bluetooth_page();
    drawer.set_locked(true);
    CHECK(!drawer.bluetooth_page_visible());
    CHECK(drawer.bluetooth()->locked());
    drawer.show_bluetooth_page();
    CHECK(!drawer.bluetooth_page_visible());
    drawer.set_locked(false);
    drawer.show_bluetooth_page();
    drawer.hide();
    CHECK(!drawer.bluetooth_page_visible());

    drawer.show();
    CHECK(!drawer.settings_page_visible());
    drawer.show_settings_page();
    CHECK(drawer.settings_page_visible());
    drawer.show_wifi_page(true);
    CHECK(drawer.wifi_page_visible());
    CHECK(!drawer.grab().isNull());
    QApplication::sendEvent(&drawer, &esc);
    CHECK(drawer.settings_page_visible());
    drawer.show_camera_page();
    CHECK(drawer.camera_page_visible());
    CHECK(!drawer.grab().isNull());
    QApplication::sendEvent(&drawer, &esc);
    CHECK(!drawer.camera_page_visible());
    QApplication::sendEvent(&drawer, &esc);
    CHECK(!drawer.settings_page_visible());
    drawer.set_locked(true);
    drawer.show_settings_page();
    CHECK(!drawer.settings_page_visible());
    drawer.show_wifi_page(false);
    CHECK(!drawer.wifi_page_visible());
    drawer.set_locked(false);
    drawer.hide();
}

void test_turkish_ts_translator()
{
    shell::i18n::TsTranslator translator;
    CHECK(translator.load_ts(QStringLiteral(":/translations/pardusm_kabuk_tr.ts")));
    CHECK(!translator.isEmpty());
    CHECK(translator.translate("HomeScreen", "Search applications") == QStringLiteral("Uygulama ara"));
    CHECK(translator.translate("LockScreen", "Incorrect PIN") == QStringLiteral("Yanlış PIN"));
    CHECK(translator.translate("EmergencyPanel", "Call 112 Emergency") == QStringLiteral("112 Acil Arama"));
    CHECK(translator.translate("BluetoothPanel", "Search for devices") == QStringLiteral("Cihaz ara"));
}

}  // namespace

int main(int argc, char **argv)
{
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM"))
        qputenv("QT_QPA_PLATFORM", "offscreen");

    QApplication app(argc, argv);

    struct Scenario {
        const char *name;
        void (*fn)();
    };
    const Scenario scenarios[] = {
        {"notifications_and_drawer", test_notifications_and_drawer},
        {"bluetooth_page", test_bluetooth_page},
        {"status_panel_and_nav_bar", test_status_panel_and_nav_bar},
        {"home_screen_adaptive_layout", test_home_screen_adaptive_layout},
        {"recent_apps_view", test_recent_apps_view},
        {"lock_screen_emergency_panel", test_lock_screen_emergency_panel},
        {"turkish_ts_translator", test_turkish_ts_translator},
    };

    int failed = 0;
    for (const auto &sc : scenarios) {
        const int before = failures;
        sc.fn();
        const bool ok = (failures == before);
        failed += ok ? 0 : 1;
        std::printf("  [%s] %s\n", ok ? "PASS" : "FAIL", sc.name);
    }
    std::printf("UI RESULT: %zu passed, %d failed\n",
                (sizeof(scenarios) / sizeof(scenarios[0])) - static_cast<std::size_t>(failed), failed);
    return failed == 0 ? 0 : 1;
}
