pub mod connectivity_page;
pub mod diagnostics_page;
pub mod security_page;
pub mod system_page;
pub mod updates_page;

use adw::prelude::*;
use gtk::glib;

use crate::i18n::tr;
use crate::system;

/// Builds a squircle iOS-Settings-style colored icon badge for PreferencesRow prefixes.
pub fn icon_badge(icon_name: &str, badge_class: &str) -> gtk::Box {
    let icon = gtk::Image::builder()
        .icon_name(icon_name)
        .pixel_size(16)
        .halign(gtk::Align::Center)
        .valign(gtk::Align::Center)
        .hexpand(true)
        .vexpand(true)
        .build();
    let frame = gtk::Box::builder()
        .width_request(30)
        .height_request(30)
        .valign(gtk::Align::Center)
        .halign(gtk::Align::Center)
        .build();
    frame.add_css_class("row-badge");
    frame.add_css_class(badge_class);
    frame.append(&icon);
    frame
}

/// Builds a copyable read-only property row.
pub fn info_row(title: &str, value: &str) -> adw::ActionRow {
    let row = adw::ActionRow::builder()
        .title(title)
        .subtitle(value)
        .subtitle_selectable(true)
        .build();
    row.add_css_class("property");
    row
}

/// Builds a copyable property row prefixed with a colored squircle badge.
pub fn badged_info_row(
    title: &str,
    value: &str,
    icon_name: &str,
    badge_class: &str,
) -> adw::ActionRow {
    let row = info_row(title, value);
    row.add_prefix(&icon_badge(icon_name, badge_class));
    row
}

/// Builds a right-aligned action button with optional accent styling.
pub fn pill_button(label: &str, suggested: bool) -> gtk::Button {
    let button = gtk::Button::builder()
        .label(label)
        .halign(gtk::Align::End)
        .margin_top(6)
        .build();
    if suggested {
        button.add_css_class("suggested-action");
    }
    button
}

/// Binds an `adw::SwitchRow` to a privileged helper toggle via `pkexec`.
/// Reverts UI state and displays the error if authentication fails or is cancelled.
pub fn bind_privileged_switch(
    row: &adw::SwitchRow,
    enable_action: &'static str,
    disable_action: &'static str,
    probe: fn() -> bool,
) {
    row.set_active(probe());
    let reverting = std::rc::Rc::new(std::cell::Cell::new(false));
    let default_subtitle = row.subtitle().map(|s| s.to_string()).unwrap_or_default();

    row.connect_active_notify(move |row| {
        if reverting.get() {
            return;
        }
        let action = if row.is_active() {
            enable_action
        } else {
            disable_action
        };
        row.set_sensitive(false);
        let row = row.clone();
        let reverting = reverting.clone();
        let default_subtitle = default_subtitle.clone();

        glib::spawn_future_local(async move {
            let result =
                gtk::gio::spawn_blocking(move || system::run_privileged_action(action)).await;
            let error_msg = match result {
                Ok(Ok(())) => None,
                Ok(Err(e)) => Some(e),
                Err(_) => Some(tr("Update failed.").to_string()),
            };
            let actual = probe();
            if actual != row.is_active() {
                reverting.set(true);
                row.set_active(actual);
                reverting.set(false);
            }
            match error_msg {
                Some(err) => row.set_subtitle(&format!("{}{err}", tr("Failed to update: "))),
                None => row.set_subtitle(&default_subtitle),
            }
            row.set_sensitive(true);
        });
    });
}
