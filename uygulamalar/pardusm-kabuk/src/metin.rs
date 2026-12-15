//! Türkçe metin: arama eşleşmesi, alfabetik sıra, tarih.
//!
//! Standart kütüphanenin `to_lowercase`'i Türkçe "I/İ" ayrımını bilmez ("I" → "i"),
//! yerel ayardan bağımsız çalışmak için kurallar burada.

/// Türkçe küçük harf: I → ı, İ → i, ötekiler Unicode kuralıyla.
pub fn kucult(s: &str) -> String {
    let mut o = String::with_capacity(s.len());
    for c in s.chars() {
        match c {
            'I' => o.push('ı'),
            'İ' => o.push('i'),
            _ => o.extend(c.to_lowercase()),
        }
    }
    o
}

/// Arama için sadeleştirme: Türkçe küçük harf, sonra şapkasız/noktasız Latin harfler.
/// Böylece "isik", "IŞIK" ve "ışık" aynı şeyi bulur (telefon klavyesinde Türkçe harf
/// yazmak zahmetli olabilir).
pub fn sadelestir(s: &str) -> String {
    kucult(s)
        .chars()
        .map(|c| match c {
            'ç' => 'c',
            'ğ' => 'g',
            'ı' => 'i',
            'ö' => 'o',
            'ş' => 's',
            'ü' => 'u',
            'â' => 'a',
            'î' => 'i',
            'û' => 'u',
            _ => c,
        })
        .collect()
}

/// Sorgu, adın ya da anahtar sözcüklerin içinde geçiyor mu? Boş sorgu her şeye uyar.
pub fn eslesir(sorgu: &str, alanlar: &[&str]) -> bool {
    let q = sadelestir(sorgu.trim());
    q.is_empty() || alanlar.iter().any(|a| sadelestir(a).contains(&q))
}

const ALFABE: &str = "abcçdefgğhıijklmnoöprsştuüvwxyz";

/// Türkçe alfabe sırasıyla karşılaştırma anahtarı (ç c'den sonra, ı i'den önce…).
pub fn sira_anahtari(s: &str) -> Vec<u32> {
    kucult(s)
        .chars()
        .map(|c| match ALFABE.chars().position(|a| a == c) {
            Some(i) => 0x1000 + i as u32,
            None if c.is_ascii_digit() => c as u32,
            None => 0x2000 + c as u32,
        })
        .collect()
}

const GUNLER: [&str; 7] = [
    "Pazartesi",
    "Salı",
    "Çarşamba",
    "Perşembe",
    "Cuma",
    "Cumartesi",
    "Pazar",
];
const AYLAR: [&str; 12] = [
    "Ocak", "Şubat", "Mart", "Nisan", "Mayıs", "Haziran", "Temmuz", "Ağustos", "Eylül", "Ekim",
    "Kasım", "Aralık",
];

/// "Salı, 15 Aralık". `haftanin_gunu`: 1 = pazartesi … 7 = pazar (ISO 8601), `ay`: 1–12.
pub fn tarih(haftanin_gunu: u32, gun: u32, ay: u32) -> String {
    let g = GUNLER[(haftanin_gunu.clamp(1, 7) - 1) as usize];
    let a = AYLAR[(ay.clamp(1, 12) - 1) as usize];
    format!("{g}, {gun} {a}")
}

/// "09:05"
pub fn saat(saat: u32, dakika: u32) -> String {
    format!("{saat:02}:{dakika:02}")
}

#[cfg(test)]
mod testler {
    use super::*;

    #[test]
    fn turkce_kucuk_harf() {
        assert_eq!(kucult("IŞIK İzmir"), "ışık izmir");
    }

    #[test]
    fn sapkasiz_arama() {
        assert!(eslesir("isik", &["Işık Ayarı"]));
        assert!(eslesir("ÇAĞRI", &["çağrılar"]));
        assert!(eslesir("cagri", &["Çağrılar"]));
        assert!(eslesir("", &["herhangi"]));
        assert!(eslesir("  web ", &["Tarayıcı", "Web"]));
        assert!(!eslesir("harita", &["Takvim", "calendar"]));
    }

    #[test]
    fn alfabe_sirasi() {
        let mut v = [
            "Çizim", "Ses", "Ilık", "İnce", "Cep", "Şema", "Dosyalar", "2048",
        ];
        v.sort_by_key(|s| sira_anahtari(s));
        assert_eq!(
            v,
            ["2048", "Cep", "Çizim", "Dosyalar", "Ilık", "İnce", "Ses", "Şema"]
        );
    }

    #[test]
    fn tarih_metni() {
        assert_eq!(tarih(2, 15, 12), "Salı, 15 Aralık");
        assert_eq!(tarih(7, 1, 1), "Pazar, 1 Ocak");
        assert_eq!(saat(9, 5), "09:05");
    }
}
