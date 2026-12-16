//! Pardus Mobile Center
//! Phone-first device control & diagnostics hub: system info, emergency medical card,
//! security posture, firewall/auto-updates, LUKS management, USB network, and diagnostics.
//! License: GPL-3.0-or-later

mod i18n;
mod pages;
mod system;

use adw::prelude::*;
use gtk::glib;

use crate::i18n::tr;

const APP_ID: &str = "tr.org.pardus.mobil.Merkez";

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
        "utilities-system-monitor-symbolic",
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
        .title_widget(&adw::WindowTitle::new(tr("Pardus Mobile Center"), ""))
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
