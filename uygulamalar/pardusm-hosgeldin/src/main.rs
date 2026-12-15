// Pardus Mobil - Hoş Geldin
// İlk girişte bir kez açılan tanıtım ve ilk ayarlar uygulaması.
//   pardusm-hosgeldin              Her zaman açılır
//   pardusm-hosgeldin --ilk-acilis Daha önce görülmediyse açılır (autostart). Görüldüyse
//                                  ama varsayılan parola hâlâ değiştirilmediyse
//                                  doğrudan parola sayfasında açılır.
//   pardusm-hosgeldin --parola     Parola sayfasında açılır
// Lisans: GPL-3.0-or-later

use std::cell::RefCell;
use std::path::{Path, PathBuf};
use std::process::Command;
use std::rc::Rc;

use adw::prelude::*;
use gtk::{gdk, gio, glib};

const UYGULAMA_KIMLIGI: &str = "tr.org.pardus.mobil.Hosgeldin";
const ARAYUZ_SEMASI: &str = "org.gnome.desktop.interface";
/// pardusm-ayarlar'daki pardusm-parola-denetle servisi, varsayılan parola
/// değiştirilmediği sürece bu dosyayı tutar.
const VARSAYILAN_PAROLA: &str = "/run/pardusm/varsayilan-parola";
const MERKEZ: &str = "/usr/bin/pardusm-merkez";
/// Merkez'in "Birim anahtarını yenile" işlemi bitince yazılır.
const ANAHTAR_YENILENDI: &str = "/var/lib/pardusm/disk-anahtari-yenilendi";
/// Sayfa sırası: 0 hoş geldin, 1 bağlantı, 2 görünüm, 3 güvenlik,
/// [4 disk şifrelemesi: yalnızca şifreli kökte], son: bitti
const GUVENLIK_SIRASI: u32 = 3;

fn main() -> glib::ExitCode {
    let uygulama = adw::Application::builder()
        .application_id(UYGULAMA_KIMLIGI)
        .flags(gio::ApplicationFlags::HANDLES_COMMAND_LINE)
        .build();
    let hucre: Rc<RefCell<Option<Rc<Arayuz>>>> = Rc::default();

    let h = hucre.clone();
    uygulama.connect_activate(move |u| arayuz_getir(u, &h).pencere.present());

    let h = hucre.clone();
    uygulama.connect_command_line(move |u, komut| {
        let argumanlar: Vec<String> = komut
            .arguments()
            .iter()
            .skip(1)
            .map(|a| a.to_string_lossy().into_owned())
            .collect();
        let ilk = argumanlar.iter().any(|a| a == "--ilk-acilis");
        let parola = argumanlar.iter().any(|a| a == "--parola");
        let Some(parola_sayfasi) =
            acilis_karari(ilk, parola, bayrak_yolu().exists(), varsayilan_parola_mi())
        else {
            return 0;
        };
        u.activate();
        if parola_sayfasi {
            if let Some(a) = h.borrow().as_ref() {
                a.parola_sayfasina_git();
            }
        }
        0
    });
    uygulama.run()
}

// --- saf mantık (birim testli) ---------------------------------------------

/// Pencere açılacak mı? `None`: açılmaz; `Some(true)`: parola sayfasında açılır.
fn acilis_karari(ilk_acilis: bool, parola: bool, goruldu: bool, varsayilan: bool) -> Option<bool> {
    if ilk_acilis && goruldu {
        // Tanıtım görüldü: yalnızca parola hâlâ varsayılansa her girişte hatırlat
        return varsayilan.then_some(true);
    }
    Some(parola)
}

/// Parola sayfasından ve sonrasından, varsayılan parola değişmeden geçilemez.
fn ileri_engelli(sira: u32, varsayilan: bool) -> bool {
    sira >= GUVENLIK_SIRASI && varsayilan
}

/// "Pardus Mobil 0.1.2" (dpkg sürümü) ya da yalnızca "Pardus Mobil".
fn surum_metni_olustur(surum: Option<&str>) -> String {
    match surum.map(str::trim).filter(|s| !s.is_empty()) {
        Some(s) => format!("Pardus Mobil {s}"),
        None => "Pardus Mobil".to_string(),
    }
}

/// device-mapper UUID'si LUKS kabını mı gösteriyor? ("CRYPT-LUKS2-...")
fn luks_uuid_mu(uuid: &str) -> bool {
    uuid.trim().starts_with("CRYPT-LUKS")
}

/// Disk sayfasındaki durum: (metin, kaldırılacak sınıf, eklenecek sınıf).
fn disk_durum_metni(yenilendi: bool) -> (&'static str, &'static str, &'static str) {
    if yenilendi {
        ("Birim anahtarı bu telefona özel.", "warning", "success")
    } else {
        ("Birim anahtarı hâlâ varsayılan.", "success", "warning")
    }
}

// --- sistem -----------------------------------------------------------------

fn varsayilan_parola_mi() -> bool {
    Path::new(VARSAYILAN_PAROLA).exists()
}

/// Kök dosya sistemi LUKS üzerinde mi? (Merkez'deki sifreli_kok ile aynı
/// yöntem; root yetkisi gerekmez.)
fn sifreli_kok_mu() -> bool {
    let kaynak = Command::new("findmnt")
        .args(["-no", "SOURCE", "/"])
        .output()
        .ok()
        .filter(|c| c.status.success())
        .map(|c| String::from_utf8_lossy(&c.stdout).trim().to_string());
    let Some(gercek) = kaynak.and_then(|k| std::fs::canonicalize(k).ok()) else {
        return false;
    };
    let Some(dm) = gercek.file_name().and_then(|a| a.to_str()) else {
        return false;
    };
    std::fs::read_to_string(format!("/sys/block/{dm}/dm/uuid")).is_ok_and(|u| luks_uuid_mu(&u))
}

fn disk_anahtari_yenilendi() -> bool {
    Path::new(ANAHTAR_YENILENDI).exists()
}

fn bayrak_yolu() -> PathBuf {
    glib::user_config_dir()
        .join("pardusm")
        .join("hosgeldin-goruldu")
}

/// Bir daha kendiliğinden açılmasın.
fn isaretle() {
    let yol = bayrak_yolu();
    let sonuc = match yol.parent() {
        Some(dizin) => std::fs::create_dir_all(dizin),
        None => Ok(()),
    }
    .and_then(|()| std::fs::write(&yol, "1\n"));
    if let Err(h) = sonuc {
        eprintln!("pardusm-hosgeldin: işaret yazılamadı: {h}");
    }
}

fn surum_metni() -> String {
    let cikti = Command::new("dpkg-query")
        .args(["-W", "-f=${Version}", "pardusm-temel"])
        .output()
        .ok()
        .filter(|c| c.status.success());
    let surum = cikti.map(|c| String::from_utf8_lossy(&c.stdout).into_owned());
    surum_metni_olustur(surum.as_deref())
}

/// Başka bir uygulamayı başlatır; süreç bitince toplanır (zombi kalmaz).
fn baslat(komut: &str, argumanlar: &[&str]) {
    match Command::new(komut).args(argumanlar).spawn() {
        Ok(mut cocuk) => {
            std::thread::spawn(move || {
                let _ = cocuk.wait();
            });
        }
        Err(h) => eprintln!("pardusm-hosgeldin: {komut} açılamadı: {h}"),
    }
}

fn ayarlari_ac(panel: &[&str]) {
    baslat("gnome-control-center", panel);
}

/// Şema kuruluysa ayarlar, değilse None.
fn ayar_semasi(kimlik: &str) -> Option<gio::Settings> {
    gio::SettingsSchemaSource::default()
        .and_then(|k| k.lookup(kimlik, true))
        .map(|_| gio::Settings::new(kimlik))
}

fn ilk_bulunan_ikon(adlar: &[&'static str]) -> &'static str {
    if let Some(ekran) = gdk::Display::default() {
        let tema = gtk::IconTheme::for_display(&ekran);
        if let Some(ad) = adlar.iter().find(|ad| tema.has_icon(ad)) {
            return ad;
        }
    }
    adlar.last().copied().unwrap_or("help-about")
}

// --- arayüz -----------------------------------------------------------------

fn hap_dugme(etiket: &str, onerilen: bool, tikla: impl Fn() + 'static) -> gtk::Button {
    let dugme = gtk::Button::builder()
        .label(etiket)
        .halign(gtk::Align::Center)
        .build();
    dugme.add_css_class("pill");
    if onerilen {
        dugme.add_css_class("suggested-action");
    }
    dugme.connect_clicked(move |_| tikla());
    dugme
}

fn durum_sayfasi(
    ikon: &str,
    baslik: &str,
    aciklama: &str,
    cocuk: Option<&gtk::Widget>,
) -> adw::StatusPage {
    let sayfa = adw::StatusPage::builder()
        .icon_name(ikon)
        .title(baslik)
        .description(aciklama)
        .hexpand(true)
        .vexpand(true)
        .build();
    if let Some(c) = cocuk {
        sayfa.set_child(Some(c));
    }
    sayfa
}

fn hosgeldin_sayfasi() -> adw::StatusPage {
    let ikon = ilk_bulunan_ikon(&[
        "distributor-logo-pardus",
        "pardus",
        "pardus-about",
        "start-here",
        "phone-symbolic",
    ]);
    durum_sayfasi(
        ikon,
        "Pardus Mobil'e Hoş Geldiniz",
        &format!(
            "{}\nTelefonunuzu birkaç adımda kullanıma hazırlayalım.",
            surum_metni()
        ),
        None,
    )
}

fn baglanti_sayfasi() -> adw::StatusPage {
    let kutu = gtk::Box::new(gtk::Orientation::Vertical, 12);
    kutu.append(&hap_dugme("Wi-Fi Ayarları", true, || {
        ayarlari_ac(&["wifi"])
    }));
    kutu.append(&hap_dugme("Mobil Ağ", false, || ayarlari_ac(&["wwan"])));
    durum_sayfasi(
        "network-wireless-symbolic",
        "İnternete Bağlanın",
        "Uygulamaları ve güncellemeleri almak için bir Wi-Fi ağına ya da mobil veriye bağlanın.",
        Some(kutu.upcast_ref()),
    )
}

fn gorunum_sayfasi() -> adw::StatusPage {
    let grup = adw::PreferencesGroup::new();
    let koyu = adw::SwitchRow::builder()
        .title("Koyu tema")
        .subtitle("Göz yormaz, pil tasarrufu sağlar")
        .build();
    let buyuk = adw::SwitchRow::builder()
        .title("Büyük yazı")
        .subtitle("Metinleri %25 büyütür")
        .build();
    match ayar_semasi(ARAYUZ_SEMASI) {
        Some(ayar) => {
            koyu.set_active(ayar.string("color-scheme") == "prefer-dark");
            let a = ayar.clone();
            koyu.connect_active_notify(move |satir| {
                let deger = if satir.is_active() {
                    "prefer-dark"
                } else {
                    "default"
                };
                if let Err(h) = a.set_string("color-scheme", deger) {
                    eprintln!("pardusm-hosgeldin: tema ayarlanamadı: {h}");
                }
            });
            buyuk.set_active(ayar.double("text-scaling-factor") > 1.0);
            buyuk.connect_active_notify(move |satir| {
                let deger = if satir.is_active() { 1.25 } else { 1.0 };
                if let Err(h) = ayar.set_double("text-scaling-factor", deger) {
                    eprintln!("pardusm-hosgeldin: yazı boyutu ayarlanamadı: {h}");
                }
            });
        }
        None => {
            koyu.set_sensitive(false);
            buyuk.set_sensitive(false);
        }
    }
    grup.add(&koyu);
    grup.add(&buyuk);
    durum_sayfasi(
        "preferences-desktop-appearance-symbolic",
        "Görünüm",
        "Bunları daha sonra Ayarlar'dan değiştirebilirsiniz.",
        Some(grup.upcast_ref()),
    )
}

fn guvenlik_sayfasi() -> (adw::StatusPage, gtk::Label) {
    let kutu = gtk::Box::new(gtk::Orientation::Vertical, 12);
    // GNOME Ayarlar parola kalite denetimi kısa, rakamlı PIN'leri kabul
    // etmeyebilir; Pardus Mobil Merkezi rakamlı PIN'i doğrudan ayarlar.
    if Path::new(MERKEZ).exists() {
        kutu.append(&hap_dugme("Rakamlı PIN Belirle", true, || {
            baslat(MERKEZ, &[])
        }));
        kutu.append(&hap_dugme("Harf İçeren Parola", false, || {
            ayarlari_ac(&["system", "users"]);
        }));
    } else {
        kutu.append(&hap_dugme("Parolayı Değiştir", true, || {
            ayarlari_ac(&["system", "users"]);
        }));
    }
    let durum = gtk::Label::builder()
        .wrap(true)
        .justify(gtk::Justification::Center)
        .build();
    kutu.append(&durum);
    let sayfa = durum_sayfasi(
        "channel-secure-symbolic",
        "Parolanızı Değiştirin",
        "Telefon herkesin bildiği bir varsayılan parolayla gelir; bu parolayla \
         telefonunuzun kilidi açılabilir ve yönetici işlemleri yapılabilir. \
         Kilit ekranında kullanmak için 6-12 rakamlı bir PIN önerilir.",
        Some(kutu.upcast_ref()),
    );
    (sayfa, durum)
}

/// Şifreli kökte: imajlar ortak birim anahtarıyla gelir; anahtar yenilenmeli ve
/// disk parolası değiştirilmeli. İsteğe bağlı (yenileme uzun sürer); işlemler
/// Pardus Mobil Merkezi'nde yapılır (Merkez, anahtar yenilenene kadar
/// Güvenlik sekmesinde açılır).
fn disk_sayfasi() -> (adw::StatusPage, gtk::Label) {
    let kutu = gtk::Box::new(gtk::Orientation::Vertical, 12);
    kutu.append(&hap_dugme("Pardus Mobil Merkezi'ni Aç", true, || {
        baslat(MERKEZ, &[])
    }));
    let durum = gtk::Label::builder()
        .wrap(true)
        .justify(gtk::Justification::Center)
        .build();
    kutu.append(&durum);
    let sayfa = durum_sayfasi(
        "drive-harddisk-symbolic",
        "Disk Şifrelemesi",
        "Telefonunuzun diski şifreli. Bütün Pardus Mobil imajları aynı birim \
         anahtarıyla gelir: Merkez'in Güvenlik bölümünden anahtarı yenileyin \
         (birkaç dakika sürer), ardından açılışta sorulan disk parolasını \
         değiştirin. Bunu daha sonra da yapabilirsiniz.",
        Some(kutu.upcast_ref()),
    );
    (sayfa, durum)
}

fn bitti_sayfasi() -> adw::StatusPage {
    durum_sayfasi(
        "emblem-ok-symbolic",
        "Hazırsınız",
        "Pardus Mobil'i kullanmaya başlayabilirsiniz. Bu uygulamayı istediğiniz \
         zaman uygulama listesinden yeniden açabilirsiniz.",
        None,
    )
}

struct Arayuz {
    pencere: adw::ApplicationWindow,
    carousel: adw::Carousel,
    geri: gtk::Button,
    ileri: gtk::Button,
    guvenlik: adw::StatusPage,
    parola_durumu: gtk::Label,
    disk_durumu: Option<gtk::Label>,
}

fn arayuz_getir(
    uygulama: &adw::Application,
    hucre: &Rc<RefCell<Option<Rc<Arayuz>>>>,
) -> Rc<Arayuz> {
    if let Some(a) = hucre.borrow().as_ref() {
        return a.clone();
    }
    let a = Arayuz::kur(uygulama);
    *hucre.borrow_mut() = Some(a.clone());
    a
}

impl Arayuz {
    fn kur(uygulama: &adw::Application) -> Rc<Self> {
        let carousel = adw::Carousel::builder()
            .hexpand(true)
            .vexpand(true)
            .allow_scroll_wheel(true)
            .build();
        let (guvenlik, parola_durumu) = guvenlik_sayfasi();
        carousel.append(&hosgeldin_sayfasi());
        carousel.append(&baglanti_sayfasi());
        carousel.append(&gorunum_sayfasi());
        carousel.append(&guvenlik);
        let disk_durumu = if sifreli_kok_mu() && Path::new(MERKEZ).exists() {
            let (sayfa, durum) = disk_sayfasi();
            carousel.append(&sayfa);
            Some(durum)
        } else {
            None
        };
        carousel.append(&bitti_sayfasi());

        let geri = gtk::Button::with_label("Geri");
        let ileri = gtk::Button::with_label("İleri");
        ileri.add_css_class("suggested-action");

        let alt = gtk::CenterBox::builder()
            .margin_start(12)
            .margin_end(12)
            .margin_top(6)
            .margin_bottom(12)
            .build();
        alt.set_start_widget(Some(&geri));
        alt.set_center_widget(Some(
            &adw::CarouselIndicatorDots::builder()
                .carousel(&carousel)
                .build(),
        ));
        alt.set_end_widget(Some(&ileri));

        let govde = gtk::Box::new(gtk::Orientation::Vertical, 0);
        govde.append(&carousel);
        govde.append(&alt);

        let arac = adw::ToolbarView::new();
        arac.add_top_bar(&adw::HeaderBar::builder().show_title(false).build());
        arac.set_content(Some(&govde));

        let pencere = adw::ApplicationWindow::builder()
            .application(uygulama)
            .title("Hoş Geldiniz")
            .default_width(360)
            .default_height(720)
            .content(&arac)
            .build();
        // Pencere kapatılsa da bir daha kendiliğinden açılmasın
        pencere.connect_close_request(|_| {
            isaretle();
            glib::Propagation::Proceed
        });

        let a = Rc::new(Self {
            pencere,
            carousel,
            geri,
            ileri,
            guvenlik,
            parola_durumu,
            disk_durumu,
        });

        let b = a.clone();
        a.carousel
            .connect_page_changed(move |_, sira| b.sayfa_degisti(sira));
        let b = a.clone();
        a.geri.connect_clicked(move |_| b.git(-1));
        let b = a.clone();
        a.ileri.connect_clicked(move |_| b.git(1));

        a.parola_durumunu_yenile();
        // Parola başka bir uygulamada (Merkez, Ayarlar) değiştirilince güncelle
        let zayif = Rc::downgrade(&a);
        glib::timeout_add_seconds_local(2, move || match zayif.upgrade() {
            Some(b) => {
                b.parola_durumunu_yenile();
                glib::ControlFlow::Continue
            }
            None => glib::ControlFlow::Break,
        });
        a
    }

    fn sira(&self) -> u32 {
        self.carousel.position().round().max(0.0) as u32
    }

    fn parola_sayfasina_git(&self) {
        self.carousel.scroll_to(&self.guvenlik, false);
    }

    fn git(&self, yon: i32) {
        let su_an = self.sira();
        if yon > 0 && ileri_engelli(su_an, varsayilan_parola_mi()) {
            return;
        }
        let mut hedef = su_an as i32 + yon;
        if yon > 0 && varsayilan_parola_mi() && hedef > GUVENLIK_SIRASI as i32 {
            hedef = GUVENLIK_SIRASI as i32;
        }
        if hedef >= self.carousel.n_pages() as i32 {
            isaretle();
            if let Some(u) = self.pencere.application() {
                u.quit();
            }
        } else if hedef >= 0 {
            self.carousel
                .scroll_to(&self.carousel.nth_page(hedef as u32), true);
        }
    }

    fn sayfa_degisti(&self, sira: u32) {
        let son = sira + 1 == self.carousel.n_pages();
        self.geri.set_sensitive(sira > 0);
        self.ileri.set_label(if son { "Başla" } else { "İleri" });
        let engelli = ileri_engelli(sira, varsayilan_parola_mi());
        self.ileri.set_sensitive(!engelli);
        self.carousel.set_interactive(!engelli);
        if engelli && sira > GUVENLIK_SIRASI {
            self.parola_sayfasina_git();
        }
    }

    fn parola_durumunu_yenile(&self) {
        if let Some(d) = &self.disk_durumu {
            let (metin, eski, yeni) = disk_durum_metni(disk_anahtari_yenilendi());
            d.set_label(metin);
            d.remove_css_class(eski);
            d.add_css_class(yeni);
        }
        if varsayilan_parola_mi() {
            self.parola_durumu.set_label(
                "Varsayılan parola hâlâ kullanılıyor. Devam etmek için parolanızı değiştirin.",
            );
            self.parola_durumu.remove_css_class("success");
            self.parola_durumu.add_css_class("warning");
        } else {
            self.parola_durumu.set_label("Parolanız değiştirildi.");
            self.parola_durumu.remove_css_class("warning");
            self.parola_durumu.add_css_class("success");
        }
        self.sayfa_degisti(self.sira());
    }
}

#[cfg(test)]
mod testler {
    use super::*;

    #[test]
    fn ilk_acilis_gorulmediyse_acilir() {
        assert_eq!(acilis_karari(true, false, false, true), Some(false));
        assert_eq!(acilis_karari(true, false, false, false), Some(false));
    }

    #[test]
    fn goruldu_ve_parola_degistiyse_acilmaz() {
        assert_eq!(acilis_karari(true, false, true, false), None);
    }

    #[test]
    fn goruldu_ama_parola_varsayilansa_parola_sayfasi() {
        assert_eq!(acilis_karari(true, false, true, true), Some(true));
    }

    #[test]
    fn elle_acilis_her_zaman_acilir() {
        assert_eq!(acilis_karari(false, false, true, false), Some(false));
        assert_eq!(acilis_karari(false, true, true, false), Some(true));
    }

    #[test]
    fn varsayilan_parolayla_guvenlikten_ileri_gidilmez() {
        assert!(!ileri_engelli(0, true));
        assert!(!ileri_engelli(2, true));
        assert!(ileri_engelli(3, true));
        assert!(ileri_engelli(4, true));
        assert!(!ileri_engelli(3, false));
        assert!(!ileri_engelli(4, false));
    }

    #[test]
    fn luks_uuid_tanima() {
        assert!(luks_uuid_mu(
            "CRYPT-LUKS2-0f3c9a7e2b5d4c1e8a6f9b0d1c2e3f4a-pardusm_kok\n"
        ));
        assert!(!luks_uuid_mu("LVM-abc"));
        assert!(!luks_uuid_mu(""));
    }

    #[test]
    fn disk_durumu_sinifi() {
        assert_eq!(disk_durum_metni(true).2, "success");
        assert_eq!(disk_durum_metni(false).2, "warning");
    }

    #[test]
    fn surum_metni_bicimi() {
        assert_eq!(surum_metni_olustur(Some("0.1.2\n")), "Pardus Mobil 0.1.2");
        assert_eq!(surum_metni_olustur(Some("  ")), "Pardus Mobil");
        assert_eq!(surum_metni_olustur(None), "Pardus Mobil");
    }
}
