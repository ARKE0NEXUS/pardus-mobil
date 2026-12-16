// Qt 6 Widgets kabuk arayüzü için başsız (QT_QPA_PLATFORM=offscreen) birim testleri (GL6.02).
// Ana ekran, durum çubuğu, gezinme çubuğu ve bildirim/hızlı ayarlar çekmecesinin gerçek
// widget yaşam döngüsünü, çizimini, erişilebilirlik adlarını ve davranışını doğrular.

#include "anaekran.h"
#include "bildirim.h"
#include "gezinme.h"
#include "panel.h"
#include "pencereler.h"
#include "son_uygulamalar.h"

#include <QApplication>
#include <QLineEdit>
#include <QPixmap>
#include <QPushButton>

#include <cstdio>

namespace {

int hatalar = 0;

void denetle(bool kosul, const char *ifade, int satir)
{
    if (!kosul) {
        std::fprintf(stderr, "  KALDI (satır %d): %s\n", satir, ifade);
        ++hatalar;
    }
}

#define DENETLE(x) denetle((x), #x, __LINE__)

void test_bildirim_ve_cekmece()
{
    BildirimYoneticisi yonetici(false);
    DENETLE(yonetici.balon() != nullptr);
    DENETLE(yonetici.cekmece() != nullptr);
    DENETLE(!yonetici.balon()->isVisible());
    DENETLE(!yonetici.cekmece()->isVisible());

    // Normal bildirim: balon açılır, kutuda 1 kayıt olur
    const std::uint32_t id1 = yonetici.bildirim_al(
        {0, "Mesajlar", "", "Merhaba", "Test iletisi", {{"yanitla", "Yanıtla"}}, kabuk::bildirim::Aciliyet::Normal,
         5000, 100, false});
    DENETLE(id1 > 0);
    DENETLE(yonetici.kutu().sayi() == 1);
    DENETLE(yonetici.balon()->isVisible());
    DENETLE(yonetici.balon()->etkin_kimlik() == id1);
    DENETLE(!yonetici.balon()->grab().isNull());

    // Rahatsız etme: normal bildirim balon çıkarmaz, kritik (AFAD) çıkarır
    yonetici.rahatsiz_etme(true);
    DENETLE(!yonetici.balon()->isVisible());
    const std::uint32_t id2 = yonetici.bildirim_al(
        {0, "E-posta", "", "Yeni posta", "", {}, kabuk::bildirim::Aciliyet::Normal, 5000, 200, false});
    DENETLE(id2 > id1);
    DENETLE(!yonetici.balon()->isVisible());

    const std::uint32_t id3 = yonetici.bildirim_al(
        {0, "AFAD", "", "Acil Uyarı", "Güvenli alana geçin", {}, kabuk::bildirim::Aciliyet::Kritik, 0, 300, true});
    DENETLE(yonetici.balon()->isVisible());
    DENETLE(yonetici.balon()->etkin_kimlik() == id3);

    // Çekmece açılınca balon gizlenir, çizilebilir ve kapatılınca gizlenir
    yonetici.cekmece_ac();
    DENETLE(yonetici.cekmece()->isVisible());
    DENETLE(!yonetici.balon()->isVisible());
    DENETLE(!yonetici.cekmece()->grab().isNull());

    // Erişilebilirlik adları: etkileşimli düğmelerde boş olmamalı
    const auto dugmeler = yonetici.cekmece()->findChildren<QPushButton *>();
    DENETLE(dugmeler.size() >= 8);
    for (const QPushButton *d : dugmeler)
        DENETLE(!d->accessibleName().isEmpty());

    // Tümünü temizle: kritik korunur, normal olanlar silinir
    yonetici.tumunu_temizle(false);
    DENETLE(yonetici.kutu().sayi() == 1);
    DENETLE(yonetici.kutu().bul(id3).has_value());

    yonetici.bildirim_kapat(id3, 2);
    DENETLE(yonetici.kutu().sayi() == 0);

    yonetici.cekmece_kapat();
    DENETLE(!yonetici.cekmece()->isVisible());

    // Kilit ekranı güvenlik sınırları (K2.15 / G1.05): hassas hızlı ayarlar kapalı, içerik maskeli, AFAD açık
    yonetici.rahatsiz_etme(false);
    yonetici.kilit_durumu(true);
    DENETLE(yonetici.kilitli());
    DENETLE(!yonetici.cekmece()->hassas_ayarlar_etkin());
    yonetici.bildirim_al({0, "Mesajlar", "", "Gizli Kod 1234", "Özel mesaj", {}, kabuk::bildirim::Aciliyet::Normal,
                          5000, 400, false});
    DENETLE(yonetici.balon()->gorunen_baslik() == QStringLiteral("Yeni bildirim"));
    yonetici.bildirim_al({0, "AFAD", "", "Deprem Uyarısı", "Çök-kapan-tutun", {}, kabuk::bildirim::Aciliyet::Kritik,
                          0, 500, true});
    DENETLE(yonetici.balon()->gorunen_baslik() == QStringLiteral("Deprem Uyarısı"));
    yonetici.kilit_durumu(false);
    DENETLE(yonetici.cekmece()->hassas_ayarlar_etkin());
}

void test_panel_ve_gezinme()
{
    Panel panel;
    DENETLE(!panel.accessibleName().isEmpty());
    panel.resize(390, Panel::YUKSEKLIK);
    panel.bildirim_durumu(3, false);
    DENETLE(panel.bildirim_sayisi() == 3);
    DENETLE(!panel.rahatsiz_etme());
    DENETLE(!panel.grab().isNull());

    panel.bildirim_durumu(120, true);
    DENETLE(panel.bildirim_sayisi() == 120);
    DENETLE(panel.rahatsiz_etme());
    DENETLE(!panel.grab().isNull());

    Pencereler pencereler;
    GezinmeCubugu cubuk(&pencereler);
    cubuk.resize(390, GezinmeCubugu::YUKSEKLIK);
    DENETLE(!cubuk.grab().isNull());
}

void test_ana_ekran_ve_uyarlama()
{
    Pencereler pencereler;
    AnaEkran ekran(&pencereler);
    // Arama kutusu açılışta ekran klavyesini kendiliğinden açmamalı (ClickFocus)
    const auto *arama = ekran.findChild<QLineEdit *>();
    DENETLE(arama != nullptr);
    if (arama)
        DENETLE(arama->focusPolicy() == Qt::ClickFocus);

    ekran.resize(390, 844);
    DENETLE(!ekran.grab().isNull());
    ekran.resize(1920, 1080);
    DENETLE(!ekran.grab().isNull());
}

void test_son_uygulamalar()
{
    SonUygulamalar son(nullptr, false);
    DENETLE(!son.accessibleName().isEmpty());
    DENETLE(son.kart_sayisi() == 0);
    DENETLE(!son.grab().isNull());

    kabuk::PencereListesi liste;
    liste.guncelle(10, "org.gnome.Calls", "Aramalar", false, false);
    liste.guncelle(20, "tr.org.pardus.mobil.Merkez", "Merkez", true, false);
    son.model().sabitle(10, true);
    son.listeyi_yenile(liste);
    DENETLE(son.kart_sayisi() == 2);
    DENETLE(!son.grab().isNull());

    const auto dugmeler = son.findChildren<QPushButton *>();
    DENETLE(dugmeler.size() >= 6);
    for (const QPushButton *d : dugmeler)
        DENETLE(!d->accessibleName().isEmpty());

    son.Ac();
    DENETLE(son.isVisible());
    son.Kapat();
    DENETLE(!son.isVisible());
}

}  // namespace

int main(int argc, char **argv)
{
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM"))
        qputenv("QT_QPA_PLATFORM", "offscreen");

    QApplication app(argc, argv);

    struct Senaryo {
        const char *ad;
        void (*islev)();
    };
    const Senaryo senaryolar[] = {
        {"bildirim_ve_cekmece", test_bildirim_ve_cekmece},
        {"panel_ve_gezinme", test_panel_ve_gezinme},
        {"ana_ekran_ve_uyarlama", test_ana_ekran_ve_uyarlama},
        {"son_uygulamalar", test_son_uygulamalar},
    };

    int kalan = 0;
    for (const auto &s : senaryolar) {
        const int once = hatalar;
        s.islev();
        const bool gecti = hatalar == once;
        kalan += gecti ? 0 : 1;
        std::printf("  [%s] %s\n", gecti ? "GEÇTİ" : "KALDI", s.ad);
    }
    std::printf("ARAYÜZ SONUÇ: %zu geçti, %d kaldı\n",
                (sizeof(senaryolar) / sizeof(senaryolar[0])) - static_cast<std::size_t>(kalan), kalan);
    return kalan == 0 ? 0 : 1;
}
