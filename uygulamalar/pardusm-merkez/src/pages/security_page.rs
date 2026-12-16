use adw::prelude::*;
use gtk::glib;

use crate::i18n::{is_turkish_locale, tr};
use crate::pages::{badged_info_row, bind_privileged_switch, icon_badge, pill_button};
use crate::system;

pub fn build() -> adw::PreferencesPage {
    let page = adw::PreferencesPage::new();
    page.add(&build_posture_group());
    page.add(&build_protection_group());
    page.add(&build_password_status_group());
    page.add(&build_pin_group());
    if let Some(disk_group) = build_disk_group() {
        page.add(&disk_group);
    }
    page
}

fn build_posture_group() -> adw::PreferencesGroup {
    let posture = system::current_security_posture();
    let score = if is_turkish_locale() {
        format!(
            "{}/{} güvenlik denetimi geçti",
            posture.passed, posture.total
        )
    } else {
        format!(
            "{}/{} security checks passed",
            posture.passed, posture.total
        )
    };
    let group = adw::PreferencesGroup::builder()
        .title(tr("Security posture"))
        .description(tr("Overall device protection readiness"))
        .build();
    let row = if posture.passed == posture.total {
        badged_info_row(
            &score,
            tr("Protection"),
            "emblem-ok-symbolic",
            "badge-green",
        )
    } else {
        badged_info_row(
            &score,
            tr("Protection"),
            "emblem-important-symbolic",
            "badge-amber",
        )
    };
    if posture.passed == posture.total {
        row.add_css_class("success");
    } else {
        row.add_css_class("warning");
    }
    group.add(&row);
    group
}

fn build_protection_group() -> adw::PreferencesGroup {
    let group = adw::PreferencesGroup::builder()
        .title(tr("Protection"))
        .build();

    let firewall_row = adw::SwitchRow::builder()
        .title(tr("Firewall"))
        .subtitle(tr(
            "Blocks incoming connections from outside. Internet access, calls, and tethering remain unaffected.",
        ))
        .build();
    firewall_row.add_prefix(&icon_badge("security-high-symbolic", "badge-green"));
    bind_privileged_switch(
        &firewall_row,
        "firewall-enable",
        "firewall-disable",
        system::is_firewall_enabled,
    );
    group.add(&firewall_row);

    let updates_row = adw::SwitchRow::builder()
        .title(tr("Automatic security updates"))
        .subtitle(tr(
            "Automatically installs Pardus security updates while charging on Wi-Fi.",
        ))
        .build();
    updates_row.add_prefix(&icon_badge(
        "software-update-available-symbolic",
        "badge-teal",
    ));
    bind_privileged_switch(
        &updates_row,
        "auto-updates-enable",
        "auto-updates-disable",
        system::is_auto_update_enabled,
    );
    group.add(&updates_row);
    group
}

fn build_password_status_group() -> adw::PreferencesGroup {
    let group = adw::PreferencesGroup::builder()
        .title(tr("Password"))
        .build();
    let row = if system::is_default_password_active() {
        let r = badged_info_row(
            tr("Using default password"),
            tr("Replace the well-known 147147 default password with a custom PIN below."),
            "dialog-password-symbolic",
            "badge-coral",
        );
        r.add_css_class("warning");
        r
    } else {
        badged_info_row(
            tr("Custom password set"),
            tr("Default password is no longer active."),
            "dialog-password-symbolic",
            "badge-blue",
        )
    };
    group.add(&row);
    group
}

fn build_pin_group() -> adw::PreferencesGroup {
    let group = adw::PreferencesGroup::builder()
        .title(tr("Lock screen PIN"))
        .description(tr(
            "6-12 digits. Your current password is requested before applying.",
        ))
        .build();
    let new_pin = adw::PasswordEntryRow::builder()
        .title(tr("New PIN"))
        .input_purpose(gtk::InputPurpose::Pin)
        .build();
    let confirm_pin = adw::PasswordEntryRow::builder()
        .title(tr("Confirm new PIN"))
        .input_purpose(gtk::InputPurpose::Pin)
        .build();
    let status = gtk::Label::builder()
        .wrap(true)
        .xalign(0.0)
        .margin_top(6)
        .build();
    let apply_btn = pill_button(tr("Change PIN"), true);

    group.add(&new_pin);
    group.add(&confirm_pin);
    group.add(&status);
    group.add(&apply_btn);

    apply_btn.connect_clicked(move |btn| {
        let pin = new_pin.text().to_string();
        if pin != confirm_pin.text().as_str() {
            status.set_label(tr("PINs do not match."));
            return;
        }
        if let Err(err) = system::validate_pin(&pin) {
            status.set_label(err);
            return;
        }
        btn.set_sensitive(false);
        status.set_label(tr("Waiting for authentication…"));
        let btn = btn.clone();
        let status = status.clone();
        let new_pin = new_pin.clone();
        let confirm_pin = confirm_pin.clone();

        glib::spawn_future_local(async move {
            let res = gtk::gio::spawn_blocking(move || system::set_user_pin(pin)).await;
            match res {
                Ok(Ok(())) => {
                    status.set_label(tr("PIN updated. Use the new PIN on the lock screen."));
                    new_pin.set_text("");
                    confirm_pin.set_text("");
                }
                Ok(Err(e)) => status.set_label(&format!("{}{e}", tr("Failed to update: "))),
                Err(_) => status.set_label(tr("Update failed.")),
            }
            btn.set_sensitive(true);
        });
    });
    group
}

fn build_disk_group() -> Option<adw::PreferencesGroup> {
    let root = system::detect_encrypted_root()?;
    let desc = if is_turkish_locale() {
        format!(
            "Kök dosya sistemi şifreli ({}). Disk parolası açılışta sorulur; kilit ekranı PIN'inden ayrıdır.",
            root.device
        )
    } else {
        format!(
            "Root filesystem is encrypted ({}). Disk passphrase is asked at boot and is separate from your lock-screen PIN.",
            root.device
        )
    };
    let group = adw::PreferencesGroup::builder()
        .title(tr("Disk encryption"))
        .description(desc)
        .build();

    let key_row = if system::is_disk_key_rotated() {
        badged_info_row(
            tr("Volume key"),
            tr("Unique to this device (rotated)."),
            "drive-harddisk-symbolic",
            "badge-green",
        )
    } else {
        badged_info_row(
            tr("Default volume key active"),
            tr(
                "All Pardus Mobile images ship with the same master volume key; changing the passphrase alone is not enough. Rotate the volume key first (takes a few minutes; keep power connected).",
            ),
            "drive-harddisk-symbolic",
            "badge-amber",
        )
    };
    group.add(&key_row);

    let current_pw = adw::PasswordEntryRow::builder()
        .title(tr("Current disk passphrase"))
        .build();
    let rotate_btn = pill_button(tr("Rotate volume key"), !system::is_disk_key_rotated());
    let next_pw = adw::PasswordEntryRow::builder()
        .title(tr("New disk passphrase"))
        .build();
    let repeat_pw = adw::PasswordEntryRow::builder()
        .title(tr("Confirm disk passphrase"))
        .build();
    let change_btn = pill_button(tr("Change disk passphrase"), false);
    let status = gtk::Label::builder()
        .wrap(true)
        .xalign(0.0)
        .margin_top(6)
        .build();

    group.add(&current_pw);
    group.add(&rotate_btn);
    group.add(&next_pw);
    group.add(&repeat_pw);
    group.add(&change_btn);
    group.add(&status);

    {
        let (current_pw, status, key_row, change_btn) = (
            current_pw.clone(),
            status.clone(),
            key_row.clone(),
            change_btn.clone(),
        );
        rotate_btn.connect_clicked(move |btn| {
            let pw = current_pw.text().to_string();
            if pw.is_empty() {
                status.set_label(tr("Enter the current disk passphrase first."));
                return;
            }
            btn.set_sensitive(false);
            change_btn.set_sensitive(false);
            status.set_label(tr("Rotating volume key… Do not power off the phone."));
            let (btn, change_btn, status, key_row) = (
                btn.clone(),
                change_btn.clone(),
                status.clone(),
                key_row.clone(),
            );
            glib::spawn_future_local(async move {
                let res = gtk::gio::spawn_blocking(move || system::rotate_disk_key(pw)).await;
                match res {
                    Ok(Ok(())) => {
                        status.set_label(tr(
                            "Volume key rotated. Now set a custom disk passphrase below.",
                        ));
                        key_row.set_title(tr("Volume key"));
                        key_row.set_subtitle(tr("Unique to this device (rotated)."));
                    }
                    Ok(Err(e)) => status.set_label(&format!("{}{e}", tr("Rotation failed."),)),
                    Err(_) => status.set_label(tr("Rotation failed.")),
                }
                btn.set_sensitive(true);
                change_btn.set_sensitive(true);
            });
        });
    }

    change_btn.connect_clicked(move |btn| {
        let cur = current_pw.text().to_string();
        let next = next_pw.text().to_string();
        if cur.is_empty() {
            status.set_label(tr("Enter the current disk passphrase first."));
            return;
        }
        if next != repeat_pw.text().as_str() {
            status.set_label(tr("New passphrases do not match."));
            return;
        }
        if let Err(err) = system::validate_disk_passphrase(&next) {
            status.set_label(err);
            return;
        }
        btn.set_sensitive(false);
        rotate_btn.set_sensitive(false);
        status.set_label(tr("Waiting for authentication…"));
        let (btn, rotate_btn, status, current_pw, next_pw, repeat_pw) = (
            btn.clone(),
            rotate_btn.clone(),
            status.clone(),
            current_pw.clone(),
            next_pw.clone(),
            repeat_pw.clone(),
        );
        glib::spawn_future_local(async move {
            let res =
                gtk::gio::spawn_blocking(move || system::change_disk_passphrase(cur, next)).await;
            match res {
                Ok(Ok(())) => {
                    status.set_label(tr(
                        "Disk passphrase updated. Use the new passphrase at boot.",
                    ));
                    for row in [&current_pw, &next_pw, &repeat_pw] {
                        row.set_text("");
                    }
                }
                Ok(Err(e)) => status.set_label(&format!("{}{e}", tr("Failed to update: "))),
                Err(_) => status.set_label(tr("Update failed.")),
            }
            btn.set_sensitive(true);
            rotate_btn.set_sensitive(true);
        });
    });

    Some(group)
}
