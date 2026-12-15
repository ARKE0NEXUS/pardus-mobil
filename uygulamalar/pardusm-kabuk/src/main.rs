//! Pardus Mobil kabuğu: ana ekran (launcher).
//!
//! Compositor'den ayrı bir Wayland istemcisidir: wlr-layer-shell ile ekranın tamamını
//! "bottom" katmanında kaplar; uygulama pencereleri onun üstünde açılır. Saat, tarih,
//! uygulama araması ve uygulama ızgarası içerir. Mimari: docs/KABUK-TASARIM.md.
//! Compositor layer-shell sunmuyorsa (ör. GNOME masaüstünde geliştirme) tam ekran
//! sıradan bir pencere olarak açılır.

mod sahne;

use gtk::{gdk, gio, glib, prelude::*};
use gtk4_layer_shell::{Edge, KeyboardMode, Layer, LayerShell};
use pardusm_kabuk::{duzen, metin, yay};
use sahne::Sahne;
use std::cell::RefCell;
use std::rc::Rc;
use std::time::Duration;

const UYGULAMA_KIMLIGI: &str = "tr.org.pardus.mobil.Kabuk";

/// Izgaradaki bir uygulama.
struct Oge {
    bilgi: gio::AppInfo,
    kimlik: String,
    /// Arama alanları: ad, genel ad, açıklama, çalıştırılabilir dosya
    arama: Vec<String>,
}

fn uygulamalar() -> Vec<Oge> {
    let mut v: Vec<(Oge, (usize, Vec<u32>))> = gio::AppInfo::all()
        .into_iter()
        .filter(|a| a.should_show())
        .map(|bilgi| {
            let kimlik = bilgi.id().map(|s| s.to_string()).unwrap_or_default();
            let ad = bilgi.display_name().to_string();
            let mut arama = vec![ad.clone(), bilgi.name().to_string()];
            if let Some(a) = bilgi.description() {
                arama.push(a.to_string());
            }
            arama.push(bilgi.executable().to_string_lossy().into_owned());
            arama.push(kimlik.clone());
            let sira = duzen::sira(&kimlik, &ad);
            (
                Oge {
                    bilgi,
                    kimlik,
                    arama,
                },
                sira,
            )
        })
        .collect();
    v.sort_by(|a, b| a.1.cmp(&b.1));
    v.into_iter().map(|(o, _)| o).collect()
}

/// Simge: uygulamanın tek renkli ("-symbolic") simgesi varsa renkli zemin üstünde beyaz
/// (prototipteki görünüm), yoksa kendi renkli simgesi nötr zemin üstünde.
fn simge_kutusu(oge: &Oge, tema: &gtk::IconTheme) -> gtk::Widget {
    let kutu = gtk::Box::new(gtk::Orientation::Vertical, 0);
    kutu.add_css_class("kutu");
    kutu.set_halign(gtk::Align::Center);
    let sembolik = oge
        .bilgi
        .icon()
        .and_then(|i| i.downcast::<gio::ThemedIcon>().ok())
        .and_then(|t| {
            t.names()
                .iter()
                .map(|n| format!("{n}-symbolic"))
                .find(|n| tema.has_icon(n))
        });
    let resim = match sembolik {
        Some(ad) => {
            kutu.add_css_class(&format!("renk-{}", duzen::renk(&oge.kimlik)));
            let r = gtk::Image::from_icon_name(&ad);
            r.add_css_class("sembolik");
            r.set_pixel_size(28);
            r
        }
        None => {
            kutu.add_css_class("notr");
            let r = match oge.bilgi.icon() {
                Some(i) => gtk::Image::from_gicon(&i),
                None => gtk::Image::from_icon_name("application-x-executable"),
            };
            r.set_pixel_size(44);
            r
        }
    };
    resim.set_vexpand(true);
    resim.set_valign(gtk::Align::Center);
    kutu.append(&resim);
    kutu.upcast()
}

fn ac(oge: &Oge, pencere: &gtk::Window) {
    eprintln!("PARDUSM-KABUK açılıyor: {}", oge.kimlik);
    let baglam = WidgetExt::display(pencere).app_launch_context();
    if let Err(h) = oge.bilgi.launch(&[], Some(&baglam)) {
        eprintln!("PARDUSM-KABUK HATA: {} açılamadı: {h}", oge.kimlik);
    }
}

fn simge(oge: &Rc<Oge>, tema: &gtk::IconTheme, pencere: &gtk::Window) -> gtk::Widget {
    let dugme = gtk::Button::new();
    dugme.add_css_class("simge");
    let ic = gtk::Box::new(gtk::Orientation::Vertical, 8);
    ic.append(&simge_kutusu(oge, tema));
    let ad = gtk::Label::new(Some(&oge.bilgi.display_name()));
    ad.add_css_class("ad");
    ad.set_ellipsize(gtk::pango::EllipsizeMode::End);
    ad.set_max_width_chars(10);
    ad.set_width_chars(1);
    ic.append(&ad);
    dugme.set_child(Some(&ic));
    dugme.set_tooltip_text(Some(&oge.bilgi.display_name()));
    let (o, p) = (oge.clone(), pencere.clone());
    dugme.connect_clicked(move |_| ac(&o, &p));
    dugme.upcast()
}

const CSS: &str = r#"
window.kabuk { background-color: #081213; }
.ana-ekran {
  background-color: #081213;
  background-image: radial-gradient(ellipse 120% 70% at 15% 0%, #326D75 0%, #12292C 48%, #081213 100%);
  color: #EDF5F7;
}
.saat { font-size: 76px; font-weight: 300; letter-spacing: -2px; }
.tarih { font-size: 17px; color: #C3EAF1; }
entry.arama, searchentry.arama {
  min-height: 48px; border-radius: 24px; padding: 0 18px;
  border: 1px solid rgba(195,234,241,0.22); background: rgba(8,18,19,0.45);
  color: #C3EAF1; font-size: 15px; box-shadow: none; outline: none;
}
.izgara, .izgara > flowboxchild { background: none; padding: 0; }
button.simge {
  background: none; border: none; box-shadow: none; padding: 6px 0 10px 0;
  color: #EDF5F7; transition: transform 180ms cubic-bezier(0.2, 0.9, 0.3, 1.2);
}
button.simge:active { transform: scale(0.9); }
.kutu { min-width: 60px; min-height: 60px; border-radius: 18px;
  box-shadow: 0 6px 16px rgba(0,0,0,0.35); }
.kutu.notr { background-color: rgba(237,245,247,0.10); }
image.sembolik { color: #FFFFFF; }
.ad { font-size: 13px; font-weight: 500; }
.bos { color: #C3EAF1; font-size: 15px; }
"#;

fn css_yukle(ekran: &gdk::Display) {
    let mut css = String::from(CSS);
    for (i, r) in duzen::RENKLER.iter().enumerate() {
        css.push_str(&format!(".kutu.renk-{i} {{ background-color: {r}; }}\n"));
    }
    let saglayici = gtk::CssProvider::new();
    saglayici.load_from_string(&css);
    gtk::style_context_add_provider_for_display(
        ekran,
        &saglayici,
        gtk::STYLE_PROVIDER_PRIORITY_APPLICATION,
    );
}

fn saati_yaz(saat: &gtk::Label, tarih: &gtk::Label) {
    if let Ok(t) = glib::DateTime::now_local() {
        saat.set_text(&metin::saat(t.hour() as u32, t.minute() as u32));
        tarih.set_text(&metin::tarih(
            t.day_of_week() as u32,
            t.day_of_month() as u32,
            t.month() as u32,
        ));
    }
}

/// Ana ekranın öne gelişi: ölçek 0.94 → 1, karartma 0.65 → 0 (prototipteki homeScale/dim).
fn one_gel(sahne: &Sahne) {
    let yay = yay::Yay::default();
    let olcek = Rc::new(RefCell::new(yay::Deger::new(0.94, 1.0)));
    let son = Rc::new(RefCell::new(None::<i64>));
    sahne.ayarla(0.94, 0.65);
    sahne.add_tick_callback(move |s, saat| {
        let simdi = saat.frame_time();
        let dt = son
            .borrow()
            .map_or(1.0 / 60.0, |o| (simdi - o) as f64 / 1e6);
        *son.borrow_mut() = Some(simdi);
        let mut o = olcek.borrow_mut();
        let durdu = yay.ilerlet(&mut o, dt, 0.0008);
        // Karartma ölçekle birlikte kalkar: 0.94'te 0.65, 1'de 0
        let karartma = ((1.0 - o.konum) / 0.06 * 0.65).max(0.0);
        s.ayarla(o.konum, karartma);
        if durdu {
            glib::ControlFlow::Break
        } else {
            glib::ControlFlow::Continue
        }
    });
}

fn katman_ayarla(pencere: &gtk::ApplicationWindow) -> bool {
    if !gtk4_layer_shell::is_supported() {
        eprintln!("PARDUSM-KABUK uyarı: compositor wlr-layer-shell sunmuyor; tam ekran pencere");
        pencere.fullscreen();
        return false;
    }
    pencere.init_layer_shell();
    pencere.set_namespace("pardusm-ana-ekran");
    // Uygulama pencereleri ana ekranın üstünde açılır
    pencere.set_layer(Layer::Bottom);
    for k in [Edge::Top, Edge::Bottom, Edge::Left, Edge::Right] {
        pencere.set_anchor(k, true);
    }
    // Arama kutusuna dokununca klavye alır
    pencere.set_keyboard_mode(KeyboardMode::OnDemand);
    true
}

fn kur(uyg: &gtk::Application) {
    if let Some(p) = uyg.active_window() {
        p.present();
        return;
    }
    let pencere = gtk::ApplicationWindow::builder()
        .application(uyg)
        .title("Pardus Mobil")
        .default_width(390)
        .default_height(844)
        .build();
    pencere.add_css_class("kabuk");
    let katman = katman_ayarla(&pencere);
    css_yukle(&WidgetExt::display(&pencere));

    let ana = gtk::Box::new(gtk::Orientation::Vertical, 0);
    ana.add_css_class("ana-ekran");

    let ust = gtk::Box::new(gtk::Orientation::Vertical, 10);
    ust.set_margin_top(110);
    let saat = gtk::Label::new(None);
    saat.add_css_class("saat");
    let tarih = gtk::Label::new(None);
    tarih.add_css_class("tarih");
    ust.append(&saat);
    ust.append(&tarih);
    ana.append(&ust);
    saati_yaz(&saat, &tarih);
    glib::timeout_add_seconds_local(5, move || {
        saati_yaz(&saat, &tarih);
        glib::ControlFlow::Continue
    });

    let arama = gtk::SearchEntry::new();
    arama.add_css_class("arama");
    arama.set_placeholder_text(Some("Uygulama ara"));
    arama.set_margin_start(24);
    arama.set_margin_end(24);
    arama.set_margin_top(40);
    arama.set_margin_bottom(24);
    ana.append(&arama);

    let izgara = gtk::FlowBox::new();
    izgara.add_css_class("izgara");
    izgara.set_min_children_per_line(4);
    izgara.set_max_children_per_line(4);
    izgara.set_homogeneous(true);
    izgara.set_selection_mode(gtk::SelectionMode::None);
    izgara.set_valign(gtk::Align::Start);
    izgara.set_margin_start(24);
    izgara.set_margin_end(24);
    izgara.set_margin_bottom(40);
    let kaydirma = gtk::ScrolledWindow::builder()
        .hscrollbar_policy(gtk::PolicyType::Never)
        .vexpand(true)
        .child(&izgara)
        .build();
    ana.append(&kaydirma);
    let bos = gtk::Label::new(Some("Eşleşen uygulama yok"));
    bos.add_css_class("bos");
    bos.set_visible(false);
    bos.set_margin_bottom(200);
    ana.append(&bos);

    let sahne = Sahne::new(&ana);
    pencere.set_child(Some(&sahne));

    // Uygulama listesi; kurulup kaldırıldıkça yenilenir
    let ogeler: Rc<RefCell<Vec<Rc<Oge>>>> = Rc::new(RefCell::new(Vec::new()));
    let sorgu = Rc::new(RefCell::new(String::new()));
    let doldur = {
        let (ogeler, izgara, pencere) = (ogeler.clone(), izgara.clone(), pencere.clone());
        move || {
            let tema = gtk::IconTheme::for_display(&WidgetExt::display(&pencere));
            izgara.remove_all();
            let yeni: Vec<Rc<Oge>> = uygulamalar().into_iter().map(Rc::new).collect();
            for o in &yeni {
                izgara.append(&simge(o, &tema, pencere.upcast_ref()));
            }
            *ogeler.borrow_mut() = yeni;
        }
    };
    doldur();
    let doldur = Rc::new(doldur);
    {
        let doldur = doldur.clone();
        gio::AppInfoMonitor::get().connect_changed(move |_| doldur());
    }
    {
        let (ogeler, sorgu) = (ogeler.clone(), sorgu.clone());
        izgara.set_filter_func(move |c| {
            let q = sorgu.borrow();
            let o = ogeler.borrow();
            usize::try_from(c.index())
                .ok()
                .and_then(|i| o.get(i))
                .is_none_or(|o| {
                    let alanlar: Vec<&str> = o.arama.iter().map(String::as_str).collect();
                    metin::eslesir(&q, &alanlar)
                })
        });
    }
    let eslesenler = {
        let (ogeler, sorgu) = (ogeler.clone(), sorgu.clone());
        move || -> Vec<Rc<Oge>> {
            let q = sorgu.borrow();
            ogeler
                .borrow()
                .iter()
                .filter(|o| {
                    let alanlar: Vec<&str> = o.arama.iter().map(String::as_str).collect();
                    metin::eslesir(&q, &alanlar)
                })
                .cloned()
                .collect()
        }
    };
    let eslesenler = Rc::new(eslesenler);
    {
        let (sorgu, izgara, bos, kaydirma, eslesenler) = (
            sorgu.clone(),
            izgara.clone(),
            bos.clone(),
            kaydirma.clone(),
            eslesenler.clone(),
        );
        arama.connect_search_changed(move |e| {
            *sorgu.borrow_mut() = e.text().to_string();
            izgara.invalidate_filter();
            let hic = eslesenler().is_empty();
            bos.set_visible(hic);
            kaydirma.set_visible(!hic);
        });
    }
    {
        let (pencere, eslesenler) = (pencere.clone(), eslesenler.clone());
        // Enter: ilk eşleşeni aç
        arama.connect_activate(move |e| {
            if let Some(o) = eslesenler().first() {
                ac(o, pencere.upcast_ref());
                e.set_text("");
            }
        });
    }
    arama.connect_stop_search(|e| e.set_text(""));

    {
        let s = sahne.clone();
        pencere.connect_map(move |_| one_gel(&s));
    }
    pencere.present();

    // Durum satırı (günlüğe): QEMU denetimi bunu okuyup ilk simgeye dokunur
    let (p, iz, og) = (pencere.clone(), izgara.clone(), ogeler.clone());
    glib::timeout_add_local_once(Duration::from_millis(1500), move || {
        let ilk = iz
            .child_at_index(0)
            .and_then(|c| c.compute_bounds(&p))
            .map(|b| {
                format!(
                    "{:.0},{:.0},{:.0},{:.0}",
                    b.x(),
                    b.y(),
                    b.width(),
                    b.height()
                )
            })
            .unwrap_or_else(|| "-".into());
        let ilk_ad = og
            .borrow()
            .first()
            .map(|o| o.kimlik.clone())
            .unwrap_or_else(|| "-".into());
        eprintln!(
            "PARDUSM-KABUK hazır: uygulama={} layer-shell={} ölçek={} pencere={}x{} ilk-simge={} ilk={}",
            og.borrow().len(),
            if katman { "evet" } else { "hayır" },
            p.scale_factor(),
            p.width(),
            p.height(),
            ilk,
            ilk_ad
        );
    });
}

fn main() -> glib::ExitCode {
    let uyg = gtk::Application::builder()
        .application_id(UYGULAMA_KIMLIGI)
        .build();
    uyg.connect_activate(kur);
    // Ana ekran hiçbir zaman kendiliğinden kapanmaz
    let _tut = uyg.hold();
    uyg.run()
}
