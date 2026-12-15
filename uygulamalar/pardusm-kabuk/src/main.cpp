// Pardus Mobil kabuğu.
//
//   pardusm-kabuk             ana ekran (launcher)
//   pardusm-kabuk --gezinme   gezinme çubuğu (alt kenar hareketleri)
//
// İkisi de compositor'den AYRI Wayland istemcileridir ve birbirinden de ayrı süreçlerdir;
// wlr-layer-shell ile yerleşir, açık pencereleri wlr-foreign-toplevel ile yönetir.
// C++17 + Qt 6 Widgets + layer-shell-qt; QML/Qt Quick kullanılmaz. Mimari:
// docs/KABUK-TASARIM.md. Compositor layer-shell sunmuyorsa (ör. GNOME masaüstünde
// geliştirme) ana ekran tam ekran sıradan bir pencere olarak açılır.

#include "anaekran.h"
#include "gezinme.h"
#include "katman.h"
#include "pencereler.h"

#include <QApplication>
#include <QIcon>

#include <cstdio>
#include <cstring>

int main(int argc, char **argv)
{
    bool gezinme = false;
    for (int i = 1; i < argc; ++i)
        if (std::strcmp(argv[i], "--gezinme") == 0)
            gezinme = true;

    // Wayland oturumunda X'e (xcb) düşülmesin
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM") && !qEnvironmentVariableIsEmpty("WAYLAND_DISPLAY"))
        qputenv("QT_QPA_PLATFORM", "wayland");

    QApplication uygulama(argc, argv);
    QApplication::setApplicationName(gezinme ? QStringLiteral("pardusm-gezinme") : QStringLiteral("pardusm-kabuk"));
    QApplication::setApplicationVersion(QStringLiteral(KABUK_SURUM));
    QApplication::setDesktopFileName(QStringLiteral("tr.org.pardus.mobil.Kabuk"));
    // Kabuk yüzeyleri hiç kapanmaz; son pencere mantığı uygulanmaz
    QApplication::setQuitOnLastWindowClosed(false);

    Pencereler pencereler;

    if (gezinme) {
        GezinmeCubugu cubuk(&pencereler);
        const bool katmanli = katman::kur(&cubuk, katman::Yuzey::Gezinme);
        cubuk.katmanli(katmanli);
        if (!katmanli) {
            std::fprintf(stderr, "PARDUSM-GEZINME HATA: compositor wlr-layer-shell sunmuyor\n");
            return 1;
        }
        cubuk.show();
        return QApplication::exec();
    }

    // Simge teması: oturum (XDG_CURRENT_DESKTOP=…:GNOME) Qt'ye Adwaita'yı seçtirir;
    // seçmediyse elle, eksik simgeler için hicolor'a düş.
    if (QIcon::themeName().isEmpty() || QIcon::themeName() == QLatin1String("hicolor"))
        QIcon::setThemeName(QStringLiteral("Adwaita"));
    QIcon::setFallbackThemeName(QStringLiteral("hicolor"));

    AnaEkran ekran(&pencereler);
    const bool katmanli = katman::kur(&ekran, katman::Yuzey::AnaEkran);
    ekran.katmanli(katmanli);
    if (katmanli) {
        ekran.show();
    } else {
        std::fprintf(stderr, "PARDUSM-KABUK uyarı: compositor wlr-layer-shell sunmuyor; tam ekran pencere\n");
        ekran.showFullScreen();
    }
    return QApplication::exec();
}
