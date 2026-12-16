use adw::prelude::*;

use crate::i18n::{is_turkish_locale, tr};
use crate::pages::badged_info_row;
use crate::system;

pub fn build() -> adw::PreferencesPage {
    let page = adw::PreferencesPage::new();

    let info_group = adw::PreferencesGroup::builder()
        .title(tr("This phone"))
        .build();
    let info = system::collect_device_info(is_turkish_locale(), tr("Unknown"));
    info_group.add(&badged_info_row(
        tr("System"),
        &info.os_name,
        "computer-symbolic",
        "badge-teal",
    ));
    info_group.add(&badged_info_row(
        tr("Device"),
        &info.device_model,
        "system-run-symbolic",
        "badge-blue",
    ));
    info_group.add(&badged_info_row(
        tr("Kernel"),
        &info.kernel,
        "applications-system-symbolic",
        "badge-slate",
    ));
    info_group.add(&badged_info_row(
        tr("Memory"),
        &info.memory,
        "emblem-system-symbolic",
        "badge-green",
    ));
    info_group.add(&badged_info_row(
        tr("Storage"),
        &info.storage,
        "drive-harddisk-symbolic",
        "badge-amber",
    ));
    page.add(&info_group);

    page.add(&build_emergency_card_group());

    let disclaimer = adw::PreferencesGroup::builder()
        .description(tr(
            "Pardus Mobile is an independent community project built on Pardus 25; it is not an official product of TÜBİTAK ULAKBİM.",
        ))
        .build();
    page.add(&disclaimer);
    page
}

fn build_emergency_card_group() -> adw::PreferencesGroup {
    let current = system::load_emergency_info();
    let group = adw::PreferencesGroup::builder()
        .title(tr("Emergency & Medical Card"))
        .description(tr(
            "Shown on the lock screen (112) without unlocking the device.",
        ))
        .build();

    let name_row = adw::EntryRow::builder()
        .title(tr("Full name"))
        .text(&current.full_name)
        .build();
    let blood_row = adw::EntryRow::builder()
        .title(tr("Blood type (e.g. A Rh+)"))
        .text(&current.blood_type)
        .build();
    let allergies_row = adw::EntryRow::builder()
        .title(tr("Allergies"))
        .text(&current.allergies)
        .build();
    let meds_row = adw::EntryRow::builder()
        .title(tr("Medications"))
        .text(&current.medications)
        .build();
    let notes_row = adw::EntryRow::builder()
        .title(tr("Medical notes"))
        .text(&current.notes)
        .build();
    let contact_name_row = adw::EntryRow::builder()
        .title(tr("Emergency contact name"))
        .text(&current.contact_name)
        .build();
    let contact_phone_row = adw::EntryRow::builder()
        .title(tr("Emergency contact phone"))
        .text(&current.contact_phone)
        .build();

    let status_lbl = gtk::Label::builder()
        .wrap(true)
        .xalign(0.0)
        .margin_top(6)
        .build();
    let save_btn = crate::pages::pill_button(tr("Save medical card"), false);

    group.add(&name_row);
    group.add(&blood_row);
    group.add(&allergies_row);
    group.add(&meds_row);
    group.add(&notes_row);
    group.add(&contact_name_row);
    group.add(&contact_phone_row);
    group.add(&status_lbl);
    group.add(&save_btn);

    save_btn.connect_clicked(move |_| {
        let updated = system::EmergencyInfo {
            full_name: name_row.text().to_string(),
            blood_type: blood_row.text().to_string(),
            allergies: allergies_row.text().to_string(),
            medications: meds_row.text().to_string(),
            notes: notes_row.text().to_string(),
            contact_name: contact_name_row.text().to_string(),
            contact_phone: contact_phone_row.text().to_string(),
        };
        match system::save_emergency_info(&updated) {
            Ok(()) => {
                status_lbl.set_label(tr("Medical card saved to lock screen."));
                status_lbl.remove_css_class("error");
                status_lbl.add_css_class("success");
            }
            Err(err) => {
                status_lbl.set_label(&err);
                status_lbl.remove_css_class("success");
                status_lbl.add_css_class("error");
            }
        }
    });

    group
}
