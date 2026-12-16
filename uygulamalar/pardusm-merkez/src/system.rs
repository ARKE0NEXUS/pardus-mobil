//! GTK-free system inspection, security posture evaluation, emergency card storage,
//! credential validation, and privileged helper invocation.

use std::fs;
use std::io::Write;
#[cfg(unix)]
use std::os::unix::fs::PermissionsExt;
use std::path::{Path, PathBuf};
use std::process::{Command, Stdio};

pub const HELPER_BIN: &str = "/usr/libexec/pardusm-merkez-yardimci";
const DEFAULT_PASSWORD_FLAG: &str = "/run/pardusm/varsayilan-parola";
const FIREWALL_UNIT: &str = "pardusm-guvenlik-duvari.service";
const DISK_KEY_ROTATED_FLAG: &str = "/var/lib/pardusm/disk-anahtari-yenilendi";

pub struct DeviceInfo {
    pub os_name: String,
    pub device_model: String,
    pub kernel: String,
    pub memory: String,
    pub storage: String,
}

pub struct EncryptedRoot {
    pub device: String,
}

#[derive(Default, Clone, Debug, PartialEq, Eq)]
pub struct EmergencyInfo {
    pub full_name: String,
    pub blood_type: String,
    pub allergies: String,
    pub medications: String,
    pub notes: String,
    pub contact_name: String,
    pub contact_phone: String,
}

#[derive(Debug, PartialEq, Eq)]
pub struct SecurityPosture {
    pub passed: u8,
    pub total: u8,
    pub password_changed: bool,
    pub firewall_enabled: bool,
    pub auto_updates_enabled: bool,
    pub disk_encrypted: bool,
    pub volume_key_rotated: bool,
}

fn read_text(path: &str) -> Option<String> {
    fs::read_to_string(path).ok()
}

fn run_stdout(program: &str, args: &[&str]) -> Option<String> {
    let out = Command::new(program).args(args).output().ok()?;
    Some(String::from_utf8_lossy(&out.stdout).trim().to_string())
}

/// Extracts `PRETTY_NAME` from `/etc/os-release`.
pub fn parse_os_release_name(content: &str) -> Option<String> {
    content.lines().find_map(|line| {
        line.strip_prefix("PRETTY_NAME=")
            .map(|val| val.trim().trim_matches('"').to_string())
    })
}

/// Formats `MemTotal` from `/proc/meminfo` (e.g. "5.6 GB" or "5,6 GB").
pub fn parse_total_memory(meminfo: &str, comma_decimal: bool) -> Option<String> {
    let kb: f64 = meminfo
        .lines()
        .find(|line| line.starts_with("MemTotal:"))?
        .split_whitespace()
        .nth(1)?
        .parse()
        .ok()?;
    Some(format_gb(kb * 1024.0, comma_decimal))
}

pub fn format_gb(bytes: f64, comma_decimal: bool) -> String {
    let text = format!("{:.1} GB", bytes / 1024f64.powi(3));
    if comma_decimal {
        text.replace('.', ",")
    } else {
        text
    }
}

/// Parses `df -B1 --output=size,avail /` output into human-readable summary.
pub fn parse_storage_summary(df_out: &str, turkish: bool) -> Option<String> {
    let line = df_out.lines().nth(1)?;
    let mut cols = line.split_whitespace();
    let total: f64 = cols.next()?.parse().ok()?;
    let free: f64 = cols.next()?.parse().ok()?;
    if turkish {
        Some(format!(
            "{} boş / {} toplam",
            format_gb(free, true),
            format_gb(total, true)
        ))
    } else {
        Some(format!(
            "{} free / {} total",
            format_gb(free, false),
            format_gb(total, false)
        ))
    }
}

/// Strips ANSI escape sequences (`ESC [ ... letter`).
pub fn strip_ansi_codes(input: &str) -> String {
    let mut out = String::with_capacity(input.len());
    let mut chars = input.chars().peekable();
    while let Some(ch) = chars.next() {
        if ch == '\u{1b}' && chars.peek() == Some(&'[') {
            chars.next();
            for next in chars.by_ref() {
                if next.is_ascii_alphabetic() {
                    break;
                }
            }
        } else {
            out.push(ch);
        }
    }
    out
}

/// Evaluates `APT::Periodic::Unattended-Upgrade` from `apt-config dump`.
pub fn parse_auto_update_config(dump: &str) -> bool {
    dump.lines()
        .rev()
        .find_map(|s| s.strip_prefix("APT::Periodic::Unattended-Upgrade "))
        .map(|v| v.trim().trim_end_matches(';').trim_matches('"'))
        .is_some_and(|v| v != "0" && !v.is_empty())
}

/// Returns timestamp prefix (`YYYY-MM-DD HH:MM`) from the latest log line.
pub fn parse_last_log_date(log_content: &str) -> Option<String> {
    log_content.lines().rev().find_map(|line| {
        let ts = line.get(..16)?;
        let bytes = ts.as_bytes();
        let valid = bytes[4] == b'-' && bytes[7] == b'-' && bytes[10] == b' ' && bytes[13] == b':';
        valid.then(|| ts.to_string())
    })
}

/// Counts packages listed in `apt list --upgradable` excluding headers/warnings.
pub fn count_upgradable_packages(output: &str) -> usize {
    output
        .lines()
        .filter(|line| line.contains('/') && line.contains("[upgradable"))
        .count()
}

pub fn last_auto_update() -> Option<String> {
    read_text("/var/log/unattended-upgrades/unattended-upgrades.log")
        .and_then(|log| parse_last_log_date(&log))
}

pub fn pending_updates_count() -> Option<usize> {
    let out = Command::new("apt")
        .args(["list", "--upgradable"])
        .env("LC_ALL", "C")
        .output()
        .ok()?;
    out.status
        .success()
        .then(|| count_upgradable_packages(&String::from_utf8_lossy(&out.stdout)))
}

pub fn collect_device_info(turkish: bool, unknown_label: &str) -> DeviceInfo {
    let os_name = read_text("/etc/os-release")
        .and_then(|c| parse_os_release_name(&c))
        .unwrap_or_else(|| unknown_label.to_string());
    let device_model = read_text("/proc/device-tree/model")
        .or_else(|| read_text("/sys/class/dmi/id/product_name"))
        .map(|s| {
            s.trim_matches(|c: char| c == '\0' || c.is_whitespace())
                .to_string()
        })
        .filter(|s| !s.is_empty())
        .unwrap_or_else(|| unknown_label.to_string());
    let kernel = read_text("/proc/sys/kernel/osrelease")
        .map(|s| s.trim().to_string())
        .unwrap_or_else(|| unknown_label.to_string());
    let memory = read_text("/proc/meminfo")
        .and_then(|m| parse_total_memory(&m, turkish))
        .unwrap_or_else(|| unknown_label.to_string());
    let storage = run_stdout("df", &["-B1", "--output=size,avail", "/"])
        .and_then(|df| parse_storage_summary(&df, turkish))
        .unwrap_or_else(|| unknown_label.to_string());

    DeviceInfo {
        os_name,
        device_model,
        kernel,
        memory,
        storage,
    }
}

pub fn is_firewall_enabled() -> bool {
    run_stdout("systemctl", &["is-active", FIREWALL_UNIT]).as_deref() == Some("active")
}

pub fn is_auto_update_enabled() -> bool {
    run_stdout("apt-config", &["dump", "APT::Periodic::Unattended-Upgrade"])
        .is_some_and(|dump| parse_auto_update_config(&dump))
}

pub fn is_default_password_active() -> bool {
    Path::new(DEFAULT_PASSWORD_FLAG).exists()
}

pub fn is_ssh_installed() -> bool {
    Path::new("/usr/sbin/sshd").exists()
}

pub fn usb_network_address() -> Option<String> {
    let out = run_stdout("ip", &["-4", "-o", "addr", "show", "dev", "usb0"])?;
    out.split_whitespace()
        .skip_while(|s| *s != "inet")
        .nth(1)
        .map(|cidr| cidr.split('/').next().unwrap_or(cidr).to_string())
}

pub fn run_privileged_action(action: &str) -> Result<(), String> {
    let out = Command::new("pkexec")
        .arg(HELPER_BIN)
        .arg(action)
        .output()
        .map_err(|e| format!("failed to launch pkexec: {e}"))?;
    match out.status.code() {
        Some(0) => Ok(()),
        Some(126) | Some(127) => Err("authentication cancelled".into()),
        _ => Err(String::from_utf8_lossy(&out.stderr).trim().to_string()),
    }
}

/// Validates lock-screen PIN rules (kept in sync with pardusm-merkez-yardimci):
/// 6-12 ASCII digits, not a known trivial sequence, not all identical digits.
pub fn validate_pin(pin: &str) -> Result<(), &'static str> {
    if pin.is_empty() || !pin.chars().all(|c| c.is_ascii_digit()) {
        return Err("PIN must contain digits only");
    }
    if !(6..=12).contains(&pin.len()) {
        return Err("PIN must be 6 to 12 digits long");
    }
    const WEAK_PINS: [&str; 9] = [
        "147147",
        "123456",
        "1234567",
        "12345678",
        "123456789",
        "1234567890",
        "654321",
        "987654",
        "9876543210",
    ];
    if WEAK_PINS.contains(&pin) {
        return Err("This PIN is too easy to guess");
    }
    let first = pin.as_bytes()[0];
    if pin.bytes().all(|b| b == first) {
        return Err("PIN cannot repeat the same digit");
    }
    Ok(())
}

fn run_privileged_with_stdin(action: &str, lines: &[&str]) -> Result<(), String> {
    for line in lines {
        if line.contains(['\n', '\r']) {
            return Err("input cannot contain newline characters".into());
        }
    }
    let mut child = Command::new("/usr/bin/pkexec")
        .arg(HELPER_BIN)
        .arg(action)
        .stdin(Stdio::piped())
        .stdout(Stdio::null())
        .stderr(Stdio::piped())
        .spawn()
        .map_err(|e| format!("failed to launch pkexec: {e}"))?;

    if let Some(mut stdin) = child.stdin.take() {
        for line in lines {
            if let Err(e) = writeln!(stdin, "{line}") {
                if e.kind() == std::io::ErrorKind::BrokenPipe {
                    break;
                }
                let _ = child.wait();
                return Err(e.to_string());
            }
        }
    }
    let out = child.wait_with_output().map_err(|e| e.to_string())?;
    match out.status.code() {
        Some(0) => Ok(()),
        Some(126) | Some(127) => Err("authentication cancelled".into()),
        _ => {
            let msg = String::from_utf8_lossy(&out.stderr).trim().to_string();
            Err(if msg.is_empty() {
                "operation failed".into()
            } else {
                msg
            })
        }
    }
}

pub fn set_user_pin(pin: String) -> Result<(), String> {
    validate_pin(&pin).map_err(str::to_string)?;
    run_privileged_with_stdin("pin-ayarla", &[&pin])
}

pub fn is_luks_uuid(uuid: &str) -> bool {
    uuid.trim().starts_with("CRYPT-LUKS")
}

pub fn detect_encrypted_root() -> Option<EncryptedRoot> {
    let source = run_stdout("findmnt", &["-no", "SOURCE", "/"])?;
    let canonical = fs::canonicalize(source).ok()?;
    let dm_name = canonical.file_name()?.to_str()?.to_string();
    if !is_luks_uuid(&read_text(&format!("/sys/block/{dm_name}/dm/uuid"))?) {
        return None;
    }
    let slave = fs::read_dir(format!("/sys/block/{dm_name}/slaves"))
        .ok()?
        .filter_map(Result::ok)
        .next()?
        .file_name()
        .into_string()
        .ok()?;
    Some(EncryptedRoot {
        device: format!("/dev/{slave}"),
    })
}

pub fn is_disk_key_rotated() -> bool {
    Path::new(DISK_KEY_ROTATED_FLAG).exists()
}

/// Validates LUKS disk passphrase (boot `unl0kr` uses US ASCII layout).
pub fn validate_disk_passphrase(passphrase: &str) -> Result<(), &'static str> {
    if passphrase.chars().count() < 6 {
        return Err("Disk passphrase must be at least 6 characters");
    }
    if !passphrase.chars().all(|c| c.is_ascii_graphic()) {
        return Err("Use printable ASCII characters only (boot keyboard uses US layout)");
    }
    if passphrase == "147147" {
        return Err("Do not use the well-known default passphrase");
    }
    Ok(())
}

pub fn rotate_disk_key(passphrase: String) -> Result<(), String> {
    run_privileged_with_stdin("disk-anahtari-yenile", &[&passphrase])
}

pub fn change_disk_passphrase(current: String, next: String) -> Result<(), String> {
    if current.is_empty() {
        return Err("Enter your current disk passphrase".into());
    }
    validate_disk_passphrase(&next).map_err(str::to_string)?;
    run_privileged_with_stdin("disk-parolasi-degistir", &[&current, &next])
}

pub fn evaluate_security_posture(
    default_pw: bool,
    firewall: bool,
    auto_updates: bool,
    encrypted: bool,
    key_rotated: bool,
) -> SecurityPosture {
    let password_changed = !default_pw;
    let total = if encrypted { 4 } else { 3 };
    let mut passed = 0u8;
    if password_changed {
        passed += 1;
    }
    if firewall {
        passed += 1;
    }
    if auto_updates {
        passed += 1;
    }
    if encrypted && key_rotated {
        passed += 1;
    }
    SecurityPosture {
        passed,
        total,
        password_changed,
        firewall_enabled: firewall,
        auto_updates_enabled: auto_updates,
        disk_encrypted: encrypted,
        volume_key_rotated: key_rotated,
    }
}

pub fn current_security_posture() -> SecurityPosture {
    evaluate_security_posture(
        is_default_password_active(),
        is_firewall_enabled(),
        is_auto_update_enabled(),
        detect_encrypted_root().is_some(),
        is_disk_key_rotated(),
    )
}

pub fn emergency_config_path() -> Option<PathBuf> {
    if let Ok(xdg) = std::env::var("XDG_CONFIG_HOME") {
        if xdg.starts_with('/') {
            return Some(PathBuf::from(xdg).join("pardusm/emergency-info.conf"));
        }
    }
    if let Ok(home) = std::env::var("HOME") {
        if home.starts_with('/') {
            return Some(PathBuf::from(home).join(".config/pardusm/emergency-info.conf"));
        }
    }
    None
}

fn sanitize_field(value: &str, max_chars: usize) -> String {
    value
        .chars()
        .filter(|&c| c != '\r' && c != '\n' && c != '\0' && (!c.is_control() || c == '\t'))
        .take(max_chars)
        .collect::<String>()
        .trim()
        .to_string()
}

pub fn decode_emergency_info(content: &str) -> EmergencyInfo {
    let mut info = EmergencyInfo::default();
    for line in content.lines().take(64) {
        let clean = sanitize_field(line, 256);
        if clean.is_empty() || clean.starts_with('#') {
            continue;
        }
        let Some((k, v)) = clean.split_once('=') else {
            continue;
        };
        let key = sanitize_field(k, 32);
        let val = sanitize_field(v, 160);
        if val.is_empty() {
            continue;
        }
        match key.as_str() {
            "name" | "ad" => info.full_name = val,
            "blood_type" | "kan_grubu" => info.blood_type = sanitize_field(&val, 24),
            "allergies" | "alerjiler" => info.allergies = val,
            "medications" | "ilaclar" => info.medications = val,
            "notes" | "notlar" => info.notes = val,
            "contact" | "kisi" if info.contact_name.is_empty() => {
                if let Some((cname, cphone)) = val.split_once('|') {
                    info.contact_name = sanitize_field(cname, 64);
                    info.contact_phone = sanitize_field(cphone, 32);
                }
            }
            _ => {}
        }
    }
    info
}

pub fn encode_emergency_info(info: &EmergencyInfo) -> String {
    let mut out = String::new();
    let name = sanitize_field(&info.full_name, 160);
    let blood = sanitize_field(&info.blood_type, 24);
    let allergies = sanitize_field(&info.allergies, 160);
    let meds = sanitize_field(&info.medications, 160);
    let notes = sanitize_field(&info.notes, 160);
    let cname = sanitize_field(&info.contact_name, 64).replace('|', "/");
    let cphone = sanitize_field(&info.contact_phone, 32).replace('|', "");

    if !name.is_empty() {
        out.push_str(&format!("name={name}\n"));
    }
    if !blood.is_empty() {
        out.push_str(&format!("blood_type={blood}\n"));
    }
    if !allergies.is_empty() {
        out.push_str(&format!("allergies={allergies}\n"));
    }
    if !meds.is_empty() {
        out.push_str(&format!("medications={meds}\n"));
    }
    if !notes.is_empty() {
        out.push_str(&format!("notes={notes}\n"));
    }
    if !cname.is_empty() && !cphone.is_empty() {
        out.push_str(&format!("contact={cname}|{cphone}\n"));
    }
    out
}

pub fn load_emergency_info() -> EmergencyInfo {
    let Some(path) = emergency_config_path() else {
        return EmergencyInfo::default();
    };
    if let Ok(text) = fs::read_to_string(&path) {
        return decode_emergency_info(&text);
    }
    if let Some(parent) = path.parent() {
        let legacy = parent.join("acil-bilgi.conf");
        if let Ok(text) = fs::read_to_string(legacy) {
            return decode_emergency_info(&text);
        }
    }
    EmergencyInfo::default()
}

pub fn save_emergency_info(info: &EmergencyInfo) -> Result<(), String> {
    let Some(path) = emergency_config_path() else {
        return Err("configuration directory unavailable".into());
    };
    if let Some(parent) = path.parent() {
        fs::create_dir_all(parent).map_err(|e| e.to_string())?;
    }
    let payload = encode_emergency_info(info);
    fs::write(&path, payload).map_err(|e| e.to_string())?;
    #[cfg(unix)]
    let _ = fs::set_permissions(&path, fs::Permissions::from_mode(0o600));
    Ok(())
}

pub fn generate_diagnostics_report() -> String {
    match Command::new("pardusm-tani").output() {
        Ok(out) => {
            let mut text = String::from_utf8_lossy(&out.stdout).to_string();
            text.push_str(&String::from_utf8_lossy(&out.stderr));
            strip_ansi_codes(&text)
        }
        Err(e) => format!("Failed to launch pardusm-tani: {e}\n(Is pardusm-tani installed?)"),
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn os_release_parsing() {
        let sample = "NAME=\"Pardus\"\nPRETTY_NAME=\"Pardus 25\"\nID=pardus\n";
        assert_eq!(parse_os_release_name(sample).as_deref(), Some("Pardus 25"));
        assert_eq!(parse_os_release_name("ID=x"), None);
    }

    #[test]
    fn memory_formatting() {
        let meminfo = "MemTotal:        5872025 kB\nMemFree: 1 kB\n";
        assert_eq!(parse_total_memory(meminfo, true).as_deref(), Some("5,6 GB"));
        assert_eq!(
            parse_total_memory(meminfo, false).as_deref(),
            Some("5.6 GB")
        );
        assert_eq!(parse_total_memory("invalid", false), None);
    }

    #[test]
    fn storage_summary_formatting() {
        let df = "     1B-blocks        Avail\n 64000000000 32000000000\n";
        assert_eq!(
            parse_storage_summary(df, true).as_deref(),
            Some("29,8 GB boş / 59,6 GB toplam")
        );
        assert_eq!(
            parse_storage_summary(df, false).as_deref(),
            Some("29.8 GB free / 59.6 GB total")
        );
        assert_eq!(parse_storage_summary("header\n", false), None);
    }

    #[test]
    fn ansi_stripping() {
        assert_eq!(
            strip_ansi_codes("\u{1b}[1;32mOK\u{1b}[0m modem"),
            "OK modem"
        );
        assert_eq!(strip_ansi_codes("plain text"), "plain text");
    }

    #[test]
    fn unattended_log_timestamp() {
        let log = "2026-12-13 09:00:01,100 INFO Started\n\
                   2026-12-14 10:15:42,512 INFO No packages found\n\
                   corrupt line\n";
        assert_eq!(
            parse_last_log_date(log).as_deref(),
            Some("2026-12-14 10:15")
        );
        assert_eq!(parse_last_log_date(""), None);
        assert_eq!(parse_last_log_date("short\n"), None);
    }

    #[test]
    fn upgradable_count() {
        let sample = "Listing...\n\
                      phosh/yirmibes-deb 0.44.1-1 arm64 [upgradable from: 0.44.0-1]\n\
                      libc6/yirmibes-deb 2.41-13 arm64 [upgradable from: 2.41-12]\n";
        assert_eq!(count_upgradable_packages(sample), 2);
        assert_eq!(count_upgradable_packages("Listing...\n"), 0);
    }

    #[test]
    fn pin_validation_rules() {
        assert!(validate_pin("482913").is_ok());
        assert!(validate_pin("120982041").is_ok());
        assert!(validate_pin("").is_err());
        assert!(validate_pin("12a456").is_err());
        assert!(validate_pin("48291").is_err());
        assert!(validate_pin("4829134829134").is_err());
        assert!(validate_pin("147147").is_err());
        assert!(validate_pin("123456").is_err());
        assert!(validate_pin("000000").is_err());
    }

    #[test]
    fn luks_uuid_and_passphrase_rules() {
        assert!(is_luks_uuid("CRYPT-LUKS2-0f3c9a7e-pardusm_kok\n"));
        assert!(!is_luks_uuid("LVM-abc"));
        assert!(!is_luks_uuid(""));
        assert!(validate_disk_passphrase("482913").is_ok());
        assert!(validate_disk_passphrase("Kale-2026!").is_ok());
        assert!(validate_disk_passphrase("12345").is_err());
        assert!(validate_disk_passphrase("147147").is_err());
        assert!(validate_disk_passphrase("şifre123").is_err());
        assert!(validate_disk_passphrase("two words").is_err());
    }

    #[test]
    fn auto_update_dump_evaluation() {
        assert!(parse_auto_update_config(
            "APT::Periodic::Unattended-Upgrade \"1\";\n"
        ));
        assert!(!parse_auto_update_config(
            "APT::Periodic::Unattended-Upgrade \"0\";\n"
        ));
        assert!(!parse_auto_update_config(""));
        assert!(!parse_auto_update_config(
            "APT::Periodic::Unattended-Upgrade \"1\";\nAPT::Periodic::Unattended-Upgrade \"0\";\n"
        ));
    }

    #[test]
    fn security_posture_scoring() {
        let clean = evaluate_security_posture(false, true, true, false, false);
        assert_eq!(clean.passed, 3);
        assert_eq!(clean.total, 3);

        let enc_partial = evaluate_security_posture(false, true, false, true, false);
        assert_eq!(enc_partial.passed, 2);
        assert_eq!(enc_partial.total, 4);
    }

    #[test]
    fn emergency_info_round_trip_and_legacy_keys() {
        let info = EmergencyInfo {
            full_name: "Ayşe Yılmaz".into(),
            blood_type: "A Rh+".into(),
            allergies: "Penicillin".into(),
            medications: "None".into(),
            notes: "Asthma".into(),
            contact_name: "Mother".into(),
            contact_phone: "+905550000000".into(),
        };
        let encoded = encode_emergency_info(&info);
        let decoded = decode_emergency_info(&encoded);
        assert_eq!(decoded, info);

        let legacy = decode_emergency_info("ad=Ali\nkan_grubu=0 Rh-\nkisi=Veli|12345\n");
        assert_eq!(legacy.full_name, "Ali");
        assert_eq!(legacy.blood_type, "0 Rh-");
        assert_eq!(legacy.contact_name, "Veli");
        assert_eq!(legacy.contact_phone, "12345");
    }
}
