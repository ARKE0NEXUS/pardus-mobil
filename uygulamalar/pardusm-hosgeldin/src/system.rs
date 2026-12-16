//! OS probes, GSettings access, and child process launching for welcome wizard.

use std::path::{Path, PathBuf};
use std::process::Command;

use gtk::{gdk, gio, glib};

use crate::i18n::is_turkish_locale;
use crate::logic;

pub const INTERFACE_SCHEMA: &str = "org.gnome.desktop.interface";
pub const CENTER_BIN: &str = "/usr/bin/pardusm-merkez";
const DEFAULT_PASSWORD_FLAG: &str = "/run/pardusm/varsayilan-parola";
const DISK_KEY_ROTATED_FLAG: &str = "/var/lib/pardusm/disk-anahtari-yenilendi";

pub fn is_default_password_active() -> bool {
    Path::new(DEFAULT_PASSWORD_FLAG).exists()
}

pub fn is_disk_key_rotated() -> bool {
    Path::new(DISK_KEY_ROTATED_FLAG).exists()
}

pub fn is_encrypted_root() -> bool {
    let source = Command::new("findmnt")
        .args(["-no", "SOURCE", "/"])
        .output()
        .ok()
        .filter(|out| out.status.success())
        .map(|out| String::from_utf8_lossy(&out.stdout).trim().to_string());
    let Some(canonical) = source.and_then(|s| std::fs::canonicalize(s).ok()) else {
        return false;
    };
    let Some(dm_name) = canonical.file_name().and_then(|s| s.to_str()) else {
        return false;
    };
    std::fs::read_to_string(format!("/sys/block/{dm_name}/dm/uuid"))
        .is_ok_and(|uuid| logic::is_luks_uuid(&uuid))
}

pub fn seen_flag_path() -> PathBuf {
    glib::user_config_dir()
        .join("pardusm")
        .join("hosgeldin-goruldu")
}

pub fn is_already_seen() -> bool {
    seen_flag_path().exists()
}

pub fn mark_seen() {
    let path = seen_flag_path();
    let res = match path.parent() {
        Some(dir) => std::fs::create_dir_all(dir),
        None => Ok(()),
    }
    .and_then(|()| std::fs::write(&path, "1\n"));
    if let Err(err) = res {
        eprintln!("pardusm-hosgeldin: failed to write seen marker: {err}");
    }
}

pub fn base_package_version() -> String {
    let out = Command::new("dpkg-query")
        .args(["-W", "-f=${Version}", "pardusm-temel"])
        .output()
        .ok()
        .filter(|o| o.status.success());
    let ver = out.map(|o| String::from_utf8_lossy(&o.stdout).into_owned());
    logic::format_version_label(ver.as_deref(), is_turkish_locale())
}

pub fn spawn_detached(cmd: &str, args: &[&str]) {
    match Command::new(cmd).args(args).spawn() {
        Ok(mut child) => {
            std::thread::spawn(move || {
                let _ = child.wait();
            });
        }
        Err(err) => eprintln!("pardusm-hosgeldin: failed to launch {cmd}: {err}"),
    }
}

pub fn open_settings_panel(panel: &[&str]) {
    spawn_detached("gnome-control-center", panel);
}

pub fn gsettings_if_present(schema_id: &str) -> Option<gio::Settings> {
    gio::SettingsSchemaSource::default()
        .and_then(|src| src.lookup(schema_id, true))
        .map(|_| gio::Settings::new(schema_id))
}

pub fn first_available_icon(names: &[&'static str]) -> &'static str {
    if let Some(display) = gdk::Display::default() {
        let theme = gtk::IconTheme::for_display(&display);
        if let Some(found) = names.iter().find(|n| theme.has_icon(n)) {
            return found;
        }
    }
    names.last().copied().unwrap_or("help-about")
}
