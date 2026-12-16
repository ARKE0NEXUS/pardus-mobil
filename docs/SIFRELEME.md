# Disk şifreleme (LUKS) — deneysel

Pardus Mobil imajı isteğe bağlı olarak şifreli kök dosya sistemiyle derlenebilir.
Telefon açılırken, sistem başlamadan önce ekranda **unl0kr** dokunmatik klavyesi
çıkar ve disk parolası sorulur. Parola doğruysa açılış normal sürer.

```sh
PARDUSM_ENCRYPTED=1 sudo -E ./build.sh qemu      # ya da sdm845
./scripts/qemu-screenshots.sh                    # disk parolasını QMP ile yazar, Phosh'u sınar
```

GitHub Actions'ta: **Actions → İmaj → cihaz=qemu, sifreli=true**.

## Nasıl çalışır

| Adım | Nerede | Ne yapar |
|---|---|---|
| Paketler | `hooks/encrypt.sh` | `cryptsetup-initramfs` ve `unl0kr` ana kurulumdan sonra, `customize.sh` apt listelerini silmeden önce eklenir (unl0kr'nin initramfs kancası paket yapılandırılmadan çalışırsa çöktüğü için) |
| `hooks/encrypt.sh` | imaj içinde | `/etc/crypttab` (`pardusm_kok`, unl0kr anahtar betiği), `CRYPTSETUP=y`, QEMU için initramfs'e virtio ekran/klavye sürücüleri; initramfs yeniden üretilir ve içinde cryptsetup, unl0kr ve crypttab olduğu denetlenir |
| 5b/6 adımı | `build.sh` | küçültülmüş ext4 imaj, LUKS2 kabına (aes-xts-plain64, 512 bit, argon2id 4 tur / 256 MB) şifrelenerek yazılır |
| İlk açılış | `pardusm-genislet` | önce `cryptsetup resize`, sonra `resize2fs` |
| Denetim | `qemu-screenshots.sh`, `check-locale.sh` | şifreli imajı tanır (`LUKS` imzası); biri parolayı ekrana yazar, diğeri imajı salt okunur açar |

Disk parolası başlangıçta varsayılan PIN'dir (`config/pardusm.conf` → `PAROLA`).
unl0kr klavye düzeni `us`'tir; rakamlardan oluşan bir PIN her düzende aynı yazılır.

## Bilinen sınırlar (önemli)

1. **Bütün imajlar aynı birim anahtarını (volume key) paylaşır.** Parolayı
   değiştirmek (`cryptsetup luksChangeKey`) birim anahtarını değiştirmez. Aynı
   imajı indiren biri, LUKS başlığından birim anahtarını bildiği varsayılan
   parolayla çıkarabilir ve bu anahtar parola değişse bile geçerli kalır.
   Gerçek koruma için telefonda **ilk iş birim anahtarı yenilenmelidir**:
   ```sh
   sudo cryptsetup reencrypt --resilience checksum /dev/<kök-bölüm>
   ```
   (Çevrim içi çalışır, sistem açıkken yapılabilir; sürer ama yarıda kalırsa
   kaldığı yerden devam eder.) Ardından disk parolası değiştirilmelidir:
   `sudo cryptsetup luksChangeKey /dev/<kök-bölüm>`.
   Bu iki adım **Pardus Mobil Merkezi → Güvenlik → Disk şifreleme** bölümünden de
   yapılabilir (0.4.0; bölüm yalnızca kök dosya sistemi şifreliyse görünür). Merkez,
   anahtar yenilenene kadar "Birim anahtarı varsayılan" uyarısı gösterir ve açılışta
   doğrudan Güvenlik sekmesine gelir (0.4.1). Hoş Geldin de şifreli kökte, parola
   adımından sonra bu bölüme götüren isteğe bağlı bir "Disk Şifrelemesi" adımı
   gösterir (0.4.0). QEMU'daki
   şifreli sınama (`qemu-screenshots.sh`) ikisini de yardımcı üzerinden çalıştırır ve yeni
   parolanın açıp eskisinin açmadığını doğrular.
2. Kilit ekranı PIN'i ile disk parolası ayrıdır; biri değişince öteki değişmez.
3. sdm845 telefonlarda boot.img içindeki initramfs'in unl0kr ile dokunmatik ekranı
   açabildiği gerçek cihazda **denenmedi**. Gerçek telefona yalnızca QEMU'da
   sınanmış, şifresiz imajlar yazılmalıdır.
4. Şifreli imaj seyrek (sparse) değildir: rootfs dosyası şifresiz olana göre büyük
   yer kaplar ve fastboot ile yazması daha uzun sürer.
