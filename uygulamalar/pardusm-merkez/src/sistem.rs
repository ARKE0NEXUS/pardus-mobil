// Sistem durumunu okuyan, GTK'dan bağımsız yardımcılar (birim testli).

use std::fs;
use std::path::Path;
use std::process::Command;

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
