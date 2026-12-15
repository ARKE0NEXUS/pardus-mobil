//! Kenar hareketlerinin yorumu: parmak izinden niyet.
//!
//! Etkileşim prototipindeki kurallar (docs/KABUK-TASARIM.md, "Hareketler"), mantıksal
//! piksel ve milisaniye cinsinden. Bu modül çizimden ve Wayland'den bağımsızdır: aynı
//! kurallar ileride compositor'ün ilettiği kenar olaylarına (pardusm-hareket protokolü)
//! uygulanır; birim testleri davranışı prototiple aynı tutar.

use std::collections::VecDeque;

/// Alt kenar bölgesi (mantıksal px): hareket ancak buradan başlarsa kenar hareketidir.
pub const KENAR_BOLGESI: f64 = 44.0;
/// Hız ölçümünde dikkate alınan son süre (ms).
const HIZ_PENCERESI_MS: f64 = 90.0;
/// Bu kadar yukarı çekilmeyen hareket iptal sayılır (px).
const IPTAL_ESIGI: f64 = 50.0;
/// Yana hareket sayılması için en az yatay yol (px) ve yatay/dikey oranı.
const YANA_ESIK: f64 = 30.0;
const YANA_ORAN: f64 = 1.2;
/// Bundan hızlı yukarı fırlatma ana ekrana götürür (px/ms; eksi = yukarı).
const FIRLATMA_HIZI: f64 = -0.6;
/// Uygulama değiştirme için: ekran genişliğinin bu oranı kadar yol ya da bu hız (px/ms).
const DEGISTIR_YOL_ORANI: f64 = 0.2;
const DEGISTIR_HIZI: f64 = 0.4;

/// Uygulama açıkken alt kenardan başlayan hareketin niyeti.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Niyet {
    /// Hızlı yukarı fırlatma: ana ekran.
    AnaEkran,
    /// Yukarı sürükleyip bırakma: son uygulamalar.
    SonUygulamalar,
    /// Yana kaydırma: yandaki uygulamaya geç.
    Degistir,
    /// Yeterince çekilmedi: uygulamaya geri dön.
    Iptal,
}

/// Bir noktanın kenar bölgesinde olup olmadığı.
pub fn kenarda_mi(y: f64, yukseklik: f64) -> bool {
    y > yukseklik - KENAR_BOLGESI
}

/// Hareket sürerken niyet (ipucu ve ara görüntü için de kullanılır).
/// `dx`: yatay yol, `yukari`: yukarı yol (≥ 0), `vy`: dikey hız (px/ms).
pub fn niyet(dx: f64, yukari: f64, vy: f64) -> Niyet {
    if dx.abs() > YANA_ESIK && dx.abs() > yukari * YANA_ORAN {
        Niyet::Degistir
    } else if yukari < IPTAL_ESIGI {
        Niyet::Iptal
    } else if vy < FIRLATMA_HIZI {
        Niyet::AnaEkran
    } else {
        Niyet::SonUygulamalar
    }
}

/// Sürüklenen uygulamanın ölçeği: ekranın %55'i kadar yukarı çekilince 0.58'e iner.
pub fn uygulama_olcegi(yukari: f64, yukseklik: f64) -> f64 {
    let t = (yukari / (yukseklik * 0.55)).clamp(0.0, 1.0);
    1.0 - 0.42 * t
}

/// Parmak izi: başlangıç noktası ve hız için son noktalar.
#[derive(Clone, Debug)]
pub struct Iz {
    bas: (f64, f64),
    son: VecDeque<(f64, f64, f64)>,
}

impl Iz {
    /// `x`, `y` px; `t` ms.
    pub fn new(x: f64, y: f64, t: f64) -> Self {
        Iz {
            bas: (x, y),
            son: VecDeque::from([(x, y, t)]),
        }
    }

    pub fn ekle(&mut self, x: f64, y: f64, t: f64) {
        self.son.push_back((x, y, t));
        while self.son.len() > 2 && t - self.son[0].2 > HIZ_PENCERESI_MS {
            self.son.pop_front();
        }
    }

    /// Başlangıca göre (dx, dy).
    pub fn yol(&self) -> (f64, f64) {
        let (x, y, _) = *self.son.back().expect("iz boş olamaz");
        (x - self.bas.0, y - self.bas.1)
    }

    /// Son 90 ms'deki hız (px/ms).
    pub fn hiz(&self) -> (f64, f64) {
        let a = self.son.front().expect("iz boş olamaz");
        let b = self.son.back().expect("iz boş olamaz");
        let dt = (b.2 - a.2).max(1.0);
        ((b.0 - a.0) / dt, (b.1 - a.1) / dt)
    }

    /// Parmak kalktığında karar. `degistirilebilir`: o yönde başka uygulama var mı
    /// (`dx < 0` sonraki, `dx > 0` önceki). Yana kaydırma yetersizse iptal olur.
    pub fn birak(&self, genislik: f64, mut degistirilebilir: impl FnMut(i32) -> bool) -> Niyet {
        let (dx, dy) = self.yol();
        let (vx, vy) = self.hiz();
        match niyet(dx, (-dy).max(0.0), vy) {
            Niyet::Degistir => {
                let yon = if dx < 0.0 { 1 } else { -1 };
                let yeterli = dx.abs() > genislik * DEGISTIR_YOL_ORANI || vx.abs() > DEGISTIR_HIZI;
                if yeterli && degistirilebilir(yon) {
                    Niyet::Degistir
                } else {
                    Niyet::Iptal
                }
            }
            n => n,
        }
    }
}

#[cfg(test)]
mod testler {
    use super::*;

    /// (x, y) noktalarını `adim` ms aralıkla izler.
    fn iz(noktalar: &[(f64, f64)], adim: f64) -> Iz {
        let mut i = Iz::new(noktalar[0].0, noktalar[0].1, 0.0);
        for (k, (x, y)) in noktalar.iter().enumerate().skip(1) {
            i.ekle(*x, *y, k as f64 * adim);
        }
        i
    }

    #[test]
    fn kenar_bolgesi() {
        assert!(kenarda_mi(830.0, 844.0));
        assert!(!kenarda_mi(790.0, 844.0));
    }

    #[test]
    fn hizli_firlatma_ana_ekran() {
        // 200 px yukarı, son 90 ms'de hızlı
        let i = iz(
            &[
                (195.0, 830.0),
                (195.0, 760.0),
                (195.0, 680.0),
                (195.0, 630.0),
            ],
            16.0,
        );
        assert_eq!(i.birak(390.0, |_| true), Niyet::AnaEkran);
    }

    #[test]
    fn surukleyip_bekleme_son_uygulamalar() {
        // Aynı yol, ama parmak sonda 150 ms durmuş: hız sıfır
        let mut i = iz(&[(195.0, 830.0), (195.0, 700.0), (195.0, 630.0)], 16.0);
        i.ekle(195.0, 630.0, 100.0);
        i.ekle(195.0, 630.0, 250.0);
        assert_eq!(i.birak(390.0, |_| true), Niyet::SonUygulamalar);
    }

    #[test]
    fn kisa_cekme_iptal() {
        let i = iz(&[(195.0, 830.0), (195.0, 800.0)], 200.0);
        assert_eq!(i.birak(390.0, |_| true), Niyet::Iptal);
    }

    #[test]
    fn yana_kaydirma_degistirir() {
        let i = iz(&[(195.0, 830.0), (120.0, 820.0), (60.0, 815.0)], 30.0);
        let mut istenen = 0;
        let n = i.birak(390.0, |yon| {
            istenen = yon;
            true
        });
        assert_eq!(n, Niyet::Degistir);
        assert_eq!(istenen, 1, "sola kaydırma sonraki uygulamaya geçer");
    }

    #[test]
    fn yanda_uygulama_yoksa_iptal() {
        let i = iz(&[(195.0, 830.0), (120.0, 820.0), (60.0, 815.0)], 30.0);
        assert_eq!(i.birak(390.0, |_| false), Niyet::Iptal);
    }

    #[test]
    fn olcek_siniri() {
        assert_eq!(uygulama_olcegi(0.0, 844.0), 1.0);
        assert!((uygulama_olcegi(10_000.0, 844.0) - 0.58).abs() < 1e-9);
    }
}
