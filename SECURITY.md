# Güvenlik Politikası

## Güvenlik Açığı Bildirimi

Bir güvenlik açığı bulduysanız lütfen **herkese açık bir konu (issue) veya pull request açmayın**.
GitHub deposundaki **Security → Advisories → Report a vulnerability** bağlantısıyla gizli olarak bildirin.

Bildirimde şunları belirtin:
- Etkilenen paket/uygulama ve sürüm (`dpkg -l 'pardusm-*'`)
- Hedef cihaz veya mimari (`sdm845`, `qemu`, `qemu-amd64`, `amd64-uefi`)
- Açığın tekrarlanma adımları veya kavram kanıtı (PoC)
- Olası etki ve varsa çözüm önerisi

### Yanıt Hedefleri (SLA)
- **İlk geri dönüş:** En geç 72 saat içinde bildirim onayı.
- **Kritik güvenlik açıkları:** Yama ve sürüm yayımı hedefi `< 7 gün` (`docs/ANA-PLAN.md` `DR2` / `Y1.22`).
- **Koordineli açıklama:** Düzeltme yayımlandıktan sonra güvenlik bülteni kamuya açık paylaşılır.

## Mevcut Güvenlik Katmanları ve Bilinen Sınırlar

### Etkin Korumalar
- **Zorunlu parola değişimi:** Varsayılan PIN (`147147`) değiştirilene kadar Hoş Geldin ilerlemez ve `pardusm-parola-denetle` her girişte uyarır.
- **Kilit ekranı korumaları (`pardusm-kabuk 0.6.0`):** PAM doğrulama, yeniden başlatmalar arasında kalıcı artan PIN beklemesi (`kilit_durumu.cpp`) ve kilitliyken bildirim gizliliği / hassas hızlı ayar sınırı (`K2.15`, `G1.05`).
- **Ağ ve güncelleme güvenliği:** `pardusm-guvenlik` ile `nftables` güvenlik duvarı (gelen bağlantılar varsayılan kapalı) ve yalnızca Pardus güvenlik deposundan otomatik güvenlik yamaları.
- **Deneysel disk şifreleme (`LUKS2` + `unl0kr`):** `PARDUSM_SIFRELI=1` ile üretilir; `pardusm-merkez` üzerinden birim anahtarı yenileme (`cryptsetup reencrypt`) ve parola değişimi desteklenir ([`docs/SIFRELEME.md`](docs/SIFRELEME.md)).
- **Bellek ve tedarik zinciri güvencesi:** C++ kabukta `-Werror`, `clang-tidy`, `ASan/UBSan` ve 4 `libFuzzer` hedefi; Rust uygulamaları Pardus 25 chroot'unda internetsiz derlenir; dış paketler GPG `InRelease` + parmak izi + SHA256 zinciriyle alınır.

### Bilinen Sınırlar (Geliştirme Aşaması)
- **Doğrulanmış önyükleme (`dm-verity` / AVB2 / Secure Boot):** Planlı (`docs/ANA-PLAN.md` `S1.04`, `G1.03`, `E25.01`); henüz varsayılan imajda etkin değildir.
- **Önyükleyici kilidi açık cihazlar:** Fiziksel erişimi olan bir saldırgan, kilidi açık telefonlarda önyükleme bölümünü değiştirebilir.
- **BFU/AFU dosya düzeyinde şifreleme (`fscrypt` v2):** `LUKS2` tam disk şifreleme deneysel olarak mevcuttur; BFU'da alarm/112/AFAD uyarısı çalıştıran `fscrypt` v2 ayrımı yol haritasındadır (`E5.06`, `DR5.10`).
- **Depo imza anahtarı:** Geliştirme anahtarı henüz yerel/CI amaçlıdır; halka açık dağıtım öncesi çevrimdışı kök + HSM/YubiKey alt anahtar düzenine geçilecektir ([`docs/DEPO-ANAHTARI.md`](docs/DEPO-ANAHTARI.md)).
