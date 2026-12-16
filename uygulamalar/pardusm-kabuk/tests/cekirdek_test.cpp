// Kabuk çekirdeğinin birim testleri. Bağımlılıksız (yalnızca standart C++): Pardus
// chroot'unda paket derlenirken ve geliştirici makinesinde Qt olmadan çalışır.
#include "bildirim.h"
#include "duzen.h"
#include "hareket.h"
#include "kilit_durumu.h"
#include "masaustu.h"
#include "metin.h"
#include "pencere_listesi.h"
#include "son_uygulamalar.h"
#include "yay.h"
#include "yol.h"

#include <algorithm>
#include <clocale>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <vector>

namespace {

struct Test {
    const char *ad;
    void (*islev)();
};
std::vector<Test> &testler()
{
    static std::vector<Test> t;
    return t;
}
int hatalar = 0;

struct Kayit {
    Kayit(const char *ad, void (*f)()) { testler().push_back({ad, f}); }
};

#define TEST(ad)                          \
    void ad();                            \
    const Kayit kayit_##ad(#ad, ad);      \
    void ad()

#define DENETLE(k)                                                                  \
    do {                                                                            \
        if (!(k)) {                                                                 \
            std::fprintf(stderr, "    KALDI %s:%d: %s\n", __FILE__, __LINE__, #k); \
            ++hatalar;                                                              \
        }                                                                           \
    } while (0)

#define ESIT(a, b)                                                                                \
    do {                                                                                          \
        const auto &a_ = (a);                                                                     \
        const auto &b_ = (b);                                                                     \
        if (!(a_ == b_)) {                                                                        \
            std::fprintf(stderr, "    KALDI %s:%d: %s == %s\n", __FILE__, __LINE__, #a, #b);    \
            ++hatalar;                                                                            \
        }                                                                                         \
    } while (0)

#define YAKIN(a, b, tol)                                                                                  \
    do {                                                                                                  \
        const double a_ = (a);                                                                            \
        const double b_ = (b);                                                                            \
        if (!(std::abs(a_ - b_) <= (tol))) {                                                              \
            std::fprintf(stderr, "    KALDI %s:%d: |%s - %s| <= %g\n", __FILE__, __LINE__, #a, #b, tol); \
            ++hatalar;                                                                                    \
        }                                                                                                 \
    } while (0)

using namespace kabuk;
using Liste = std::vector<std::string>;

// ---------------------------------------------------------------- yay

// 60 Hz karelerle durana dek ilerletir: (süre, en büyük konum)
std::pair<double, double> kos(const Yay &yay, Deger d, double esik)
{
    double t = 0.0, enb = d.konum;
    while (!yay.ilerlet(d, 1.0 / 60.0, esik)) {
        t += 1.0 / 60.0;
        enb = std::max(enb, d.konum);
        if (t > 5.0)
            break;
    }
    DENETLE(d.konum == d.hedef);
    return {t, enb};
}

TEST(yay_varsayilan_hizla_yerlesir_ve_az_tasar)
{
    const auto [t, enb] = kos(Yay{}, Deger(0.0, 1.0), 0.0008);
    DENETLE(t < 0.6);
    // z = 0.82 için kuramsal taşma exp(-πz/√(1-z²)) ≈ %1.1
    DENETLE(enb > 1.005 && enb < 1.02);
}

TEST(yay_kritik_sonumde_tasma_yok)
{
    const auto [t, enb] = kos(Yay{380.0, 1.0}, Deger(0.0, 1.0), 0.0008);
    (void)t;
    DENETLE(enb <= 1.0 + 1e-9);
}

TEST(yay_parmak_hizi_tasinir)
{
    const Yay yay;
    Deger duran(0.0, 100.0);
    Deger atilan = duran;
    atilan.hiz = 2000.0;
    yay.ilerlet(duran, 0.05, 0.4);
    yay.ilerlet(atilan, 0.05, 0.4);
    DENETLE(atilan.konum > duran.konum + 30.0);
}

TEST(yay_kare_suresi_sonucu_degistirmez)
{
    const Yay yay;
    Deger a(0.0, 1.0), b(0.0, 1.0);
    for (int i = 0; i < 12; ++i)
        yay.ilerlet(a, 1.0 / 60.0, 0.0);
    for (int i = 0; i < 24; ++i)
        yay.ilerlet(b, 1.0 / 120.0, 0.0);
    DENETLE(std::abs(a.konum - b.konum) < 1e-3);
}

TEST(yay_uzun_kare_sicratmaz)
{
    const Yay yay;
    Deger d(0.0, 1.0), e(0.0, 1.0);
    yay.ilerlet(d, 1.0, 0.0);
    yay.ilerlet(e, 0.05, 0.0);
    DENETLE(d.konum == e.konum && d.hiz == e.hiz);
}

// ---------------------------------------------------------------- hareket

hareket::Iz iz(const std::vector<std::pair<double, double>> &n, double adim)
{
    hareket::Iz i(n[0].first, n[0].second, 0.0);
    for (std::size_t k = 1; k < n.size(); ++k)
        i.ekle(n[k].first, n[k].second, static_cast<double>(k) * adim);
    return i;
}
const auto HEPSI = [](int) { return true; };

TEST(hareket_kenar_bolgesi)
{
    DENETLE(hareket::kenarda_mi(830.0, 844.0));
    DENETLE(!hareket::kenarda_mi(790.0, 844.0));
}

TEST(hareket_hizli_firlatma_ana_ekran)
{
    const auto i = iz({{195, 830}, {195, 760}, {195, 680}, {195, 630}}, 16.0);
    DENETLE(i.birak(390.0, HEPSI) == hareket::Niyet::AnaEkran);
}

TEST(hareket_surukleyip_bekleme_son_uygulamalar)
{
    auto i = iz({{195, 830}, {195, 700}, {195, 630}}, 16.0);
    i.ekle(195, 630, 100.0);
    i.ekle(195, 630, 250.0);
    DENETLE(i.birak(390.0, HEPSI) == hareket::Niyet::SonUygulamalar);
}

TEST(hareket_kisa_cekme_iptal)
{
    const auto i = iz({{195, 830}, {195, 800}}, 200.0);
    DENETLE(i.birak(390.0, HEPSI) == hareket::Niyet::Iptal);
}

TEST(hareket_yana_kaydirma_degistirir)
{
    const auto i = iz({{195, 830}, {120, 820}, {60, 815}}, 30.0);
    int istenen = 0;
    const auto n = i.birak(390.0, [&](int yon) {
        istenen = yon;
        return true;
    });
    DENETLE(n == hareket::Niyet::Degistir);
    ESIT(istenen, 1);  // sola kaydırma sonraki uygulamaya geçer
}

TEST(hareket_yanda_uygulama_yoksa_iptal)
{
    const auto i = iz({{195, 830}, {120, 820}, {60, 815}}, 30.0);
    DENETLE(i.birak(390.0, [](int) { return false; }) == hareket::Niyet::Iptal);
}

TEST(hareket_olcek_siniri)
{
    DENETLE(hareket::uygulama_olcegi(0.0, 844.0) == 1.0);
    DENETLE(std::abs(hareket::uygulama_olcegi(10000.0, 844.0) - 0.58) < 1e-9);
}

// ---------------------------------------------------------------- metin

TEST(metin_turkce_kucuk_harf)
{
    ESIT(metin::kucult("IŞIK İzmir ĞÜÇÖ"), std::string("ışık izmir ğüçö"));
}

TEST(metin_sapkasiz_arama)
{
    DENETLE(metin::eslesir("isik", {"Işık Ayarı"}));
    DENETLE(metin::eslesir("ÇAĞRI", {"çağrılar"}));
    DENETLE(metin::eslesir("cagri", {"Çağrılar"}));
    DENETLE(metin::eslesir("", {"herhangi"}));
    DENETLE(metin::eslesir("  web ", {"Tarayıcı", "Web"}));
    DENETLE(!metin::eslesir("harita", {"Takvim", "calendar"}));
}

TEST(metin_alfabe_sirasi)
{
    Liste v = {"Çizim", "Ses", "Ilık", "İnce", "Cep", "Şema", "Dosyalar", "2048"};
    std::sort(v.begin(), v.end(),
              [](const std::string &a, const std::string &b) { return metin::sira_anahtari(a) < metin::sira_anahtari(b); });
    ESIT(v, (Liste{"2048", "Cep", "Çizim", "Dosyalar", "Ilık", "İnce", "Ses", "Şema"}));
}

TEST(metin_tarih_saat)
{
    ESIT(metin::tarih(2, 15, 12), std::string("Salı, 15 Aralık"));
    ESIT(metin::tarih(7, 1, 1), std::string("Pazar, 1 Ocak"));
    ESIT(metin::saat(9, 5), std::string("09:05"));
}

TEST(metin_utf8_gidis_donus)
{
    const std::string s = "Pardus Mobil — ğüşiöç İI ✓ 𐰀";
    ESIT(metin::kodla(metin::coz(s)), s);
}

// ---------------------------------------------------------------- düzen

TEST(duzen_sabitler_once_sonra_alfabe)
{
    std::vector<std::pair<std::string, std::string>> v = {
        {"org.gnome.Weather.desktop", "Hava Durumu"},   {"org.gnome.TextEditor.desktop", "Metin Düzenleyici"},
        {"org.gnome.Calls.desktop", "Aramalar"},        {"org.gnome.Console.desktop", "Konsol"},
        {"org.gnome.Epiphany.desktop", "Web"},          {"io.bassi.Amberol.desktop", "Amberol"},
    };
    std::sort(v.begin(), v.end(),
              [](const auto &a, const auto &b) { return duzen::sira(a.first, a.second) < duzen::sira(b.first, b.second); });
    Liste adlar;
    for (const auto &[k, a] : v)
        adlar.push_back(a);
    ESIT(adlar, (Liste{"Aramalar", "Web", "Amberol", "Hava Durumu", "Konsol", "Metin Düzenleyici"}));
}

TEST(duzen_renkler)
{
    ESIT(std::string(duzen::RENKLER[duzen::renk("tr.org.pardus.mobil.Merkez.desktop")]), std::string("#326D75"));
    ESIT(std::string(duzen::RENKLER[duzen::renk("org.gnome.Calls.desktop")]), std::string("#2F7F68"));
    ESIT(duzen::renk("ornek.desktop"), duzen::renk("ornek.desktop"));
    DENETLE(duzen::renk("ornek.desktop") < duzen::RENKLER.size());
}

// ---------------------------------------------------------------- masaüstü dosyaları

masaustu::Ortam test_ortami()
{
    masaustu::Ortam o;
    o.diller = {"tr_TR", "tr"};
    o.masaustleri = {"X-PardusM", "GNOME"};
    o.calistirilabilir = [](const std::string &a) { return a != "/yok/program"; };
    return o;
}

const char *const CALLS = R"([Desktop Entry]
# yorum
Name=Calls
Name[tr]=Aramalar
GenericName=Phone
Comment=Make phone calls
Comment[tr_TR]=Telefon araması yap
Icon=org.gnome.Calls
Exec=gnome-calls %U
Type=Application
Keywords=Telephone;Call\;Dial;
Keywords[tr]=Telefon;Arama;

[Desktop Action yeni]
Name=Başka bir şey
Exec=yanlis
)";

TEST(masaustu_yerellestirilmis_alanlar)
{
    const auto u = masaustu::coz(CALLS, "org.gnome.Calls.desktop", "/x/org.gnome.Calls.desktop", test_ortami());
    DENETLE(u.has_value());
    if (!u)
        return;
    ESIT(u->ad, std::string("Aramalar"));                     // Name[tr]
    ESIT(u->aciklama, std::string("Telefon araması yap"));    // Comment[tr_TR] önce
    ESIT(u->genel_ad, std::string("Phone"));                  // yerelleştirmesi yok
    ESIT(u->exec, std::string("gnome-calls %U"));             // eylem grubundaki Exec değil
    ESIT(u->anahtar_sozcukler, (Liste{"Telefon", "Arama"}));
    DENETLE(metin::eslesir("telefon", u->arama_alanlari()));
}

TEST(masaustu_liste_kacisi)
{
    masaustu::Ortam o = test_ortami();
    o.diller.clear();
    const auto u = masaustu::coz(CALLS, "a.desktop", "/x/a.desktop", o);
    DENETLE(u.has_value());
    if (u)
        ESIT(u->anahtar_sozcukler, (Liste{"Telephone", "Call;Dial"}));
}

TEST(masaustu_gosterilmeyenler)
{
    const auto o = test_ortami();
    const std::string bas = "[Desktop Entry]\nName=A\nExec=a\n";
    DENETLE(masaustu::coz(bas + "Type=Application\n", "a", "a", o).has_value());
    DENETLE(!masaustu::coz(bas + "Type=Link\n", "a", "a", o).has_value());
    DENETLE(!masaustu::coz(bas + "Type=Application\nNoDisplay=true\n", "a", "a", o).has_value());
    DENETLE(!masaustu::coz(bas + "Type=Application\nHidden=true\n", "a", "a", o).has_value());
    DENETLE(!masaustu::coz(bas + "Type=Application\nOnlyShowIn=KDE;\n", "a", "a", o).has_value());
    DENETLE(masaustu::coz(bas + "Type=Application\nOnlyShowIn=KDE;GNOME;\n", "a", "a", o).has_value());
    DENETLE(!masaustu::coz(bas + "Type=Application\nNotShowIn=X-PardusM;\n", "a", "a", o).has_value());
    DENETLE(!masaustu::coz(bas + "Type=Application\nTryExec=/yok/program\n", "a", "a", o).has_value());
    DENETLE(!masaustu::coz("[Desktop Entry]\nName=A\nType=Application\n", "a", "a", o).has_value());
}

masaustu::Uygulama exec_ile(const std::string &exec)
{
    masaustu::Uygulama u;
    u.ad = "Ad";
    u.simge = "simge";
    u.dosya = "/d/a.desktop";
    u.exec = exec;
    return u;
}

TEST(masaustu_exec_alan_kodlari)
{
    ESIT(masaustu::komut(exec_ile("gnome-calls %U")), (Liste{"gnome-calls"}));
    ESIT(masaustu::komut(exec_ile("app %i --ad=%c %k %%x")),
         (Liste{"app", "--icon", "simge", "--ad=Ad", "/d/a.desktop", "%x"}));
    ESIT(masaustu::komut(exec_ile("  a   b  ")), (Liste{"a", "b"}));
}

TEST(masaustu_exec_tirnaklar)
{
    // Dosyada: Exec=sh -c "echo \\"merhaba dünya\\" $HOME"  (genel kaçış \\ → \ çözülmüş)
    ESIT(masaustu::komut(exec_ile(R"(sh -c "echo \"merhaba dünya\" \$HOME")")),
         (Liste{"sh", "-c", "echo \"merhaba dünya\" $HOME"}));
    ESIT(masaustu::komut(exec_ile(R"("/opt/Benim Uygulamam/calis" --x)")), (Liste{"/opt/Benim Uygulamam/calis", "--x"}));
    ESIT(masaustu::komut(exec_ile(R"(a "kapanmamış)")), Liste{});
}

TEST(masaustu_tara_oncelik_ve_kimlik)
{
    namespace fs = std::filesystem;
    const fs::path kok = fs::temp_directory_path() / "pardusm-kabuk-test";
    fs::remove_all(kok);
    fs::create_directories(kok / "ev");
    fs::create_directories(kok / "sistem" / "kde");
    auto yaz = [](const fs::path &p, const std::string &s) { std::ofstream(p) << s; };
    const std::string uyg = "[Desktop Entry]\nType=Application\nExec=x\nName=";
    yaz(kok / "sistem" / "a.desktop", uyg + "Sistem A\n");
    yaz(kok / "sistem" / "b.desktop", uyg + "B\n");
    yaz(kok / "sistem" / "kde" / "c.desktop", uyg + "C\n");
    yaz(kok / "sistem" / "metin.txt", uyg + "Yok\n");
    yaz(kok / "ev" / "a.desktop", uyg + "Ev A\n");              // sistemdekini ezer
    yaz(kok / "ev" / "b.desktop", uyg + "B\nHidden=true\n");    // sistemdekini gizler
    const auto l = masaustu::tara({(kok / "ev").string(), (kok / "sistem").string(), (kok / "yok").string()},
                                  test_ortami());
    Liste adlar, kimlikler;
    for (const auto &u : l) {
        adlar.push_back(u.ad);
        kimlikler.push_back(u.kimlik);
    }
    ESIT(adlar, (Liste{"Ev A", "C"}));
    ESIT(kimlikler, (Liste{"a.desktop", "kde-c.desktop"}));
    fs::remove_all(kok);
}

// ---------------------------------------------------------------- SVG yolları

bool yakin(double a, double b, double e = 1e-6)
{
    return std::abs(a - b) < e;
}

TEST(yol_dikdortgen_ve_goreli_komutlar)
{
    const auto p = yol::coz("M4 6h16v14H4z");
    ESIT(p.size(), std::size_t(5));
    if (p.size() != 5)
        return;
    DENETLE(p[0].tur == yol::Parca::Tasi && p[0].a.x == 4 && p[0].a.y == 6);
    DENETLE(p[1].tur == yol::Parca::Cizgi && p[1].a.x == 20 && p[1].a.y == 6);
    DENETLE(p[2].a.x == 20 && p[2].a.y == 20);
    DENETLE(p[3].a.x == 4 && p[3].a.y == 20);
    DENETLE(p[4].tur == yol::Parca::Kapat);
}

TEST(yol_yineleyen_argumanlar)
{
    // "l2 5-2.5 1.5": iki göreli çizgi; M'den sonraki çiftler çizgidir
    const auto p = yol::coz("M5 4h4l2 5-2.5 1.5M1 1 2 2 3 3");
    ESIT(p.size(), std::size_t(7));
    if (p.size() != 7)
        return;
    DENETLE(yakin(p[2].a.x, 11) && yakin(p[2].a.y, 9));
    DENETLE(yakin(p[3].a.x, 8.5) && yakin(p[3].a.y, 10.5));
    DENETLE(p[4].tur == yol::Parca::Tasi && p[5].tur == yol::Parca::Cizgi && p[6].a.x == 3);
}

TEST(yol_yay_cembere_oturur)
{
    // (12,3)'ten (12,21)'e 9 yarıçaplı yarım çember: merkez (12,12)
    const auto p = yol::coz("M12 3a9 9 0 1 0 0 18");
    DENETLE(p.size() >= 3);
    for (std::size_t i = 1; i < p.size(); ++i) {
        DENETLE(p[i].tur == yol::Parca::Egri);
        DENETLE(yakin(std::hypot(p[i].c.x - 12, p[i].c.y - 12), 9.0, 1e-9));
    }
    DENETLE(yakin(p.back().c.x, 12) && yakin(p.back().c.y, 21));
    // Saat yönünün tersi (bayrak 0): sol yarıdan geçer
    DENETLE(p[1].c.x < 12);
}

TEST(yol_bitisik_bayraklar_ve_ondalik)
{
    // "1 1-6 0" ve ".5" biçimleri
    const auto p = yol::coz("M9 18a3 3 0 1 1-6 0M0 0L.5.5");
    DENETLE(!p.empty());
    if (!p.empty()) {
        DENETLE(p.back().tur == yol::Parca::Cizgi && yakin(p.back().a.x, 0.5) && yakin(p.back().a.y, 0.5));
    }
}

TEST(yol_hatali_yol_bos)
{
    DENETLE(yol::coz("12 3").empty());
    DENETLE(yol::coz("M1").empty());
    DENETLE(yol::coz("M1 1 X 3").empty());
    DENETLE(yol::coz("M1 1z 3").empty());
    DENETLE(yol::coz("").empty());
}

TEST(yol_butun_simge_cizimleri_cozulur_ve_alana_sigar)
{
    for (const auto &d : duzen::butun_cizimler()) {
        const auto p = yol::coz(d);
        DENETLE(!p.empty());
        for (const auto &q : p) {
            if (q.tur == yol::Parca::Kapat)
                continue;
            // Uç noktalar 24×24 alanda; Bézier denetim noktaları en çok yarım birim taşabilir
            const bool egri = q.tur == yol::Parca::Egri;
            const auto &son = egri ? q.c : q.a;
            DENETLE(son.x >= 0 && son.x <= 24 && son.y >= 0 && son.y <= 24);
            if (egri)
                for (const auto *n : {&q.a, &q.b})
                    DENETLE(n->x >= -0.5 && n->x <= 24.5 && n->y >= -0.5 && n->y <= 24.5);
        }
    }
    DENETLE(!duzen::cizim("org.gnome.Calls.desktop").empty());
    DENETLE(duzen::cizim("bilinmeyen.desktop").empty());
}

// ---------------------------------------------------------------- pencere listesi

TEST(pencere_etkin_ve_son_kullanilan)
{
    PencereListesi l;
    l.ekle(1);
    l.ekle(2);
    l.guncelle(1, "org.gnome.Calls", "Aramalar", true, false);
    l.guncelle(2, "org.gnome.Epiphany", "Web", true, false);
    l.guncelle(1, "org.gnome.Calls", "Aramalar", false, false);
    ESIT(l.etkin(), std::optional<std::uint32_t>(2));
    ESIT(l.son_kullanilan(), std::optional<std::uint32_t>(2));
    ESIT(l.gorunenler(), (std::vector<std::uint32_t>{1, 2}));
    // Küçültülen pencere etkin sayılmaz ama son kullanılan kalır
    l.guncelle(2, "org.gnome.Epiphany", "Web", true, true);
    DENETLE(!l.etkin().has_value());
    ESIT(l.son_kullanilan(), std::optional<std::uint32_t>(2));
    ESIT(l.gorunenler(), (std::vector<std::uint32_t>{1}));
}

TEST(pencere_komsu_acilis_sirasiyla)
{
    PencereListesi l;
    for (std::uint32_t k : {10u, 20u, 30u})
        l.guncelle(k, "a", "", false, false);
    l.guncelle(20, "a", "", true, false);
    ESIT(l.komsu(1), std::optional<std::uint32_t>(30));
    ESIT(l.komsu(-1), std::optional<std::uint32_t>(10));
    l.guncelle(20, "a", "", false, false);
    l.guncelle(30, "a", "", true, false);
    DENETLE(!l.komsu(1).has_value());  // sonda: sonraki yok
    // Ana ekrandayken (etkin yok) yan hareket son kullanılana döner
    l.guncelle(30, "a", "", false, true);
    ESIT(l.komsu(-1), std::optional<std::uint32_t>(30));
    l.kaldir(30);
    ESIT(l.son_kullanilan(), std::optional<std::uint32_t>(20));
    PencereListesi bos;
    DENETLE(!bos.komsu(1).has_value() && !bos.son_kullanilan().has_value());
}

TEST(pencere_masaustu_dosyasiyla_eslesir)
{
    PencereListesi l;
    l.guncelle(1, "org.gnome.Calls", "", false, false);
    l.guncelle(2, "org.gnome.Calls", "", true, false);  // ikinci pencere, daha yeni
    l.guncelle(3, "firefox-esr", "", false, false);
    ESIT(l.uygulamanin("org.gnome.Calls.desktop"), std::optional<std::uint32_t>(2));
    ESIT(l.uygulamanin("ORG.GNOME.CALLS.desktop"), std::optional<std::uint32_t>(2));
    ESIT(l.uygulamanin("firefox.desktop", "firefox-esr"), std::optional<std::uint32_t>(3));
    DENETLE(!l.uygulamanin("org.gnome.Maps.desktop").has_value());
    DENETLE(!l.uygulamanin("org.gnome.Maps.desktop", "").has_value());
}

TEST(masaustu_wm_sinifi)
{
    const auto u = masaustu::coz("[Desktop Entry]\nType=Application\nName=F\nExec=firefox\nStartupWMClass=firefox-esr\n",
                                 "firefox.desktop", "/x", test_ortami());
    DENETLE(u.has_value() && u->wm_sinifi == "firefox-esr");
}

TEST(yol_ondalik_yerelden_bagimsiz)
{
    // Türkçe yerel (LC_NUMERIC virgül) ayarlı olsa da SVG noktalı ondalıkları bozulmamalı
    const char *eski = std::setlocale(LC_NUMERIC, nullptr);
    const std::string yedek = eski ? eski : "C";
    std::setlocale(LC_NUMERIC, "tr_TR.UTF-8");
    const auto p = yol::coz("M2.5 3.75L+10.25 -4.5a1.5 2.5 0 0 1 3.0 0");
    std::setlocale(LC_NUMERIC, yedek.c_str());
    DENETLE(p.size() >= 3);
    YAKIN(p[0].a.x, 2.5, 1e-6);
    YAKIN(p[0].a.y, 3.75, 1e-6);
    YAKIN(p[1].a.x, 10.25, 1e-6);
    YAKIN(p[1].a.y, -4.5, 1e-6);
}

TEST(pencere_desktop_eki_ve_sifir_olcek)
{
    PencereListesi l;
    l.guncelle(7, "org.gnome.Calls.desktop", "Çağrılar", true, false);
    ESIT(l.uygulamanin("org.gnome.Calls.desktop"), std::optional<std::uint32_t>(7));
    YAKIN(hareket::uygulama_olcegi(50.0, 0.0), 1.0, 1e-9);
}

TEST(bildirim_ekle_ve_degistir)
{
    bildirim::BildirimKutusu k;
    const auto id1 = k.ekle({0, "Mesajlar", "", "Ali", "Merhaba", {}, bildirim::Aciliyet::Normal, -1, 100, false});
    const auto id2 = k.ekle({0, "Telefon", "", "Cevapsız", "0555", {}, bildirim::Aciliyet::Normal, -1, 200, false});
    DENETLE(id1 > 0 && id2 > id1);
    ESIT(k.sayi(), std::size_t{2});
    ESIT(k.hepsi().front().kimlik, id2);
    const auto id1b = k.ekle({0, "Mesajlar", "", "Ali", "Güncellendi", {}, bildirim::Aciliyet::Normal, -1, 300, false}, id1);
    ESIT(id1b, id1);
    ESIT(k.sayi(), std::size_t{2});
    ESIT(k.hepsi().front().kimlik, id1);
    ESIT(k.hepsi().front().govde, std::string("Güncellendi"));
}

TEST(bildirim_en_cok_siniri_kritigi_korur)
{
    bildirim::BildirimKutusu k;
    const auto kritik = k.ekle({0, "AFAD", "", "Deprem Uyarısı", "Güvenli alana geçin", {}, bildirim::Aciliyet::Kritik, 0, 1, true});
    for (std::size_t i = 0; i < bildirim::BildirimKutusu::EN_COK + 10; ++i)
        k.ekle({0, "Uyg", "", "Başlık", "Gövde", {}, bildirim::Aciliyet::Normal, -1, static_cast<std::int64_t>(i + 2), false});
    ESIT(k.sayi(), bildirim::BildirimKutusu::EN_COK);
    DENETLE(k.bul(kritik).has_value());
}

TEST(bildirim_kapat_ve_temizle_kalici)
{
    bildirim::BildirimKutusu k;
    const auto a = k.ekle({0, "A", "", "Normal", "", {}, bildirim::Aciliyet::Normal, -1, 1, false});
    const auto b = k.ekle({0, "B", "", "Kalıcı", "", {}, bildirim::Aciliyet::Normal, 0, 2, true});
    const auto c = k.ekle({0, "C", "", "Normal 2", "", {}, bildirim::Aciliyet::Normal, -1, 3, false});
    DENETLE(k.kapat(a));
    DENETLE(!k.kapat(a));
    ESIT(k.tumunu_temizle(false), std::size_t{1});
    ESIT(k.sayi(), std::size_t{1});
    DENETLE(k.bul(b).has_value() && !k.bul(c).has_value());
    ESIT(k.tumunu_temizle(true), std::size_t{1});
    ESIT(k.sayi(), std::size_t{0});
}

TEST(bildirim_rahatsiz_etme_ve_zaman_asimi)
{
    bildirim::BildirimKutusu k;
    bildirim::Bildirim normal{0, "Mesajlar", "", "Yeni", "", {}, bildirim::Aciliyet::Normal, -1, 0, false};
    bildirim::Bildirim kritik{0, "AFAD", "", "Acil", "", {}, bildirim::Aciliyet::Kritik, 2000, 0, false};
    bildirim::Bildirim kisa{0, "Sistem", "", "Kısa", "", {}, bildirim::Aciliyet::Normal, 300, 0, false};
    bildirim::Bildirim uzun{0, "Sistem", "", "Uzun", "", {}, bildirim::Aciliyet::Normal, 999999, 0, false};
    DENETLE(k.balon_goster(normal));
    k.rahatsiz_etme(true);
    DENETLE(!k.balon_goster(normal));
    DENETLE(k.balon_goster(kritik));
    ESIT(k.zaman_asimi_ms(normal), bildirim::BildirimKutusu::VARSAYILAN_SURE_MS);
    ESIT(k.zaman_asimi_ms(kritik), 0);
    ESIT(k.zaman_asimi_ms(kisa), bildirim::BildirimKutusu::EN_AZ_SURE_MS);
    ESIT(k.zaman_asimi_ms(uzun), bildirim::BildirimKutusu::EN_COK_SURE_MS);
}

TEST(bildirim_eylemler_ve_uygulamalar)
{
    const auto e = bildirim::eylemleri_coz({"yanitla", "Yanıtla", "okundu", "Okundu", "eksik_etiket"});
    ESIT(e.size(), std::size_t{2});
    ESIT(e[0].anahtar, std::string("yanitla"));
    ESIT(e[1].etiket, std::string("Okundu"));
    ESIT(bildirim::aciliyet_coz(0), bildirim::Aciliyet::Dusuk);
    ESIT(bildirim::aciliyet_coz(2), bildirim::Aciliyet::Kritik);
    ESIT(bildirim::aciliyet_coz(99), bildirim::Aciliyet::Normal);

    bildirim::BildirimKutusu k;
    k.ekle({0, "Mesajlar", "", "1", "", {}, bildirim::Aciliyet::Normal, -1, 1, false});
    k.ekle({0, "Telefon", "", "2", "", {}, bildirim::Aciliyet::Normal, -1, 2, false});
    k.ekle({0, "Mesajlar", "", "3", "", {}, bildirim::Aciliyet::Normal, -1, 3, false});
    const auto u = k.uygulamalar();
    ESIT(u.size(), std::size_t{2});
    ESIT(u[0], std::string("Mesajlar"));
    ESIT(u[1], std::string("Telefon"));
}

TEST(son_uygulamalar_siralama_ve_sabitleme)
{
    PencereListesi l;
    l.guncelle(1, "org.gnome.Calls", "Aramalar", true, false);
    l.guncelle(1, "org.gnome.Calls", "Aramalar", false, false);
    l.guncelle(2, "org.gnome.Epiphany", "Web", true, false);
    l.guncelle(2, "org.gnome.Epiphany", "Web", false, false);
    l.guncelle(3, "tr.org.pardus.mobil.Merkez", "Merkez", true, false);

    son::SonModel m;
    m.sabitle(2, true);
    DENETLE(m.sabitli_mi(2));
    DENETLE(!m.sabitli_mi(1));

    const auto kartlar = m.kartlar(l);
    ESIT(kartlar.size(), std::size_t{3});
    // Etkin pencere (3) en başta, sonra en son etkin (2, sabitli), sonra 1
    ESIT(kartlar[0].kimlik, std::uint32_t{3});
    DENETLE(kartlar[0].etkin && !kartlar[0].sabitli);
    ESIT(kartlar[1].kimlik, std::uint32_t{2});
    DENETLE(kartlar[1].sabitli);
    ESIT(kartlar[2].kimlik, std::uint32_t{1});

    // Tümünü kapat: sabitlenen 2 korunur, 1 ve 3 kapatılır
    const auto kapat = m.kapatilacak_tumu(l);
    ESIT(kapat, (std::vector<std::uint32_t>{1, 3}));

    // Kapanan pencere sabitleme kaydı temizlenir
    l.kaldir(2);
    m.kapananlari_temizle(l);
    DENETLE(!m.sabitli_mi(2));
    ESIT(m.sabitli_sayisi(), std::size_t{0});
}

TEST(son_uygulamalar_yukari_kapatma_esigi)
{
    DENETLE(son::yukari_kapatma_mi(-100.0, -0.1));   // uzun yukarı sürükleme
    DENETLE(son::yukari_kapatma_mi(-50.0, -0.8));    // hızlı yukarı fırlatma
    DENETLE(!son::yukari_kapatma_mi(-30.0, -0.9));   // çok kısa
    DENETLE(!son::yukari_kapatma_mi(-60.0, -0.2));   // yavaş ve eşik altı
    DENETLE(!son::yukari_kapatma_mi(40.0, 0.5));     // aşağı
}

TEST(kilit_durumu_ceza_ve_kalicilik)
{
    ESIT(kilit::ceza_suresi_sn(0), 0);
    ESIT(kilit::ceza_suresi_sn(2), 0);
    ESIT(kilit::ceza_suresi_sn(3), 5);
    ESIT(kilit::ceza_suresi_sn(4), 10);
    ESIT(kilit::ceza_suresi_sn(5), 20);
    ESIT(kilit::ceza_suresi_sn(20), kilit::EN_COK_CEZA_SN);

    kilit::CezaDurumu d;
    d = kilit::yanlis_deneme_ekle(d, 1000);
    d = kilit::yanlis_deneme_ekle(d, 1001);
    ESIT(kilit::kalan_ceza_sn(d, 1001), 0);
    d = kilit::yanlis_deneme_ekle(d, 1002);
    ESIT(d.hata_sayisi, 3);
    ESIT(kilit::kalan_ceza_sn(d, 1002), 5);
    ESIT(kilit::kalan_ceza_sn(d, 1005), 2);
    ESIT(kilit::kalan_ceza_sn(d, 1010), 0);
    // Saat geriye sıçrasa bile 5 dk üst sınırı aşılmaz
    ESIT(kilit::kalan_ceza_sn(d, 100), kilit::EN_COK_CEZA_SN);

    const std::string yol = (std::filesystem::temp_directory_path() / "pardusm-kilit-test" / "ceza.txt").string();
    DENETLE(kilit::dosyaya_yaz(yol, d));
    const auto okunan = kilit::dosyadan_oku(yol);
    ESIT(okunan.hata_sayisi, 3);
    ESIT(okunan.bitis_sn, std::int64_t{1007});
    kilit::dosyayi_temizle(yol);
    ESIT(kilit::dosyadan_oku(yol).hata_sayisi, 0);
}

TEST(kilit_durumu_bozuk_metin_guvenli)
{
    const auto a = kilit::coz("hata=-5\nbitis=9999999999999999999999999\n");
    ESIT(a.hata_sayisi, 0);
    ESIT(a.bitis_sn, std::int64_t{0});
    const auto b = kilit::coz("cop=evet\nhata=7\r\nbitis=5000\r\n");
    ESIT(b.hata_sayisi, 7);
    ESIT(b.bitis_sn, std::int64_t{5000});
}

}  // namespace

int main()
{
    int kalan = 0;
    for (const auto &t : testler()) {
        const int once = hatalar;
        t.islev();
        const bool gecti = hatalar == once;
        kalan += gecti ? 0 : 1;
        std::printf("  [%s] %s\n", gecti ? "GEÇTİ" : "KALDI", t.ad);
    }
    std::printf("SONUÇ: %zu geçti, %d kaldı\n", testler().size() - kalan, kalan);
    return kalan == 0 ? 0 : 1;
}
