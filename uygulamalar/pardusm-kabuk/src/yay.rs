//! Sönümlü yay: kabuktaki bütün hareketlerin fiziği.
//!
//! Etkileşim prototipiyle (docs/KABUK-TASARIM.md) birebir aynı model: sertlik `k`,
//! sönüm oranı `z` (1 = kritik sönüm), sönüm katsayısı `c = 2·√k·z`. Parmak bırakıldığında
//! değer hedefe, parmağın hızını taşıyarak yayla gider; böylece hareket kesintisiz olur.
//! Tümleme 240 Hz alt adımlarla yarı örtük Euler'dir: kare süresi oynasa da sonuç aynı kalır.

/// Yay ayarı.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Yay {
    /// Sertlik (k, 1/s²).
    pub sertlik: f64,
    /// Sönüm oranı (z): 1 kritik, < 1 hafif taşma, > 1 ağır.
    pub sonum: f64,
}

impl Default for Yay {
    /// Prototipteki varsayılan: k = 380, z = 0.82 (≈ %1 taşma, ≈ 0.3 sn yerleşme).
    fn default() -> Self {
        Yay {
            sertlik: 380.0,
            sonum: 0.82,
        }
    }
}

/// Yayla hareket eden tek bir değer (ölçek, konum, saydamlık…).
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Deger {
    pub konum: f64,
    pub hiz: f64,
    pub hedef: f64,
}

impl Deger {
    pub fn new(konum: f64, hedef: f64) -> Self {
        Deger {
            konum,
            hiz: 0.0,
            hedef,
        }
    }

    pub fn durgun(&self) -> bool {
        self.konum == self.hedef && self.hiz == 0.0
    }
}

/// Alt adım sıklığı (Hz) ve en uzun kare (sn): uygulama takılırsa sıçrama olmasın.
const ALT_ADIM_HZ: f64 = 240.0;
const EN_UZUN_KARE: f64 = 0.05;

impl Yay {
    /// `d`'yi `dt` saniye ilerletir. Değer, hedefe `esik` kadar yaklaşıp hızı da
    /// `esik × 10`'un altına düşünce hedefe oturtulur ve `true` (durdu) döner.
    /// Eşik: piksel değerleri için 0.4, oranlar (ölçek, saydamlık) için 0.0008 uygundur.
    pub fn ilerlet(&self, d: &mut Deger, dt: f64, esik: f64) -> bool {
        let dt = dt.clamp(0.0, EN_UZUN_KARE);
        let c = 2.0 * self.sertlik.sqrt() * self.sonum;
        let n = (dt * ALT_ADIM_HZ).ceil().max(1.0) as u32;
        let h = dt / f64::from(n);
        for _ in 0..n {
            d.hiz += (self.sertlik * (d.hedef - d.konum) - c * d.hiz) * h;
            d.konum += d.hiz * h;
        }
        if (d.hedef - d.konum).abs() < esik && d.hiz.abs() < esik * 10.0 {
            d.konum = d.hedef;
            d.hiz = 0.0;
            return true;
        }
        false
    }
}

#[cfg(test)]
mod testler {
    use super::*;

    /// 60 Hz karelerle durana dek ilerletir: (süre, en büyük konum)
    fn kos(yay: Yay, mut d: Deger, esik: f64) -> (f64, f64) {
        let mut t = 0.0;
        let mut enb = d.konum;
        while !yay.ilerlet(&mut d, 1.0 / 60.0, esik) {
            t += 1.0 / 60.0;
            enb = enb.max(d.konum);
            assert!(t < 5.0, "yay durmadı: {d:?}");
        }
        assert_eq!(d.konum, d.hedef);
        (t, enb)
    }

    #[test]
    fn varsayilan_yay_hizla_yerlesir_ve_az_tasar() {
        let (t, enb) = kos(Yay::default(), Deger::new(0.0, 1.0), 0.0008);
        assert!(t < 0.6, "yerleşme {t} sn");
        // z = 0.82 için kuramsal taşma exp(-πz/√(1-z²)) ≈ %1.1
        assert!(enb > 1.005 && enb < 1.02, "taşma {enb}");
    }

    #[test]
    fn kritik_sonumde_tasma_yok() {
        let yay = Yay {
            sertlik: 380.0,
            sonum: 1.0,
        };
        let (_, enb) = kos(yay, Deger::new(0.0, 1.0), 0.0008);
        assert!(enb <= 1.0 + 1e-9, "taşma {enb}");
    }

    #[test]
    fn parmak_hizi_tasinir() {
        // Hedefe doğru fırlatılan değer, duran değerden daha önce hedefi geçer
        let yay = Yay::default();
        let mut duran = Deger::new(0.0, 100.0);
        let mut atilan = Deger {
            hiz: 2000.0,
            ..duran
        };
        yay.ilerlet(&mut duran, 0.05, 0.4);
        yay.ilerlet(&mut atilan, 0.05, 0.4);
        assert!(
            atilan.konum > duran.konum + 30.0,
            "{} / {}",
            atilan.konum,
            duran.konum
        );
    }

    #[test]
    fn kare_suresi_sonucu_degistirmez() {
        let yay = Yay::default();
        let mut a = Deger::new(0.0, 1.0);
        let mut b = a;
        for _ in 0..12 {
            yay.ilerlet(&mut a, 1.0 / 60.0, 0.0);
        }
        for _ in 0..24 {
            yay.ilerlet(&mut b, 1.0 / 120.0, 0.0);
        }
        assert!(
            (a.konum - b.konum).abs() < 1e-3,
            "{} / {}",
            a.konum,
            b.konum
        );
    }

    #[test]
    fn uzun_kare_sicratmaz() {
        // Takılan bir kare (1 sn) en fazla 50 ms sayılır
        let yay = Yay::default();
        let mut d = Deger::new(0.0, 1.0);
        yay.ilerlet(&mut d, 1.0, 0.0);
        let mut e = Deger::new(0.0, 1.0);
        yay.ilerlet(&mut e, 0.05, 0.0);
        assert_eq!(d, e);
    }
}
