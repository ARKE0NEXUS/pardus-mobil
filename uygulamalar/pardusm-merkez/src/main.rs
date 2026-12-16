//! Pardus Mobile Center
//! Phone-first device control & diagnostics hub: system info, emergency medical card,
//! security posture, firewall/auto-updates, LUKS management, USB network, and diagnostics.
//! License: GPL-3.0-or-later

mod i18n;
mod pages;
mod system;

use adw::prelude::*;
use gtk::{gdk, gio, glib};

use crate::i18n::tr;

const APP_ID: &str = "tr.org.pardus.mobil.Merkez";

const LIGHT_THEME_CSS: &str = r#"
@define-color accent_bg_color #0284C7;
@define-color accent_fg_color #FFFFFF;
@define-color accent_color #0369A1;
@define-color window_bg_color #F6F7F9;
@define-color window_fg_color #0F172A;
@define-color view_bg_color #FFFFFF;
@define-color view_fg_color #0F172A;
@define-color card_bg_color #FFFFFF;
@define-color card_fg_color #0F172A;
@define-color headerbar_bg_color #F6F7F9;
@define-color headerbar_fg_color #0F172A;

window, .background {
    background-color: #F6F7F9;
}
headerbar {
    background-color: #F6F7F9;
    border-bottom: none;
    box-shadow: none;
}
preferencesgroup box.card, list.boxed-list, .card {
    border-radius: 14px;
    border: 1px solid rgba(15, 23, 42, 0.06);
    box-shadow: 0 2px 10px rgba(15, 23, 42, 0.025);
}
viewswitcherbar actionbar {
    background-color: #FFFFFF;
    border-top: 1px solid rgba(15, 23, 42, 0.08);
}
switch:checked {
    background-color: #0284C7;
}
button.pill {
    border-radius: 12px;
    font-weight: 600;
}
.row-badge {
    border-radius: 8px;
    color: #FFFFFF;
    padding: 5px;
}
.badge-teal { background-color: #0284C7; }
.badge-blue { background-color: #0D9488; }
.badge-green { background-color: #22C55E; }
.badge-amber { background-color: #F59E0B; }
.badge-coral { background-color: #EF4444; }
.badge-slate { background-color: #64748B; }
row.success {
    background-color: rgba(19, 158, 84, 0.08);
}
row.warning {
    background-color: rgba(222, 131, 30, 0.10);
}
"#;

const DARK_THEME_CSS: &str = r#"
@define-color accent_bg_color #289AA5;
@define-color accent_fg_color #FFFFFF;
@define-color accent_color #5CC6D0;

preferencesgroup box.card, list.boxed-list, .card {
    border-radius: 16px;
}
switch:checked {
    background-color: #289AA5;
}
button.pill {
    border-radius: 999px;
    font-weight: 600;
}
.row-badge {
    border-radius: 9px;
    color: #FFFFFF;
    padding: 5px;
}
.badge-teal { background-color: #179BA6; }
.badge-blue { background-color: #3688EC; }
.badge-green { background-color: #22B266; }
.badge-amber { background-color: #EB9331; }
.badge-coral { background-color: #E55A4E; }
.badge-slate { background-color: #657D8A; }
"#;

fn load_theme_css(provider: &gtk::CssProvider, is_dark: bool) {
    provider.load_from_string(if is_dark {
        DARK_THEME_CSS
    } else {
        LIGHT_THEME_CSS
    });
}

fn apply_branding_theme() {
    let style = adw::StyleManager::default();
    let prefer_dark = gio::SettingsSchemaSource::default()
        .and_then(|src| src.lookup("org.gnome.desktop.interface", true))
        .is_some_and(|_| {
            gio::Settings::new("org.gnome.desktop.interface").string("color-scheme")
                == "prefer-dark"
        });
    style.set_color_scheme(if prefer_dark {
        adw::ColorScheme::PreferDark
    } else {
        adw::ColorScheme::ForceLight
    });

    if let Some(display) = gdk::Display::default() {
        let provider = gtk::CssProvider::new();
        load_theme_css(&provider, style.is_dark());
        gtk::style_context_add_provider_for_display(
            &display,
            &provider,
            gtk::STYLE_PROVIDER_PRIORITY_APPLICATION,
        );
        let p = provider.clone();
        style.connect_dark_notify(move |mgr| {
            load_theme_css(&p, mgr.is_dark());
        });
    }
}

fn main() -> glib::ExitCode {
    let app = adw::Application::builder().application_id(APP_ID).build();
    app.connect_activate(build_window);
    app.run()
}

fn build_window(app: &adw::Application) {
    if let Some(existing) = app.active_window() {
        existing.present();
        return;
    }

    apply_branding_theme();

    let stack = adw::ViewStack::new();
    stack.add_titled_with_icon(
        &pages::system_page::build(),
        Some("system"),
        tr("System"),
        "computer-symbolic",
    );
    stack.add_titled_with_icon(
        &pages::security_page::build(),
        Some("security"),
        tr("Security"),
        "security-high-symbolic",
    );
    stack.add_titled_with_icon(
        &pages::updates_page::build(),
        Some("updates"),
        tr("Updates"),
        "software-update-available-symbolic",
    );
    stack.add_titled_with_icon(
        &pages::connectivity_page::build(),
        Some("connection"),
        tr("Connection"),
        "network-wired-symbolic",
    );
    stack.add_titled_with_icon(
        &pages::diagnostics_page::build(),
        Some("diagnostics"),
        tr("Diagnostics"),
        "preferences-system-symbolic",
    );

    if system::is_default_password_active()
        || (!system::is_disk_key_rotated() && system::detect_encrypted_root().is_some())
    {
        stack.set_visible_child_name("security");
    }

    let switcher_bar = adw::ViewSwitcherBar::builder()
        .stack(&stack)
        .reveal(true)
        .build();
    let header_bar = adw::HeaderBar::builder()
        .title_widget(&adw::WindowTitle::new(tr("Pardus Center"), ""))
        .build();

    let toolbar = adw::ToolbarView::new();
    toolbar.add_top_bar(&header_bar);
    toolbar.set_content(Some(&stack));
    toolbar.add_bottom_bar(&switcher_bar);

    let window = adw::ApplicationWindow::builder()
        .application(app)
        .title(tr("Pardus Mobile Center"))
        .default_width(360)
        .default_height(720)
        .width_request(360)
        .content(&toolbar)
        .build();
    window.present();
}
