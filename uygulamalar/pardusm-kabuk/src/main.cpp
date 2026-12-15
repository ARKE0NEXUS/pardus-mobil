// Pardus Mobil kabuğu: ana ekran (launcher).
//
// Compositor'den AYRI bir Wayland istemcisidir: wlr-layer-shell ile ekranı "bottom"
// katmanında kaplar; uygulama pencereleri onun üstünde açılır. C++17 + Qt 6 Widgets +
// layer-shell-qt; QML/Qt Quick kullanılmaz. Mimari: docs/KABUK-TASARIM.md.
// Compositor layer-shell sunmuyorsa (ör. GNOME masaüstünde geliştirme) tam ekran
// sıradan bir pencere olarak açılır.

#include "anaekran.h"
#include "katman.h"

#include <QApplication>
#include <QIcon>

#include <cstdio>

int main(int argc, char **argv)
{
    // Wayland oturumunda X'e (xcb) düşülmesin
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM") && !qEnvironmentVariableIsEmpty("WAYLAND_DISPLAY"))
        qputenv("QT_QPA_PLATFORM", "wayland");

    QApplication uygulama(argc, argv);
    QApplication::setApplicationName(QStringLiteral("pardusm-kabuk"));
    QApplication::setApplicationVersion(QStringLiteral(KABUK_SURUM));
    QApplication::setDesktopFileName(QStringLiteral("tr.org.pardus.mobil.Kabuk"));
    // Ana ekran hiç kapanmaz; son pencere mantığı uygulanmaz
    QApplication::setQuitOnLastWindowClosed(false);

    // Simge teması: oturum (XDG_CURRENT_DESKTOP=…:GNOME) Qt'ye Adwaita'yı seçtirir;
    // seçmediyse elle, eksik simgeler için hicolor'a düş.
    if (QIcon::themeName().isEmpty() || QIcon::themeName() == QLatin1String("hicolor"))
        QIcon::setThemeName(QStringLiteral("Adwaita"));
    QIcon::setFallbackThemeName(QStringLiteral("hicolor"));

    AnaEkran ekran;
    const bool katmanli = katman::kur(&ekran);
    ekran.katmanli(katmanli);
    if (katmanli) {
        ekran.show();
    } else {
        std::fprintf(stderr, "PARDUSM-KABUK uyarı: compositor wlr-layer-shell sunmuyor; tam ekran pencere\n");
        ekran.showFullScreen();
    }
    return QApplication::exec();
}
