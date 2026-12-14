# Güvenlik

Bir güvenlik açığı bulduysanız lütfen **herkese açık bir konu (issue) açmayın**.
GitHub'daki "Security → Report a vulnerability" bağlantısıyla gizli olarak bildirin.

Bildirimde şunları belirtin: etkilenen paket ve sürüm (`dpkg -l 'pardusm-*'`),
cihaz, açığın nasıl tekrarlanacağı ve olası etkisi.

## Bilinen durumlar

- İmajlar herkesin bildiği bir varsayılan parolayla (`147147`) gelir. Hoş Geldin
  uygulaması parola değiştirilene kadar ilerlemez ve her girişte hatırlatır.
- Disk şifreleme ve doğrulanmış önyükleme (verified boot) henüz yoktur.
- Önyükleyici kilidi açık telefonlara fiziksel erişimi olan biri sistemi değiştirebilir.
- Pardus Mobil deponun imza anahtarı yalnızca derleme makinesindedir; depo
  henüz yayımlanmamıştır.
