//! Pure onboarding state and launch decision logic (unit-tested without GTK).

use crate::i18n::tr;

/// Page index order: 0 welcome, 1 connectivity, 2 appearance, 3 security, [4 disk], final finish.
pub const SECURITY_PAGE_INDEX: u32 = 3;

/// Determines whether the welcome window should open.
/// Returns `None` to skip launch, `Some(true)` to jump straight to password setup,
/// or `Some(false)` to open on the first page.
pub fn startup_decision(
    first_boot: bool,
    password_flag: bool,
    already_seen: bool,
    default_pw: bool,
) -> Option<bool> {
    if first_boot && already_seen {
        return default_pw.then_some(true);
    }
    Some(password_flag)
}

/// Prevents advancing past the security step while the default password remains set.
pub fn is_next_blocked(page_index: u32, default_pw: bool) -> bool {
    page_index >= SECURITY_PAGE_INDEX && default_pw
}

/// Formats header version label (`"Pardus Mobile 0.1.2"` or `"Pardus Mobile"`).
pub fn format_version_label(version: Option<&str>, turkish: bool) -> String {
    let brand = if turkish {
        "Pardus Mobil"
    } else {
        "Pardus Mobile"
    };
    match version.map(str::trim).filter(|s| !s.is_empty()) {
        Some(ver) => format!("{brand} {ver}"),
        None => brand.to_string(),
    }
}

pub fn is_luks_uuid(uuid: &str) -> bool {
    uuid.trim().starts_with("CRYPT-LUKS")
}

/// Returns `(status_text, css_class_to_remove, css_class_to_add)` for encrypted disk step.
pub fn disk_status_presentation(rotated: bool) -> (&'static str, &'static str, &'static str) {
    if rotated {
        (
            tr("The volume key is unique to this phone."),
            "warning",
            "success",
        )
    } else {
        (
            tr("The volume key is still using the image default."),
            "success",
            "warning",
        )
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn first_boot_opens_when_unseen() {
        assert_eq!(startup_decision(true, false, false, true), Some(false));
        assert_eq!(startup_decision(true, false, false, false), Some(false));
    }

    #[test]
    fn seen_and_secured_skips_launch() {
        assert_eq!(startup_decision(true, false, true, false), None);
    }

    #[test]
    fn seen_with_default_pw_opens_security_step() {
        assert_eq!(startup_decision(true, false, true, true), Some(true));
    }

    #[test]
    fn manual_launch_always_opens() {
        assert_eq!(startup_decision(false, false, true, false), Some(false));
        assert_eq!(startup_decision(false, true, true, false), Some(true));
    }

    #[test]
    fn blocks_navigation_past_security_until_password_changed() {
        assert!(!is_next_blocked(0, true));
        assert!(!is_next_blocked(2, true));
        assert!(is_next_blocked(3, true));
        assert!(is_next_blocked(4, true));
        assert!(!is_next_blocked(3, false));
        assert!(!is_next_blocked(4, false));
    }

    #[test]
    fn recognizes_luks_uuid() {
        assert!(is_luks_uuid("CRYPT-LUKS2-0f3c9a7e-pardusm_kok\n"));
        assert!(!is_luks_uuid("LVM-abc"));
        assert!(!is_luks_uuid(""));
    }

    #[test]
    fn disk_status_css_classes() {
        assert_eq!(disk_status_presentation(true).2, "success");
        assert_eq!(disk_status_presentation(false).2, "warning");
    }

    #[test]
    fn version_label_formatting() {
        assert_eq!(
            format_version_label(Some("0.1.2\n"), false),
            "Pardus Mobile 0.1.2"
        );
        assert_eq!(
            format_version_label(Some("0.1.2\n"), true),
            "Pardus Mobil 0.1.2"
        );
        assert_eq!(format_version_label(Some("  "), false), "Pardus Mobile");
        assert_eq!(format_version_label(None, false), "Pardus Mobile");
    }
}
