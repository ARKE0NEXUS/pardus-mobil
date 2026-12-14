# Depo imza anahtarı: yedekleme ve değiştirme planı

Telefonlar Pardus Mobil deposundan (`yirmibes-mobil`) gelen paketlere, depo
`InRelease` dosyası bu anahtarla imzalı olduğu için güvenir. Anahtar
kaybolursa telefonlara güncelleme gönderilemez. Anahtar çalınırsa
saldırgan telefonlara zararlı paket gönderebilir.

## Bugünkü durum

- Anahtar `./scripts/depo-hazirla.sh` ile **parolasız, süresiz ed25519**
  olarak üretilir ve `/srv/pardusm/gpg` altında durur. Bu yalnızca yerel
  geliştirme için uygundur.
- Açık anahtar telefonlara iki yolla gider: imaj derlenirken
  `/usr/share/keyrings/pardusm-depo.gpg` dosyasına yazılır ve
  `pardusm-archive-keyring` paketiyle (pardusm-temel bunu çeker).
  Anahtar git deposunda tutulmaz. `paket-derle.sh` paketi derlerken
  yerel depodaki açık anahtarı koyar.

## Yedekleme

```sh
./scripts/anahtar-yedekle.sh yedekle /media/usb/pardusm-depo-anahtari.gpg
```

Yedek AES256 ve parolayla şifrelenir. Parmak izini ve yedeğin yerini
ayrıca kâğıda yazın. Geri yükleme:
`./scripts/anahtar-yedekle.sh geri-yukle <dosya>`.

## Herkese açık dağıtımdan önce yapılacaklar

1. Çevrimdışı bir makinede **parolalı** bir ana anahtar (yalnızca sertifika)
   ve ondan **imzalama alt anahtarı** üretin. Alt anahtarın süresi 2 yıl olsun.
2. Derleme makinesine yalnızca alt anahtarı aktarın
   (`gpg --export-secret-subkeys`). Ana anahtar çevrimdışı kalır.
3. Ana anahtarın parmak izini README'de, sürüm notlarında ve proje
   sitesinde yayımlayın; kullanıcı bağımsız bir kaynaktan doğrulayabilsin.
4. Uzun vadede: Pardus ekibi kabul ederse depo Pardus altyapısına taşınır ve
   Pardus'un imza anahtarıyla imzalanır.

## Anahtar değiştirme (rotasyon)

Eski anahtarın süresi dolmadan **en az 3 ay önce**:

1. Yeni anahtarı üretin.
2. `pardusm-archive-keyring` paketinin yeni sürümünü **iki anahtarı birden**
   içerecek biçimde yayımlayın (`pardusm-depo.gpg` dosyasına iki anahtar
   da yazılır) ve depoyu hâlâ eski anahtarla imzalayın.
3. Telefonların çoğu bu paketi aldıktan sonra (en az 1 ay) depoyu yeni
   anahtarla imzalamaya başlayın (`depo/conf/distributions` içinde
   `SignWith: <yeni parmak izi>`).
4. Bir sonraki keyring sürümünden eski anahtarı çıkarın.

## Anahtar ele geçirilirse

1. Depoyu hemen durdurun (sunucudan kaldırın).
2. Yeni anahtar üretin. Telefonlar eski anahtarla imzalı paketlere güvenmeye
   devam edeceği için **elle müdahale gerekir**: yeni keyring paketini ve
   talimatı proje sitesinde ve README'de yayımlayın.
3. SECURITY.md'deki iletişim yoluyla kullanıcıları bilgilendirin.
