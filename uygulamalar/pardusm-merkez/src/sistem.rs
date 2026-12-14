// Sistem durumunu okuyan, GTK'dan bağımsız yardımcılar (birim testli).

use std::fs;
use std::io::Write;
use std::path::Path;
use std::process::{Command, Stdio};

pub const YARDIMCI: &str = "/usr/libexec/pardusm-merkez-yardimci";
const VARSAYILAN_PAROLA: &str = "/run/pardusm/varsayilan-parola";
const DUVAR_BIRIMI: &str = "pardusm-guvenlik-duvari.service";

pub struct Bilgiler {
    pub sistem: String,
    pub cihaz: String,
    pub cekirdek: String,
    pub bellek: String,
    pub depolama: String,
}

fn oku(yol: &str) -> Option<String> {
    fs::read_to_string(yol).ok()
}

fn calistir(program: &str, argumanlar: &[&str]) -> Option<String> {
    let cikti = Command::new(program).args(argumanlar).output().ok()?;
    Some(String::from_utf8_lossy(&cikti.stdout).trim().to_string())
}

/// /etc/os-release içinden PRETTY_NAME (tırnaklar ayıklanır).
pub fn os_release_adi(icerik: &str) -> Option<String> {
    icerik.lines().find_map(|satir| {
        satir
            .strip_prefix("PRETTY_NAME=")
            .map(|d| d.trim().trim_matches('"').to_string())
    })
}

/// /proc/meminfo içinden MemTotal, insan okunur (ör. "5,6 GB").
pub fn toplam_bellek(meminfo: &str) -> Option<String> {
    let kb: f64 = meminfo
        .lines()
        .find(|s| s.starts_with("MemTotal:"))?
        .split_whitespace()
        .nth(1)?
        .parse()
        .ok()?;
    Some(gb_bicimle(kb * 1024.0))
}

/// Türkçe ondalık ayırıcıyla GB (ör. 5.6e9 bayt -> "5,2 GB").
pub fn gb_bicimle(bayt: f64) -> String {
    format!("{:.1} GB", bayt / 1024f64.powi(3)).replace('.', ",")
}

/// `df -B1 --output=size,avail /` çıktısından "boş X / toplam Y".
pub fn depolama_ozeti(df: &str) -> Option<String> {
    let satir = df.lines().nth(1)?;
    let mut parcalar = satir.split_whitespace();
    let toplam: f64 = parcalar.next()?.parse().ok()?;
    let bos: f64 = parcalar.next()?.parse().ok()?;
    Some(format!(
        "{} boş / {} toplam",
        gb_bicimle(bos),
        gb_bicimle(toplam)
    ))
}

/// Uçbirim renk kodlarını (ESC [ ... harf) ayıklar.
pub fn renk_kodlarini_ayikla(metin: &str) -> String {
    let mut sonuc = String::with_capacity(metin.len());
    let mut karakterler = metin.chars().peekable();
    while let Some(k) = karakterler.next() {
        if k == '\u{1b}' && karakterler.peek() == Some(&'[') {
            karakterler.next();
            for s in karakterler.by_ref() {
                if s.is_ascii_alphabetic() {
                    break;
                }
            }
        } else {
            sonuc.push(k);
        }
    }
    sonuc
}

/// `apt-config dump` çıktısında APT::Periodic::Unattended-Upgrade değeri.
/// Değer yoksa ya da "0" ise kapalıdır.
pub fn otomatik_guncelleme_degeri(dump: &str) -> bool {
    dump.lines()
        .rev()
        .find_map(|s| s.strip_prefix("APT::Periodic::Unattended-Upgrade "))
        .map(|d| d.trim().trim_end_matches(';').trim_matches('"'))
        .is_some_and(|d| d != "0" && !d.is_empty())
}

/// unattended-upgrades günlüğündeki son satırın tarihi ("2026-12-14 10:00").
pub fn son_gunluk_tarihi(gunluk: &str) -> Option<String> {
    gunluk.lines().rev().find_map(|satir| {
        let tarih = satir.get(..16)?;
        let b = tarih.as_bytes();
        let bicim = b[4] == b'-' && b[7] == b'-' && b[10] == b' ' && b[13] == b':';
        bicim.then(|| tarih.to_string())
    })
}

/// `apt list --upgradable` çıktısındaki güncellenebilir paket sayısı
/// ("Listing..." başlığı ve uyarılar sayılmaz).
pub fn guncellenebilir_sayisi(cikti: &str) -> usize {
    cikti
        .lines()
        .filter(|s| s.contains('/') && s.contains("[upgradable"))
        .count()
}

pub fn son_otomatik_guncelleme() -> Option<String> {
    oku("/var/log/unattended-upgrades/unattended-upgrades.log").and_then(|g| son_gunluk_tarihi(&g))
}

/// Yerel apt önbelleğine göre bekleyen güncelleme sayısı (ağa çıkmaz).
pub fn bekleyen_guncellemeler() -> Option<usize> {
    let cikti = Command::new("apt")
        .args(["list", "--upgradable"])
        .env("LC_ALL", "C")
        .output()
        .ok()?;
    cikti
        .status
        .success()
        .then(|| guncellenebilir_sayisi(&String::from_utf8_lossy(&cikti.stdout)))
}

pub fn bilgiler() -> Bilgiler {
    let sistem = oku("/etc/os-release")
        .and_then(|i| os_release_adi(&i))
        .unwrap_or_else(|| "Bilinmiyor".into());
    let cihaz = oku("/proc/device-tree/model")
        .or_else(|| oku("/sys/class/dmi/id/product_name"))
        .map(|s| {
            s.trim_matches(|c: char| c == '\0' || c.is_whitespace())
                .to_string()
        })
        .filter(|s| !s.is_empty())
        .unwrap_or_else(|| "Bilinmiyor".into());
    let cekirdek = oku("/proc/sys/kernel/osrelease")
        .map(|s| s.trim().to_string())
        .unwrap_or_else(|| "Bilinmiyor".into());
    let bellek = oku("/proc/meminfo")
        .and_then(|i| toplam_bellek(&i))
        .unwrap_or_else(|| "Bilinmiyor".into());
    let depolama = calistir("df", &["-B1", "--output=size,avail", "/"])
        .and_then(|c| depolama_ozeti(&c))
        .unwrap_or_else(|| "Bilinmiyor".into());
    Bilgiler {
        sistem,
        cihaz,
        cekirdek,
        bellek,
        depolama,
    }
}

pub fn guvenlik_duvari_acik() -> bool {
    calistir("systemctl", &["is-active", DUVAR_BIRIMI]).as_deref() == Some("active")
}

pub fn otomatik_guncelleme_acik() -> bool {
    calistir("apt-config", &["dump", "APT::Periodic::Unattended-Upgrade"])
        .is_some_and(|c| otomatik_guncelleme_degeri(&c))
}

pub fn varsayilan_parola_mi() -> bool {
    Path::new(VARSAYILAN_PAROLA).exists()
}

pub fn ssh_kurulu() -> bool {
    Path::new("/usr/sbin/sshd").exists()
}

/// usb0 arayüzünün IPv4 adresi (pardusm-usb-ag bağlıyken 172.16.42.1).
pub fn usb_ag_adresi() -> Option<String> {
    let cikti = calistir("ip", &["-4", "-o", "addr", "show", "dev", "usb0"])?;
    cikti
        .split_whitespace()
        .skip_while(|s| *s != "inet")
        .nth(1)
        .map(|a| a.split('/').next().unwrap_or(a).to_string())
}

/// Yardımcıyı pkexec ile çalıştırır. İptal ya da hata metin olarak döner.
pub fn yetkili_calistir(islem: &str) -> Result<(), String> {
    let cikti = Command::new("pkexec")
        .arg(YARDIMCI)
        .arg(islem)
        .output()
        .map_err(|e| format!("pkexec çalıştırılamadı: {e}"))?;
    match cikti.status.code() {
        Some(0) => Ok(()),
        Some(126) | Some(127) => Err("yetki verilmedi".into()),
        _ => Err(String::from_utf8_lossy(&cikti.stderr).trim().to_string()),
    }
}

/// Kilit ekranı PIN'i kuralları (yardımcıdaki pin_gecerli ile aynı):
/// 6-12 rakam, varsayılan ya da basit dizi değil, hep aynı rakam değil.
pub fn pin_denetle(pin: &str) -> Result<(), &'static str> {
    if pin.is_empty() || !pin.chars().all(|c| c.is_ascii_digit()) {
        return Err("PIN yalnızca rakamlardan oluşmalı");
    }
    if !(6..=12).contains(&pin.len()) {
        return Err("PIN 6 ile 12 rakam arasında olmalı");
    }
    const BASIT: [&str; 9] = [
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
    if BASIT.contains(&pin) {
        return Err("Bu PIN çok kolay tahmin edilir");
    }
    let ilk = pin.as_bytes()[0];
    if pin.bytes().all(|b| b == ilk) {
        return Err("PIN hep aynı rakamdan oluşamaz");
    }
    Ok(())
}

/// PIN'i yetkili yardımcıyla ayarlar; PIN komut satırında değil standart
/// girdiden gider (işlem listesinde görünmesin).
pub fn pin_ayarla(pin: String) -> Result<(), String> {
    pin_denetle(&pin).map_err(str::to_string)?;
    let mut surec = Command::new("pkexec")
        .arg(YARDIMCI)
        .arg("pin-ayarla")
        .stdin(Stdio::piped())
        .stdout(Stdio::null())
        .stderr(Stdio::piped())
        .spawn()
        .map_err(|e| format!("pkexec çalıştırılamadı: {e}"))?;
    if let Some(mut girdi) = surec.stdin.take() {
        writeln!(girdi, "{pin}").map_err(|e| e.to_string())?;
    }
    let cikti = surec.wait_with_output().map_err(|e| e.to_string())?;
    match cikti.status.code() {
        Some(0) => Ok(()),
        Some(126) | Some(127) => Err("yetki verilmedi".into()),
        _ => Err(String::from_utf8_lossy(&cikti.stderr).trim().to_string()),
    }
}

pub fn tani_raporu() -> String {
    match Command::new("pardusm-tani").output() {
        Ok(c) => {
            let mut metin = String::from_utf8_lossy(&c.stdout).to_string();
            metin.push_str(&String::from_utf8_lossy(&c.stderr));
            renk_kodlarini_ayikla(&metin)
        }
        Err(e) => format!("pardusm-tani çalıştırılamadı: {e}\n(pardusm-tani paketi kurulu mu?)"),
    }
}

#[cfg(test)]
mod testler {
    use super::*;

    #[test]
    fn os_release() {
        let i = "NAME=\"Pardus\"\nPRETTY_NAME=\"Pardus 25\"\nID=pardus\n";
        assert_eq!(os_release_adi(i).as_deref(), Some("Pardus 25"));
        assert_eq!(os_release_adi("ID=x"), None);
    }

    #[test]
    fn bellek() {
        let m = "MemTotal:        5872025 kB\nMemFree: 1 kB\n";
        assert_eq!(toplam_bellek(m).as_deref(), Some("5,6 GB"));
        assert_eq!(toplam_bellek("bozuk"), None);
    }

    #[test]
    fn depolama() {
        let df = "     1B-blocks        Avail\n 64000000000 32000000000\n";
        assert_eq!(
            depolama_ozeti(df).as_deref(),
            Some("29,8 GB boş / 59,6 GB toplam")
        );
        assert_eq!(depolama_ozeti("başlık\n"), None);
    }

    #[test]
    fn renk_kodlari() {
        assert_eq!(
            renk_kodlarini_ayikla("\u{1b}[1;32mTAMAM\u{1b}[0m modem"),
            "TAMAM modem"
        );
        assert_eq!(renk_kodlarini_ayikla("düz metin"), "düz metin");
    }

    #[test]
    fn gunluk_tarihi() {
        let g = "2026-12-13 09:00:01,100 INFO Başladı\n\
                 2026-12-14 10:15:42,512 INFO No packages found\n\
                 bozuk satır\n";
        assert_eq!(son_gunluk_tarihi(g).as_deref(), Some("2026-12-14 10:15"));
        assert_eq!(son_gunluk_tarihi(""), None);
        assert_eq!(son_gunluk_tarihi("kısa\n"), None);
    }

    #[test]
    fn guncellenebilir() {
        let c = "Listing...\n\
                 phosh/yirmibes-deb 0.44.1-1 arm64 [upgradable from: 0.44.0-1]\n\
                 libc6/yirmibes-deb 2.41-13 arm64 [upgradable from: 2.41-12]\n";
        assert_eq!(guncellenebilir_sayisi(c), 2);
        assert_eq!(guncellenebilir_sayisi("Listing...\n"), 0);
    }

    #[test]
    fn pin_kurallari() {
        assert!(pin_denetle("482913").is_ok());
        assert!(pin_denetle("120982041").is_ok());
        assert!(pin_denetle("").is_err());
        assert!(pin_denetle("12a456").is_err());
        assert!(pin_denetle("48291").is_err());
        assert!(pin_denetle("4829134829134").is_err());
        assert!(pin_denetle("147147").is_err());
        assert!(pin_denetle("123456").is_err());
        assert!(pin_denetle("000000").is_err());
        assert!(pin_denetle("٤٨٢٩١٣").is_err());
    }

    #[test]
    fn otomatik_guncelleme() {
        assert!(otomatik_guncelleme_degeri(
            "APT::Periodic::Unattended-Upgrade \"1\";\n"
        ));
        assert!(!otomatik_guncelleme_degeri(
            "APT::Periodic::Unattended-Upgrade \"0\";\n"
        ));
        assert!(!otomatik_guncelleme_degeri(""));
        // Sonraki dosya öncekini ezer (53pardusm-kullanici 52'yi ezer)
        assert!(!otomatik_guncelleme_degeri(
            "APT::Periodic::Unattended-Upgrade \"1\";\nAPT::Periodic::Unattended-Upgrade \"0\";\n"
        ));
    }
}
