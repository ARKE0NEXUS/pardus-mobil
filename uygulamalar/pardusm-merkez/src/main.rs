// Pardus Mobil Merkezi
// Telefona özgü durum ve ayarlar: sistem bilgisi, güvenlik duvarı, otomatik
// güvenlik güncellemeleri, USB ağı ve donanım tanı raporu.
// Lisans: GPL-3.0-or-later

mod sistem;

use adw::prelude::*;
use gtk::glib;

const UYGULAMA_KIMLIGI: &str = "tr.org.pardus.mobil.Merkez";

fn main() -> glib::ExitCode {
    let uygulama = adw::Application::builder()
        .application_id(UYGULAMA_KIMLIGI)
        .build();
    uygulama.connect_activate(pencere_kur);
    uygulama.run()
}

fn pencere_kur(uygulama: &adw::Application) {
    if let Some(mevcut) = uygulama.active_window() {
        mevcut.present();
        return;
    }
    let yigin = adw::ViewStack::new();
    yigin.add_titled_with_icon(
        &sistem_sayfasi(),
        Some("sistem"),
        "Sistem",
        "computer-symbolic",
    );
    yigin.add_titled_with_icon(
        &guvenlik_sayfasi(),
        Some("guvenlik"),
        "Güvenlik",
        "security-high-symbolic",
    );
    yigin.add_titled_with_icon(
        &guncelleme_sayfasi(),
        Some("guncelleme"),
        "Güncelleme",
        "software-update-available-symbolic",
    );
    yigin.add_titled_with_icon(
        &baglanti_sayfasi(),
        Some("baglanti"),
        "Bağlantı",
        "network-wired-symbolic",
    );
    yigin.add_titled_with_icon(
        &tani_sayfasi(),
        Some("tani"),
        "Tanı",
        "utilities-system-monitor-symbolic",
    );

    // Varsayılan parola ya da (şifreli kökte) varsayılan birim anahtarı hâlâ
    // kullanılıyorsa doğrudan Güvenlik sayfası
    if sistem::varsayilan_parola_mi()
        || (!sistem::disk_anahtari_yenilendi() && sistem::sifreli_kok().is_some())
    {
        yigin.set_visible_child_name("guvenlik");
    }

    // Telefon öncelikli: sayfa seçici altta
    let alt_cubuk = adw::ViewSwitcherBar::builder()
        .stack(&yigin)
        .reveal(true)
        .build();
    let baslik = adw::HeaderBar::builder()
        .title_widget(&adw::WindowTitle::new("Pardus Mobil Merkezi", ""))
        .build();

    let govde = adw::ToolbarView::new();
    govde.add_top_bar(&baslik);
    govde.set_content(Some(&yigin));
    govde.add_bottom_bar(&alt_cubuk);

    let pencere = adw::ApplicationWindow::builder()
        .application(uygulama)
        .title("Pardus Mobil Merkezi")
        .default_width(360)
        .default_height(720)
        .width_request(360)
        .content(&govde)
        .build();
    pencere.present();
}

fn bilgi_satiri(baslik: &str, deger: &str) -> adw::ActionRow {
    let satir = adw::ActionRow::builder()
        .title(baslik)
        .subtitle(deger)
        .subtitle_selectable(true)
        .build();
    satir.add_css_class("property");
    satir
}

fn sistem_sayfasi() -> adw::PreferencesPage {
    let sayfa = adw::PreferencesPage::new();
    let grup = adw::PreferencesGroup::builder().title("Bu telefon").build();
    let b = sistem::bilgiler();
    grup.add(&bilgi_satiri("Sistem", &b.sistem));
    grup.add(&bilgi_satiri("Cihaz", &b.cihaz));
    grup.add(&bilgi_satiri("Çekirdek", &b.cekirdek));
    grup.add(&bilgi_satiri("Bellek", &b.bellek));
    grup.add(&bilgi_satiri("Depolama", &b.depolama));
    sayfa.add(&grup);

    let not = adw::PreferencesGroup::builder()
        .description("Pardus Mobil, Pardus 25 üzerine kurulmuş bağımsız bir projedir; TÜBİTAK ULAKBİM'in resmî ürünü değildir.")
        .build();
    sayfa.add(&not);
    sayfa
}

/// Bir anahtar satırını yetkili yardımcıya bağlar. Kullanıcı anahtarı
/// değiştirince pkexec ile işlem yapılır; başarısızsa (ör. parola iptal)
/// anahtar eski durumuna döner ve hata satırın alt başlığında gösterilir.
fn yetkili_anahtar(
    satir: &adw::SwitchRow,
    ac: &'static str,
    kapat: &'static str,
    durum: fn() -> bool,
) {
    satir.set_active(durum());
    let geri_aliyor = std::rc::Rc::new(std::cell::Cell::new(false));
    let aciklama = satir.subtitle().map(|s| s.to_string()).unwrap_or_default();
    satir.connect_active_notify(move |satir| {
        if geri_aliyor.get() {
            return;
        }
        let istenen = satir.is_active();
        let islem = if istenen { ac } else { kapat };
        satir.set_sensitive(false);
        let satir = satir.clone();
        let geri_aliyor = geri_aliyor.clone();
        let aciklama = aciklama.clone();
        glib::spawn_future_local(async move {
            let sonuc = gtk::gio::spawn_blocking(move || sistem::yetkili_calistir(islem)).await;
            let hata = match sonuc {
                Ok(Ok(())) => None,
                Ok(Err(e)) => Some(e),
                Err(_) => Some("işlem yürütülemedi".to_string()),
            };
            let gercek = durum();
            if gercek != satir.is_active() {
                geri_aliyor.set(true);
                satir.set_active(gercek);
                geri_aliyor.set(false);
            }
            match hata {
                Some(e) => satir.set_subtitle(&format!("Değiştirilemedi: {e}")),
                None => satir.set_subtitle(&aciklama),
            }
            satir.set_sensitive(true);
        });
    });
}

fn guvenlik_sayfasi() -> adw::PreferencesPage {
    let sayfa = adw::PreferencesPage::new();

    let grup = adw::PreferencesGroup::builder().title("Koruma").build();
    let duvar = adw::SwitchRow::builder()
        .title("Güvenlik duvarı")
        .subtitle("Dışarıdan gelen bağlantıları reddeder. İnternet, arama ve bağlantı paylaşımı etkilenmez.")
        .build();
    yetkili_anahtar(
        &duvar,
        "guvenlik-duvari-ac",
        "guvenlik-duvari-kapat",
        sistem::guvenlik_duvari_acik,
    );
    grup.add(&duvar);

    let guncelleme = adw::SwitchRow::builder()
        .title("Otomatik güvenlik güncellemeleri")
        .subtitle(
            "Pardus güvenlik güncellemelerini şarjdayken ve Wi-Fi'deyken kendiliğinden kurar.",
        )
        .build();
    yetkili_anahtar(
        &guncelleme,
        "otomatik-guncelleme-ac",
        "otomatik-guncelleme-kapat",
        sistem::otomatik_guncelleme_acik,
    );
    grup.add(&guncelleme);
    sayfa.add(&grup);

    let parola = adw::PreferencesGroup::builder().title("Parola").build();
    let parola_satiri = if sistem::varsayilan_parola_mi() {
        bilgi_satiri(
            "Varsayılan parola kullanılıyor",
            "Herkesçe bilinen 147147 parolasını aşağıdan yeni bir PIN'le değiştirin.",
        )
    } else {
        bilgi_satiri("Parola değiştirilmiş", "Varsayılan parola kullanılmıyor.")
    };
    parola.add(&parola_satiri);
    sayfa.add(&parola);
    sayfa.add(&pin_grubu());
    if let Some(disk) = disk_grubu() {
        sayfa.add(&disk);
    }
    sayfa
}

fn hap(etiket: &str, onerilen: bool) -> gtk::Button {
    let dugme = gtk::Button::builder()
        .label(etiket)
        .halign(gtk::Align::End)
        .margin_top(6)
        .build();
    if onerilen {
        dugme.add_css_class("suggested-action");
    }
    dugme
}

/// Disk şifreleme (yalnızca kök dosya sistemi LUKS üzerindeyse görünür).
/// İmajlar aynı birim anahtarıyla gelir: önce yenilenmeli, sonra parola
/// değiştirilmeli (docs/SIFRELEME.md).
fn disk_grubu() -> Option<adw::PreferencesGroup> {
    let kok = sistem::sifreli_kok()?;
    let grup = adw::PreferencesGroup::builder()
        .title("Disk şifreleme")
        .description(format!(
            "Kök dosya sistemi şifreli ({}). Disk parolası açılışta sorulur; kilit ekranı PIN'inden ayrıdır.",
            kok.aygit
        ))
        .build();
    let anahtar = if sistem::disk_anahtari_yenilendi() {
        bilgi_satiri("Birim anahtarı", "Bu telefona özel (yenilendi).")
    } else {
        bilgi_satiri(
            "Birim anahtarı varsayılan",
            "Bütün Pardus Mobil imajları aynı birim anahtarıyla gelir; parolayı değiştirmek tek başına yetmez. Önce anahtarı yenileyin (birkaç dakika sürer, telefonu kapatmayın; yarıda kalırsa kaldığı yerden sürer).",
        )
    };
    grup.add(&anahtar);

    let simdiki = adw::PasswordEntryRow::builder()
        .title("Şimdiki disk parolası")
        .build();
    let yenile = hap(
        "Birim anahtarını yenile",
        !sistem::disk_anahtari_yenilendi(),
    );
    let yeni = adw::PasswordEntryRow::builder()
        .title("Yeni disk parolası")
        .build();
    let tekrar = adw::PasswordEntryRow::builder()
        .title("Yeni disk parolası (tekrar)")
        .build();
    let degistir = hap("Disk parolasını değiştir", false);
    let durum = gtk::Label::builder()
        .wrap(true)
        .xalign(0.0)
        .margin_top(6)
        .build();
    grup.add(&simdiki);
    grup.add(&yenile);
    grup.add(&yeni);
    grup.add(&tekrar);
    grup.add(&degistir);
    grup.add(&durum);

    {
        let (simdiki, durum, anahtar, degistir) = (
            simdiki.clone(),
            durum.clone(),
            anahtar.clone(),
            degistir.clone(),
        );
        yenile.connect_clicked(move |dugme| {
            let parola = simdiki.text().to_string();
            if parola.is_empty() {
                durum.set_label("Önce şimdiki disk parolasını yazın.");
                return;
            }
            dugme.set_sensitive(false);
            degistir.set_sensitive(false);
            durum.set_label("Birim anahtarı yenileniyor… Telefonu kapatmayın.");
            let (dugme, degistir, durum, anahtar) = (
                dugme.clone(),
                degistir.clone(),
                durum.clone(),
                anahtar.clone(),
            );
            glib::spawn_future_local(async move {
                let sonuc =
                    gtk::gio::spawn_blocking(move || sistem::disk_anahtarini_yenile(parola)).await;
                match sonuc {
                    Ok(Ok(())) => {
                        durum.set_label(
                            "Birim anahtarı yenilendi. Şimdi disk parolasını değiştirin.",
                        );
                        anahtar.set_title("Birim anahtarı");
                        anahtar.set_subtitle("Bu telefona özel (yenilendi).");
                    }
                    Ok(Err(e)) => durum.set_label(&format!("Yenilenemedi: {e}")),
                    Err(_) => durum.set_label("Yenilenemedi."),
                }
                dugme.set_sensitive(true);
                degistir.set_sensitive(true);
            });
        });
    }

    degistir.connect_clicked(move |dugme| {
        let eski = simdiki.text().to_string();
        let parola = yeni.text().to_string();
        if eski.is_empty() {
            durum.set_label("Önce şimdiki disk parolasını yazın.");
            return;
        }
        if parola != tekrar.text().as_str() {
            durum.set_label("Yeni parolalar aynı değil.");
            return;
        }
        if let Err(e) = sistem::disk_parolasi_denetle(&parola) {
            durum.set_label(e);
            return;
        }
        dugme.set_sensitive(false);
        yenile.set_sensitive(false);
        durum.set_label("Kimlik doğrulaması bekleniyor…");
        let (dugme, yenile, durum, simdiki, yeni, tekrar) = (
            dugme.clone(),
            yenile.clone(),
            durum.clone(),
            simdiki.clone(),
            yeni.clone(),
            tekrar.clone(),
        );
        glib::spawn_future_local(async move {
            let sonuc =
                gtk::gio::spawn_blocking(move || sistem::disk_parolasini_degistir(eski, parola))
                    .await;
            match sonuc {
                Ok(Ok(())) => {
                    durum.set_label("Disk parolası değiştirildi. Açılışta yeni parolayı kullanın.");
                    for satir in [&simdiki, &yeni, &tekrar] {
                        satir.set_text("");
                    }
                }
                Ok(Err(e)) => durum.set_label(&format!("Değiştirilemedi: {e}")),
                Err(_) => durum.set_label("Değiştirilemedi."),
            }
            dugme.set_sensitive(true);
            yenile.set_sensitive(true);
        });
    });
    Some(grup)
}

/// Kilit ekranı PIN'i. GNOME Ayarlar parola kalite denetimi yüzünden
/// yalnızca rakamlardan oluşan kısa PIN'leri kabul etmeyebilir; Phosh'un
/// kilit ekranı ise rakam tuş takımıyla açılır.
fn pin_grubu() -> adw::PreferencesGroup {
    let grup = adw::PreferencesGroup::builder()
        .title("Kilit ekranı PIN'i")
        .description("6-12 rakam. Değiştirmek için önce şimdiki parolanız sorulur.")
        .build();
    let yeni = adw::PasswordEntryRow::builder()
        .title("Yeni PIN")
        .input_purpose(gtk::InputPurpose::Pin)
        .build();
    let tekrar = adw::PasswordEntryRow::builder()
        .title("Yeni PIN (tekrar)")
        .input_purpose(gtk::InputPurpose::Pin)
        .build();
    let durum = gtk::Label::builder()
        .wrap(true)
        .xalign(0.0)
        .margin_top(6)
        .build();
    let dugme = gtk::Button::builder()
        .label("PIN'i değiştir")
        .halign(gtk::Align::End)
        .margin_top(6)
        .build();
    dugme.add_css_class("suggested-action");
    grup.add(&yeni);
    grup.add(&tekrar);
    grup.add(&durum);
    grup.add(&dugme);

    dugme.connect_clicked(move |dugme| {
        let pin = yeni.text().to_string();
        if pin != tekrar.text().as_str() {
            durum.set_label("PIN'ler aynı değil.");
            return;
        }
        if let Err(e) = sistem::pin_denetle(&pin) {
            durum.set_label(e);
            return;
        }
        dugme.set_sensitive(false);
        durum.set_label("Kimlik doğrulaması bekleniyor…");
        let dugme = dugme.clone();
        let durum = durum.clone();
        let yeni = yeni.clone();
        let tekrar = tekrar.clone();
        glib::spawn_future_local(async move {
            let sonuc = gtk::gio::spawn_blocking(move || sistem::pin_ayarla(pin)).await;
            match sonuc {
                Ok(Ok(())) => {
                    durum.set_label("PIN değiştirildi. Kilit ekranında yeni PIN'i kullanın.");
                    yeni.set_text("");
                    tekrar.set_text("");
                }
                Ok(Err(e)) => durum.set_label(&format!("Değiştirilemedi: {e}")),
                Err(_) => durum.set_label("Değiştirilemedi."),
            }
            dugme.set_sensitive(true);
        });
    });
    grup
}

fn guncelleme_sayfasi() -> adw::PreferencesPage {
    let sayfa = adw::PreferencesPage::new();
    let grup = adw::PreferencesGroup::builder()
        .title("Güncellemeler")
        .description("Güvenlik güncellemeleri şarjda ve Wi-Fi'de kendiliğinden kurulur.")
        .build();
    let son = sistem::son_otomatik_guncelleme().unwrap_or_else(|| "Henüz çalışmadı".into());
    grup.add(&bilgi_satiri("Son otomatik güncelleme denetimi", &son));

    let bekleyen = bilgi_satiri("Bekleyen güncellemeler", "Denetleniyor…");
    grup.add(&bekleyen);
    {
        let bekleyen = bekleyen.clone();
        glib::spawn_future_local(async move {
            let sayi = gtk::gio::spawn_blocking(sistem::bekleyen_guncellemeler)
                .await
                .ok()
                .flatten();
            bekleyen.set_subtitle(&match sayi {
                Some(0) => "Sistem güncel".to_string(),
                Some(n) => format!("{n} paket güncellenebilir"),
                None => "Denetlenemedi".to_string(),
            });
        });
    }

    let ac = adw::ActionRow::builder()
        .title("Yazılım'da güncelle")
        .subtitle("Bütün güncellemeleri GNOME Yazılım'dan kurun")
        .activatable(true)
        .build();
    ac.add_suffix(&gtk::Image::from_icon_name("go-next-symbolic"));
    ac.connect_activated(|_| {
        let _ = std::process::Command::new("gnome-software")
            .arg("--mode=updates")
            .spawn();
    });
    grup.add(&ac);
    sayfa.add(&grup);
    sayfa
}

fn baglanti_sayfasi() -> adw::PreferencesPage {
    let sayfa = adw::PreferencesPage::new();
    let grup = adw::PreferencesGroup::builder()
        .title("USB ağı")
        .description("Telefonu USB kablosuyla bilgisayara takınca bilgisayara adres verilir.")
        .build();
    let usb = sistem::usb_ag_adresi();
    grup.add(&bilgi_satiri(
        "Durum",
        &match &usb {
            Some(adres) => format!("Bağlı, telefonun adresi {adres}"),
            None => "Bağlı değil".to_string(),
        },
    ));
    grup.add(&bilgi_satiri(
        "SSH ile giriş",
        if sistem::ssh_kurulu() {
            "Kurulu. Bilgisayardan: ssh pardus@172.16.42.1 (yalnızca USB üzerinden açıktır)"
        } else {
            "Kurulu değil. Uçbirimde: sudo apt install openssh-server"
        },
    ));
    sayfa.add(&grup);
    sayfa
}

fn tani_sayfasi() -> gtk::Box {
    let kutu = gtk::Box::new(gtk::Orientation::Vertical, 12);
    kutu.set_margin_top(12);
    kutu.set_margin_bottom(12);
    kutu.set_margin_start(12);
    kutu.set_margin_end(12);

    let aciklama = gtk::Label::builder()
        .label("Modem, SIM, mobil veri, Wi-Fi, ses, Bluetooth, pil ve sensörleri denetler. Hiçbir ayarı değiştirmez. Hata bildirirken bu raporu ekleyin.")
        .wrap(true)
        .xalign(0.0)
        .build();
    kutu.append(&aciklama);

    let dugme = gtk::Button::builder()
        .label("Tanı raporunu oluştur")
        .halign(gtk::Align::Center)
        .build();
    dugme.add_css_class("suggested-action");
    dugme.add_css_class("pill");
    kutu.append(&dugme);

    let metin = gtk::TextView::builder()
        .editable(false)
        .monospace(true)
        .wrap_mode(gtk::WrapMode::WordChar)
        .build();
    let kaydirma = gtk::ScrolledWindow::builder()
        .vexpand(true)
        .child(&metin)
        .build();
    kaydirma.add_css_class("card");
    kutu.append(&kaydirma);

    dugme.connect_clicked(move |dugme| {
        dugme.set_sensitive(false);
        dugme.set_label("Denetleniyor…");
        metin.buffer().set_text("");
        let dugme = dugme.clone();
        let metin = metin.clone();
        glib::spawn_future_local(async move {
            let rapor = gtk::gio::spawn_blocking(sistem::tani_raporu)
                .await
                .unwrap_or_else(|_| "Tanı aracı çalıştırılamadı.".to_string());
            metin.buffer().set_text(&rapor);
            dugme.set_label("Yeniden denetle");
            dugme.set_sensitive(true);
        });
    });
    kutu
}
