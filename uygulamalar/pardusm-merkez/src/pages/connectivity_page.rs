use adw::prelude::*;

use crate::i18n::{is_turkish_locale, tr};
use crate::pages::badged_info_row;
use crate::system;

pub fn build() -> adw::PreferencesPage {
    let page = adw::PreferencesPage::new();
    let group = adw::PreferencesGroup::builder()
        .title(tr("USB network"))
        .description(tr(
            "Assigns an address to your computer when connected over a USB cable.",
        ))
        .build();

    let status_text = match system::usb_network_address() {
        Some(addr) if is_turkish_locale() => format!("Bağlı, telefonun adresi {addr}"),
        Some(addr) => format!("Connected, phone address {addr}"),
        None => tr("Not connected").to_string(),
    };
    group.add(&badged_info_row(
        tr("Status"),
        &status_text,
        "network-wired-symbolic",
        "badge-teal",
    ));

    group.add(&badged_info_row(
        tr("SSH access"),
        if system::is_ssh_installed() {
            tr("Installed. From PC run: ssh pardus@172.16.42.1 (USB interface only)")
        } else {
            tr("Not installed. Run: sudo apt install openssh-server")
        },
        "channel-secure-symbolic",
        "badge-slate",
    ));

    page.add(&group);
    page
}
