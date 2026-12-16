use adw::prelude::*;
use gtk::glib;

use crate::i18n::{is_turkish_locale, tr};
use crate::pages::info_row;
use crate::system;

pub fn build() -> adw::PreferencesPage {
    let page = adw::PreferencesPage::new();
    let group = adw::PreferencesGroup::builder()
        .title(tr("Updates"))
        .description(tr(
            "Automatically installs Pardus security updates while charging on Wi-Fi.",
        ))
        .build();

    let last = system::last_auto_update().unwrap_or_else(|| tr("Not run yet").to_string());
    group.add(&info_row(tr("Last automatic update check"), &last));

    let pending_row = info_row(tr("Pending updates"), tr("Checking…"));
    group.add(&pending_row);
    {
        let pending_row = pending_row.clone();
        glib::spawn_future_local(async move {
            let count = gtk::gio::spawn_blocking(system::pending_updates_count)
                .await
                .ok()
                .flatten();
            pending_row.set_subtitle(&match count {
                Some(0) => tr("System is up to date").to_string(),
                Some(n) if is_turkish_locale() => format!("{n} paket güncellenebilir"),
                Some(n) => format!("{n} packages upgradable"),
                None => tr("Could not check").to_string(),
            });
        });
    }

    let open_software = adw::ActionRow::builder()
        .title(tr("Open in Software"))
        .subtitle(tr("Install all updates via GNOME Software"))
        .activatable(true)
        .build();
    open_software.add_suffix(&gtk::Image::from_icon_name("go-next-symbolic"));
    open_software.connect_activated(|_| {
        let _ = std::process::Command::new("gnome-software")
            .arg("--mode=updates")
            .spawn();
    });
    group.add(&open_software);
    page.add(&group);
    page
}
