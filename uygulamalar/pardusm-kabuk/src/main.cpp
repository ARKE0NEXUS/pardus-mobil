// Pardus Mobil kabuğu.
//
//   pardusm-kabuk             ana ekran (launcher)
//   pardusm-kabuk --gezinme   gezinme çubuğu (alt kenar hareketleri)
//   pardusm-kabuk --panel     durum çubuğu (saat, ağ, pil)
//   pardusm-kabuk --kilit     kilit ekranı (PIN, PAM; açılışta kilitli başlar)
//   pardusm-kabuk --bildirim  bildirim sunucusu (org.freedesktop.Notifications) ve çekmece
//   pardusm-kabuk --son       son uygulamalar (görev değiştirici)
//
// Hepsi compositor'den AYRI Wayland istemcileridir ve birbirinden de ayrı süreçlerdir;
// wlr-layer-shell ile yerleşir, açık pencereleri wlr-foreign-toplevel ile yönetir.
// C++17 + Qt 6 Widgets + layer-shell-qt; QML/Qt Quick kullanılmaz. Mimari:
// docs/KABUK-TASARIM.md. Compositor layer-shell sunmuyorsa (ör. GNOME masaüstünde
// geliştirme) ana ekran tam ekran sıradan bir pencere olarak açılır.

#include "anaekran.h"
#include "bildirim.h"
#include "gezinme.h"
#include "gunluk.h"
#include "katman.h"
#include "kilit.h"
#include "panel.h"
#include "pencereler.h"
#include "son_uygulamalar.h"

#include <QApplication>
#include <QIcon>

#include <cstdio>
#include <cstring>

int main(int argc, char **argv)
{
    enum class Kip { AnaEkran, Gezinme, Panel, Kilit, Bildirim, Son };
    Kip kip = Kip::AnaEkran;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--gezinme") == 0)
            kip = Kip::Gezinme;
        else if (std::strcmp(argv[i], "--panel") == 0)
            kip = Kip::Panel;
        else if (std::strcmp(argv[i], "--kilit") == 0)
            kip = Kip::Kilit;
        else if (std::strcmp(argv[i], "--bildirim") == 0)
            kip = Kip::Bildirim;
        else if (std::strcmp(argv[i], "--son") == 0)
            kip = Kip::Son;
    }

    // Wayland oturumunda X'e (xcb) düşülmesin
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM") && !qEnvironmentVariableIsEmpty("WAYLAND_DISPLAY"))
        qputenv("QT_QPA_PLATFORM", "wayland");

    QApplication uygulama(argc, argv);
    static const char *const ADLAR[] = {"pardusm-kabuk", "pardusm-gezinme", "pardusm-panel", "pardusm-kilit",
                                        "pardusm-bildirim", "pardusm-son"};
    QApplication::setApplicationName(QString::fromLatin1(ADLAR[static_cast<int>(kip)]));
    QApplication::setApplicationVersion(QStringLiteral(KABUK_SURUM));
    QApplication::setDesktopFileName(QStringLiteral("tr.org.pardus.mobil.Kabuk"));
    // Kabuk yüzeyleri hiç kapanmaz; son pencere mantığı uygulanmaz
    QApplication::setQuitOnLastWindowClosed(false);

    if (kip == Kip::Bildirim) {
        BildirimYoneticisi bildirim(true);
        bildirim.katmanlari_kur();
        if (!bildirim.katmanli()) {
            gunluk(QStringLiteral("PARDUSM-BILDIRIM HATA: compositor wlr-layer-shell sunmuyor"));
            return 1;
        }
        return QApplication::exec();
    }

    if (kip == Kip::Kilit) {
        KilitEkrani kilit;
        const bool katmanli = katman::kur(&kilit, katman::Yuzey::Kilit);
        kilit.katmanli(katmanli);
        if (!katmanli) {
            // Katman olmadan kilit güvenli olamaz (uygulamalar üstüne çıkabilir)
            gunluk(QStringLiteral("PARDUSM-KILIT HATA: compositor wlr-layer-shell sunmuyor"));
            return 1;
        }
        kilit.kilitle();  // açılışta kilitli
        return QApplication::exec();
    }

    if (kip == Kip::Panel) {
        Panel panel;
        const bool katmanli = katman::kur(&panel, katman::Yuzey::Panel);
        panel.katmanli(katmanli);
        if (!katmanli) {
            gunluk(QStringLiteral("PARDUSM-PANEL HATA: compositor wlr-layer-shell sunmuyor"));
            return 1;
        }
        panel.show();
        return QApplication::exec();
    }

    Pencereler pencereler;

    if (kip == Kip::Gezinme) {
        GezinmeCubugu cubuk(&pencereler);
        const bool katmanli = katman::kur(&cubuk, katman::Yuzey::Gezinme);
        cubuk.katmanli(katmanli);
        if (!katmanli) {
            gunluk(QStringLiteral("PARDUSM-GEZINME HATA: compositor wlr-layer-shell sunmuyor"));
            return 1;
        }
        cubuk.show();
        return QApplication::exec();
    }

    if (kip == Kip::Son) {
        SonUygulamalar son(&pencereler, true);
        const bool katmanli = katman::kur(&son, katman::Yuzey::Son);
        son.katmanli(katmanli);
        if (!katmanli) {
            gunluk(QStringLiteral("PARDUSM-SON HATA: compositor wlr-layer-shell sunmuyor"));
            return 1;
        }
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
        gunluk(QStringLiteral("PARDUSM-KABUK uyarı: compositor wlr-layer-shell sunmuyor; tam ekran pencere"));
        ekran.showFullScreen();
    }
    return QApplication::exec();
}
