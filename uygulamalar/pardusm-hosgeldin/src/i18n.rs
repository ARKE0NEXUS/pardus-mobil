//! Lightweight GNU gettext `.po` catalog loader embedded at compile time.

use std::collections::HashMap;
use std::env;
use std::sync::OnceLock;

const TR_PO: &str = include_str!("../po/tr.po");

fn catalog() -> &'static HashMap<String, String> {
    static MAP: OnceLock<HashMap<String, String>> = OnceLock::new();
    MAP.get_or_init(|| parse_po(TR_PO))
}

pub fn is_turkish_locale() -> bool {
    let raw = env::var("LC_ALL")
        .ok()
        .filter(|s| !s.is_empty())
        .or_else(|| env::var("LC_MESSAGES").ok().filter(|s| !s.is_empty()))
        .or_else(|| env::var("LANG").ok().filter(|s| !s.is_empty()))
        .unwrap_or_default();
    raw.to_ascii_lowercase().starts_with("tr")
}

pub fn tr(msgid: &'static str) -> &'static str {
    if !is_turkish_locale() {
        return msgid;
    }
    catalog()
        .get(msgid)
        .filter(|s| !s.is_empty())
        .map(String::as_str)
        .unwrap_or(msgid)
}

fn unquote_po_fragment(line: &str) -> Option<String> {
    let trimmed = line.trim();
    if !trimmed.starts_with('"') || !trimmed.ends_with('"') || trimmed.len() < 2 {
        return None;
    }
    let inner = &trimmed[1..trimmed.len() - 1];
    let mut out = String::with_capacity(inner.len());
    let mut chars = inner.chars();
    while let Some(ch) = chars.next() {
        if ch == '\\' {
            match chars.next() {
                Some('n') => out.push('\n'),
                Some('t') => out.push('\t'),
                Some('"') => out.push('"'),
                Some('\\') => out.push('\\'),
                Some(other) => {
                    out.push('\\');
                    out.push(other);
                }
                None => out.push('\\'),
            }
        } else {
            out.push(ch);
        }
    }
    Some(out)
}

pub fn parse_po(content: &str) -> HashMap<String, String> {
    #[derive(Copy, Clone, PartialEq, Eq)]
    enum Field {
        None,
        Id,
        Str,
    }

    let mut entries = HashMap::new();
    let mut current_id = String::new();
    let mut current_str = String::new();
    let mut active = Field::None;

    let flush = |map: &mut HashMap<String, String>, id: &mut String, val: &mut String| {
        if !id.is_empty() && !val.is_empty() {
            map.insert(id.clone(), val.clone());
        }
        id.clear();
        val.clear();
    };

    for raw_line in content.lines() {
        let line = raw_line.trim();
        if line.is_empty() || line.starts_with('#') {
            if line.is_empty() && active == Field::Str {
                flush(&mut entries, &mut current_id, &mut current_str);
                active = Field::None;
            }
            continue;
        }
        if let Some(rest) = line.strip_prefix("msgid ") {
            flush(&mut entries, &mut current_id, &mut current_str);
            active = Field::Id;
            if let Some(frag) = unquote_po_fragment(rest) {
                current_id.push_str(&frag);
            }
        } else if let Some(rest) = line.strip_prefix("msgstr ") {
            active = Field::Str;
            if let Some(frag) = unquote_po_fragment(rest) {
                current_str.push_str(&frag);
            }
        } else if line.starts_with('"') {
            if let Some(frag) = unquote_po_fragment(line) {
                match active {
                    Field::Id => current_id.push_str(&frag),
                    Field::Str => current_str.push_str(&frag),
                    Field::None => {}
                }
            }
        }
    }
    flush(&mut entries, &mut current_id, &mut current_str);
    entries
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn loads_turkish_catalog() {
        let map = parse_po(TR_PO);
        assert_eq!(map.get("Welcome").map(String::as_str), Some("Hoş Geldiniz"));
        assert_eq!(map.get("Start").map(String::as_str), Some("Başla"));
    }
}
