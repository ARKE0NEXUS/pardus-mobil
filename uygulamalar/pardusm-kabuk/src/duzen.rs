//! Ana ekran düzeni: uygulama sırası ve simge renkleri (etkileşim prototipinden).

/// Simge zemin renkleri; prototipteki on iki uygulamanın renkleri.
pub const RENKLER: [&str; 12] = [
    "#2F7F68", "#297F8C", "#3A6FB0", "#326D75", "#7A62B0", "#9A661C", "#55626A", "#3B8A55",
    "#B5473F", "#A3416F", "#5F6E74", "#2F7DB5",
];

/// Ana ekranın başındaki sabit uygulamalar, prototipteki sırayla: masaüstü dosyası
/// kimliğinde (küçük harf) geçen parça ve renk sırası. Pardus Mobil'in varsayılan
/// uygulamaları (pardusm-uygulamalar) bunlara karşılık gelir.
const SABIT: [(&[&str], usize); 12] = [
    (&["org.gnome.calls"], 0),                  // Telefon
    (&["chatty"], 1),                           // Mesajlar
    (&["epiphany"], 2),                         // Web
    (&["tr.org.pardus.mobil.merkez"], 3),       // Merkez
    (&["org.gnome.clocks"], 4),                 // Saat
    (&["portfolio", "org.gnome.nautilus"], 5),  // Dosyalar
    (&["megapixels", "org.gnome.snapshot"], 6), // Kamera
    (&["org.gnome.maps"], 7),                   // Harita
    (&["org.gnome.calendar"], 8),               // Takvim
    (&["amberol"], 9),                          // Müzik
    (&["org.gnome.calculator"], 10),            // Hesap makinesi
    (&["org.gnome.weather"], 11),               // Hava
];

/// Sabit sıradaki yeri ve renk sırası.
fn sabit(kimlik: &str) -> Option<(usize, usize)> {
    let k = kimlik.to_ascii_lowercase();
    SABIT
        .iter()
        .enumerate()
        .find(|(_, (parcalar, _))| parcalar.iter().any(|p| k.contains(p)))
        .map(|(yer, (_, renk))| (yer, *renk))
}

/// Uygulamanın renk sırası (RENKLER içinde): sabitler kendi renginde, ötekiler kimliğin
/// özetiyle (her açılışta aynı renk).
pub fn renk(kimlik: &str) -> usize {
    sabit(kimlik).map_or_else(
        || {
            // FNV-1a
            let mut h: u32 = 0x811c_9dc5;
            for b in kimlik.bytes() {
                h ^= u32::from(b);
                h = h.wrapping_mul(0x0100_0193);
            }
            (h % RENKLER.len() as u32) as usize
        },
        |(_, r)| r,
    )
}

/// Izgara sırası için anahtar: önce sabitler (prototip sırasıyla), sonra ötekiler
/// Türkçe alfabe sırasıyla.
pub fn sira(kimlik: &str, ad: &str) -> (usize, Vec<u32>) {
    let yer = sabit(kimlik).map_or(SABIT.len(), |(y, _)| y);
    (yer, crate::metin::sira_anahtari(ad))
}

#[cfg(test)]
mod testler {
    use super::*;

    #[test]
    fn sabitler_once_sonra_alfabe() {
        let mut v = [
            ("org.gnome.Weather.desktop", "Hava Durumu"),
            ("org.gnome.TextEditor.desktop", "Metin Düzenleyici"),
            ("org.gnome.Calls.desktop", "Aramalar"),
            ("org.gnome.Console.desktop", "Konsol"),
            ("org.gnome.Epiphany.desktop", "Web"),
            ("io.bassi.Amberol.desktop", "Amberol"),
        ];
        v.sort_by_key(|(k, a)| sira(k, a));
        let adlar: Vec<_> = v.iter().map(|(_, a)| *a).collect();
        assert_eq!(
            adlar,
            [
                "Aramalar",
                "Web",
                "Amberol",
                "Hava Durumu",
                "Konsol",
                "Metin Düzenleyici"
            ]
        );
    }

    #[test]
    fn renkler() {
        assert_eq!(
            RENKLER[renk("tr.org.pardus.mobil.Merkez.desktop")],
            "#326D75"
        );
        assert_eq!(RENKLER[renk("org.gnome.Calls.desktop")], "#2F7F68");
        // Bilinmeyen uygulama: kararlı bir renk
        assert_eq!(renk("ornek.desktop"), renk("ornek.desktop"));
        assert!(renk("ornek.desktop") < RENKLER.len());
    }
}
