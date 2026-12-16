// Pardus Mobile shell process launcher.
//
// Each shell surface runs as an independent Wayland client using wlr-layer-shell:
//   pardusm-kabuk                      Home screen / app launcher
//   pardusm-kabuk --nav     (--gezinme) Navigation bar (bottom edge gestures)
//   pardusm-kabuk --panel              Status bar (clock, network, battery)
//   pardusm-kabuk --lock    (--kilit)   Lock screen (PIN/password via PAM)
//   pardusm-kabuk --notifications (--bildirim) Notification server & quick settings
//   pardusm-kabuk --recents (--son)     Recent applications task switcher
#include "common/log.h"
#include "common/translator.h"
#include "platform/layer_shell.h"
#include "platform/toplevel_tracker.h"
#include "shell/home_screen.h"
#include "shell/lock_screen.h"
#include "shell/nav_bar.h"
#include "shell/notification_manager.h"
#include "shell/recent_apps_view.h"
#include "shell/status_bar.h"

#include <QApplication>
#include <QIcon>

#include <cstring>

int main(int argc, char **argv)
{
    enum class Mode { Home, Nav, Panel, Lock, Notifications, Recents };
    Mode mode = Mode::Home;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--nav") == 0 || std::strcmp(argv[i], "--gezinme") == 0)
            mode = Mode::Nav;
        else if (std::strcmp(argv[i], "--panel") == 0)
            mode = Mode::Panel;
        else if (std::strcmp(argv[i], "--lock") == 0 || std::strcmp(argv[i], "--kilit") == 0)
            mode = Mode::Lock;
        else if (std::strcmp(argv[i], "--notifications") == 0 || std::strcmp(argv[i], "--bildirim") == 0)
            mode = Mode::Notifications;
        else if (std::strcmp(argv[i], "--recents") == 0 || std::strcmp(argv[i], "--son") == 0)
            mode = Mode::Recents;
    }

    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM") && !qEnvironmentVariableIsEmpty("WAYLAND_DISPLAY"))
        qputenv("QT_QPA_PLATFORM", "wayland");

    QApplication app(argc, argv);
    static const char *const APP_NAMES[] = {"pardusm-kabuk", "pardusm-nav", "pardusm-panel",
                                            "pardusm-lock",  "pardusm-notifications", "pardusm-recents"};
    QApplication::setApplicationName(QString::fromLatin1(APP_NAMES[static_cast<int>(mode)]));
    QApplication::setApplicationVersion(QStringLiteral(SHELL_VERSION));
    QApplication::setDesktopFileName(QStringLiteral("tr.org.pardus.mobil.Kabuk"));
    QApplication::setQuitOnLastWindowClosed(false);

    shell::i18n::install_translator(app);

    if (mode == Mode::Notifications) {
        NotificationManager manager(true);
        manager.setup_layers();
        if (!manager.is_layer_shell()) {
            shell::log_line(QStringLiteral("PARDUSM-NOTIFY ERROR: compositor does not support wlr-layer-shell"));
            return 1;
        }
        return QApplication::exec();
    }

    if (mode == Mode::Lock) {
        LockScreen lock;
        const bool layered = shell::layer::setup(&lock, shell::layer::SurfaceRole::Lock);
        lock.set_layer_shell(layered);
        if (!layered) {
            shell::log_line(QStringLiteral("PARDUSM-LOCK ERROR: compositor does not support wlr-layer-shell"));
            return 1;
        }
        lock.kilitle();
        return QApplication::exec();
    }

    if (mode == Mode::Panel) {
        StatusBar panel;
        const bool layered = shell::layer::setup(&panel, shell::layer::SurfaceRole::Panel);
        panel.set_layer_shell(layered);
        if (!layered) {
            shell::log_line(QStringLiteral("PARDUSM-PANEL ERROR: compositor does not support wlr-layer-shell"));
            return 1;
        }
        panel.show();
        return QApplication::exec();
    }

    ToplevelTracker tracker;

    if (mode == Mode::Nav) {
        NavBar nav(&tracker);
        const bool layered = shell::layer::setup(&nav, shell::layer::SurfaceRole::Navigation);
        nav.set_layer_shell(layered);
        if (!layered) {
            shell::log_line(QStringLiteral("PARDUSM-NAV ERROR: compositor does not support wlr-layer-shell"));
            return 1;
        }
        nav.show();
        return QApplication::exec();
    }

    if (mode == Mode::Recents) {
        RecentAppsView recents(&tracker, true);
        const bool layered = shell::layer::setup(&recents, shell::layer::SurfaceRole::Recents);
        recents.set_layer_shell(layered);
        if (!layered) {
            shell::log_line(QStringLiteral("PARDUSM-RECENTS ERROR: compositor does not support wlr-layer-shell"));
            return 1;
        }
        return QApplication::exec();
    }

    if (QIcon::themeName().isEmpty() || QIcon::themeName() == QLatin1String("hicolor"))
        QIcon::setThemeName(QStringLiteral("Adwaita"));
    QIcon::setFallbackThemeName(QStringLiteral("hicolor"));

    HomeScreen home(&tracker);
    const bool layered = shell::layer::setup(&home, shell::layer::SurfaceRole::Home);
    home.set_layer_shell(layered);
    if (layered) {
        home.show();
    } else {
        shell::log_line(
            QStringLiteral("PARDUSM-SHELL warning: compositor lacks wlr-layer-shell; falling back to fullscreen"));
        home.showFullScreen();
    }
    return QApplication::exec();
}
