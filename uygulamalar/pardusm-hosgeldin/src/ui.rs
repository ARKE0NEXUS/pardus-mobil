//! GTK4 / libadwaita onboarding carousel UI.

use std::cell::RefCell;
use std::path::Path;
use std::rc::Rc;

use adw::prelude::*;
use gtk::glib;

use crate::i18n::tr;
use crate::logic;
use crate::system;

fn pill_button(label: &str, suggested: bool, on_click: impl Fn() + 'static) -> gtk::Button {
    let btn = gtk::Button::builder()
        .label(label)
        .halign(gtk::Align::Center)
        .build();
    btn.add_css_class("pill");
    if suggested {
        btn.add_css_class("suggested-action");
    }
    btn.connect_clicked(move |_| on_click());
    btn
}

fn status_page(
    icon: &str,
    title: &str,
    description: &str,
    child: Option<&gtk::Widget>,
) -> adw::StatusPage {
    let page = adw::StatusPage::builder()
        .icon_name(icon)
        .title(title)
        .description(description)
        .hexpand(true)
        .vexpand(true)
        .build();
    if let Some(widget) = child {
        page.set_child(Some(widget));
    }
    page
}

fn welcome_page() -> adw::StatusPage {
    let icon = system::first_available_icon(&[
        "distributor-logo-pardus",
        "pardus",
        "pardus-about",
        "start-here",
        "phone-symbolic",
    ]);
    status_page(
        icon,
        tr("Welcome to Pardus Mobile"),
        &format!(
            "{}\n{}",
            system::base_package_version(),
            tr("Let's prepare your phone in a few simple steps.")
        ),
        None,
    )
}

fn connectivity_page() -> adw::StatusPage {
    let container = gtk::Box::new(gtk::Orientation::Vertical, 12);
    container.append(&pill_button(tr("Wi-Fi Settings"), true, || {
        system::open_settings_panel(&["wifi"]);
    }));
    container.append(&pill_button(tr("Mobile Network"), false, || {
        system::open_settings_panel(&["wwan"]);
    }));
    status_page(
        "network-wireless-symbolic",
        tr("Connect to the Internet"),
        tr("Connect to Wi-Fi or mobile data to install applications and updates."),
        Some(container.upcast_ref()),
    )
}

fn appearance_page() -> adw::StatusPage {
    let group = adw::PreferencesGroup::new();
    let dark_row = adw::SwitchRow::builder()
        .title(tr("Dark theme"))
        .subtitle(tr("Comfortable for eyes and saves battery"))
        .build();
    let large_text_row = adw::SwitchRow::builder()
        .title(tr("Large text"))
        .subtitle(tr("Scales text by 25%"))
        .build();

    match system::gsettings_if_present(system::INTERFACE_SCHEMA) {
        Some(settings) => {
            dark_row.set_active(settings.string("color-scheme") == "prefer-dark");
            let s = settings.clone();
            dark_row.connect_active_notify(move |row| {
                let val = if row.is_active() {
                    "prefer-dark"
                } else {
                    "default"
                };
                if let Err(err) = s.set_string("color-scheme", val) {
                    eprintln!("pardusm-hosgeldin: failed to set theme: {err}");
                }
            });

            large_text_row.set_active(settings.double("text-scaling-factor") > 1.0);
            large_text_row.connect_active_notify(move |row| {
                let val = if row.is_active() { 1.25 } else { 1.0 };
                if let Err(err) = settings.set_double("text-scaling-factor", val) {
                    eprintln!("pardusm-hosgeldin: failed to set text scaling: {err}");
                }
            });
        }
        None => {
            dark_row.set_sensitive(false);
            large_text_row.set_sensitive(false);
        }
    }

    group.add(&dark_row);
    group.add(&large_text_row);
    status_page(
        "preferences-desktop-appearance-symbolic",
        tr("Appearance"),
        tr("You can change these later from Settings."),
        Some(group.upcast_ref()),
    )
}

fn security_page() -> (adw::StatusPage, gtk::Label) {
    let container = gtk::Box::new(gtk::Orientation::Vertical, 12);
    if Path::new(system::CENTER_BIN).exists() {
        container.append(&pill_button(tr("Set numeric PIN"), true, || {
            system::spawn_detached(system::CENTER_BIN, &[]);
        }));
        container.append(&pill_button(tr("Alphanumeric password"), false, || {
            system::open_settings_panel(&["system", "users"]);
        }));
    } else {
        container.append(&pill_button(tr("Change password"), true, || {
            system::open_settings_panel(&["system", "users"]);
        }));
    }
    let status_lbl = gtk::Label::builder()
        .wrap(true)
        .justify(gtk::Justification::Center)
        .build();
    container.append(&status_lbl);

    let page = status_page(
        "channel-secure-symbolic",
        tr("Change Your Password"),
        tr(
            "Your phone ships with a publicly known default password that can unlock the device and run admin tasks. A 6-12 digit PIN is recommended.",
        ),
        Some(container.upcast_ref()),
    );
    (page, status_lbl)
}

fn disk_encryption_page() -> (adw::StatusPage, gtk::Label) {
    let container = gtk::Box::new(gtk::Orientation::Vertical, 12);
    container.append(&pill_button(tr("Open Pardus Mobile Center"), true, || {
        system::spawn_detached(system::CENTER_BIN, &[]);
    }));
    let status_lbl = gtk::Label::builder()
        .wrap(true)
        .justify(gtk::Justification::Center)
        .build();
    container.append(&status_lbl);

    let page = status_page(
        "drive-harddisk-symbolic",
        tr("Disk Encryption"),
        tr(
            "Your phone's disk is encrypted. All Pardus Mobile images share an initial volume key: rotate the key from Center's Security section (takes a few minutes), then change the boot disk passphrase. You can also do this later.",
        ),
        Some(container.upcast_ref()),
    );
    (page, status_lbl)
}

fn finish_page() -> adw::StatusPage {
    status_page(
        "emblem-ok-symbolic",
        tr("You Are Ready"),
        tr("You can now start using Pardus Mobile. You can reopen this guide anytime from the application list."),
        None,
    )
}

pub struct WelcomeWindow {
    pub window: adw::ApplicationWindow,
    carousel: adw::Carousel,
    back_btn: gtk::Button,
    next_btn: gtk::Button,
    security_step: adw::StatusPage,
    password_status: gtk::Label,
    disk_status: Option<gtk::Label>,
}

pub fn ensure_window(
    app: &adw::Application,
    slot: &Rc<RefCell<Option<Rc<WelcomeWindow>>>>,
) -> Rc<WelcomeWindow> {
    if let Some(win) = slot.borrow().as_ref() {
        return win.clone();
    }
    let win = WelcomeWindow::build(app);
    *slot.borrow_mut() = Some(win.clone());
    win
}

impl WelcomeWindow {
    fn build(app: &adw::Application) -> Rc<Self> {
        let carousel = adw::Carousel::builder()
            .hexpand(true)
            .vexpand(true)
            .allow_scroll_wheel(true)
            .build();
        let (security_step, password_status) = security_page();
        carousel.append(&welcome_page());
        carousel.append(&connectivity_page());
        carousel.append(&appearance_page());
        carousel.append(&security_step);
        let disk_status = if system::is_encrypted_root() && Path::new(system::CENTER_BIN).exists() {
            let (page, lbl) = disk_encryption_page();
            carousel.append(&page);
            Some(lbl)
        } else {
            None
        };
        carousel.append(&finish_page());

        let back_btn = gtk::Button::with_label(tr("Back"));
        let next_btn = gtk::Button::with_label(tr("Next"));
        next_btn.add_css_class("suggested-action");

        let nav_bar = gtk::CenterBox::builder()
            .margin_start(12)
            .margin_end(12)
            .margin_top(6)
            .margin_bottom(12)
            .build();
        nav_bar.set_start_widget(Some(&back_btn));
        nav_bar.set_center_widget(Some(
            &adw::CarouselIndicatorDots::builder()
                .carousel(&carousel)
                .build(),
        ));
        nav_bar.set_end_widget(Some(&next_btn));

        let body = gtk::Box::new(gtk::Orientation::Vertical, 0);
        body.append(&carousel);
        body.append(&nav_bar);

        let toolbar = adw::ToolbarView::new();
        toolbar.add_top_bar(&adw::HeaderBar::builder().show_title(false).build());
        toolbar.set_content(Some(&body));

        let window = adw::ApplicationWindow::builder()
            .application(app)
            .title(tr("Welcome"))
            .default_width(360)
            .default_height(720)
            .content(&toolbar)
            .build();
        window.connect_close_request(|_| {
            system::mark_seen();
            glib::Propagation::Proceed
        });

        let ui = Rc::new(Self {
            window,
            carousel,
            back_btn,
            next_btn,
            security_step,
            password_status,
            disk_status,
        });

        let r = ui.clone();
        ui.carousel
            .connect_page_changed(move |_, idx| r.on_page_changed(idx));
        let r = ui.clone();
        ui.back_btn.connect_clicked(move |_| r.step(-1));
        let r = ui.clone();
        ui.next_btn.connect_clicked(move |_| r.step(1));

        ui.refresh_security_status();
        let weak = Rc::downgrade(&ui);
        glib::timeout_add_seconds_local(2, move || match weak.upgrade() {
            Some(inst) => {
                inst.refresh_security_status();
                glib::ControlFlow::Continue
            }
            None => glib::ControlFlow::Break,
        });
        ui
    }

    fn current_index(&self) -> u32 {
        self.carousel.position().round().max(0.0) as u32
    }

    pub fn jump_to_password(&self) {
        self.carousel.scroll_to(&self.security_step, false);
    }

    fn step(&self, delta: i32) {
        let cur = self.current_index();
        let default_pw = system::is_default_password_active();
        if delta > 0 && logic::is_next_blocked(cur, default_pw) {
            return;
        }
        let mut target = cur as i32 + delta;
        if delta > 0 && default_pw && target > logic::SECURITY_PAGE_INDEX as i32 {
            target = logic::SECURITY_PAGE_INDEX as i32;
        }
        if target >= self.carousel.n_pages() as i32 {
            system::mark_seen();
            if let Some(app) = self.window.application() {
                app.quit();
            }
        } else if target >= 0 {
            self.carousel
                .scroll_to(&self.carousel.nth_page(target as u32), true);
        }
    }

    fn on_page_changed(&self, index: u32) {
        let is_last = index + 1 == self.carousel.n_pages();
        self.back_btn.set_sensitive(index > 0);
        self.next_btn
            .set_label(if is_last { tr("Start") } else { tr("Next") });
        let blocked = logic::is_next_blocked(index, system::is_default_password_active());
        self.next_btn.set_sensitive(!blocked);
        self.carousel.set_interactive(!blocked);
        if blocked && index > logic::SECURITY_PAGE_INDEX {
            self.jump_to_password();
        }
    }

    fn refresh_security_status(&self) {
        if let Some(lbl) = &self.disk_status {
            let (text, rm_cls, add_cls) =
                logic::disk_status_presentation(system::is_disk_key_rotated());
            lbl.set_label(text);
            lbl.remove_css_class(rm_cls);
            lbl.add_css_class(add_cls);
        }
        if system::is_default_password_active() {
            self.password_status.set_label(tr(
                "The default password is still active. Change your password to continue.",
            ));
            self.password_status.remove_css_class("success");
            self.password_status.add_css_class("warning");
        } else {
            self.password_status
                .set_label(tr("Your password has been updated."));
            self.password_status.remove_css_class("warning");
            self.password_status.add_css_class("success");
        }
        self.on_page_changed(self.current_index());
    }
}
