# Pardus Mobil kullanıcı kılavuzu

> Pardus Mobil geliştirme aşamasındadır. Günlük kullanılan tek telefonunuza
> kurmayın. Acil arama (112) ve VoLTE henüz gerçek cihazda **sınanmadı**.

## İlk açılış

- Kullanıcı adı: `pardus`. Varsayılan PIN/parola: `147147`.
- Kilit ekranında PIN'i girin. **Hoş Geldin** uygulaması açılır ve sizden
  varsayılan parolayı değiştirmenizi ister. Parolayı değiştirene kadar
  bu uyarı her açılışta görünür. Varsayılan parola herkesçe bilinir;
  telefonunuzu korumak için mutlaka değiştirin.
- İlk açılışta kök dosya sistemi kendiliğinden bölümün tamamına genişler.
  Bu yalnızca bir kez olur ve birkaç saniye sürer.
- Arayüz, saat dilimi (İstanbul) ve klavye Türkçedir.

## Arayüz (Phosh)

| Ne yapmak istiyorsunuz | Nasıl |
|---|---|
| Uygulama listesini açmak | Ekranın altından yukarı kaydırın |
| Hızlı ayarlar (Wi-Fi, mobil veri, parlaklık, el feneri) | Ekranın üstünden aşağı kaydırın |
| Açık uygulamalar arasında geçiş | Alttan yukarı kaydırıp bekleyin |
| Uygulamayı kapatmak | Açık uygulamalar görünümünde kartı yukarı atın |
| Ekran klavyesi | Metin alanına dokunun; alttaki klavye simgesiyle açılır/kapanır |
| Ekranı kilitlemek | Güç düğmesine kısa basın |
| Kilitliyken acil arama (112) | Kilit ekranındaki "Acil arama" düğmesi (gerçek telefonda henüz doğrulanmadı) |

## Deneysel: Pardus Mobil kabuğu

Pardus Mobil'in kendi kabuğu imajda kuruludur ama varsayılan değildir.

| Ne yapmak istiyorsunuz | Nasıl |
|---|---|
| Kabuğa geçmek | Uygulama ızgarasında **Pardus Mobil kabuğu**'na dokunun (Phosh kapanır, kabuk açılır) |
| Phosh'a dönmek | Kabuğun ızgarasında **Phosh'a dön**'e dokunun |
| Kilidi açmak | PIN'inizi tuşlayıp ✓'ye dokunun; harfli parola için "Harfli parola" |
| Ana ekrana dönmek | Alttaki çubuktan hızlıca yukarı kaydırın |
| Uygulamalar arasında geçiş | Alttaki çubukta sağa ya da sola kaydırın |
| Uygulama aramak | "Uygulama ara" kutusuna yazın ("isik" yazmak "Işık"ı da bulur) |
| Saati / takvimi açmak | Ana ekrandaki saate / tarihe dokunun |
| Ekranı kilitlemek | Güç düğmesine kısa basın |
| Telefonu kapatmak | Güç düğmesini 2 saniye basılı tutun |

Henüz olmayanlar: bildirimler, hızlı ayarlar (Wi-Fi vb. için Ayarlar uygulamasını kullanın),
son uygulamalar ekranı, kilitliyken acil arama. Bunlar gelene dek günlük kullanım için
Phosh önerilir. Üç kez yanlış PIN girilirse kilit ekranı bekletir (5, 10, 20 … saniye).

## Hazır uygulamalar

Telefon (Aramalar), Mesajlar (SMS/MMS ve Matrix), Kişiler, Web (tarayıcı),
Dosyalar, Metin Düzenleyici, Hesap Makinesi, Hava Durumu, Saatler (alarm,
kronometre), Takvim, Haritalar, Kamera, Resim Görüntüleyici, Belge
Görüntüleyici (PDF), Video Oynatıcı, Müzik, Ses Kaydedici, Uçbirim, E-posta
(Geary), Pardus Mobil Merkezi ve Yazılım (uygulama kurma ve güncelleme).

Yeni uygulamaları **Yazılım** uygulamasından kurabilirsiniz. Pardus
deposundaki ve **Flathub (Flatpak)** üzerindeki uygulamalar **Yazılım**'da
birlikte görünür (`flatpak install flathub ...` ile uçbirimden de kurulabilir).
Pardus deposundaki her uygulama telefon ekranına uymayabilir. Hazır gelen
uygulamaların hepsi telefon ekranına uyumludur.

## Güncellemeler ve güvenlik

- **Güvenlik güncellemeleri kendiliğinden kurulur.** Bunun için telefonun
  şarjda olması ve ölçülü olmayan (ör. Wi-Fi) bir bağlantıda olması gerekir;
  mobil veriniz harcanmaz. Telefon kendiliğinden yeniden başlamaz.
- Diğer güncellemeler için **Yazılım → Güncellemeler** sayfasını kullanın
  ya da uçbirimde: `sudo apt update && sudo apt full-upgrade`.
- **Güvenlik duvarı** varsayılan olarak açıktır: dışarıdan gelen
  bağlantılar reddedilir. İnternette gezinmek, arama, mesaj ve bağlantı
  paylaşımı etkilenmez. Kapatmak için (önerilmez):
  `sudo systemctl disable --now pardusm-guvenlik-duvari`.

## Bilgisayara USB ile bağlanmak

Telefonu USB kablosuyla bilgisayara takın. Bilgisayarda yeni bir ağ
bağlantısı görünür ve adres kendiliğinden alınır. Telefonun adresi
`172.16.42.1`'dir. SSH ile girmek için telefonda önce
`sudo apt install openssh-server` kurun, sonra bilgisayardan:
`ssh pardus@172.16.42.1`. SSH yalnızca USB bağlantısından açıktır.

## Sorun giderme

- **Donanım tanı aracı:** Uçbirimde `pardusm-tani` komutu modem, SIM,
  mobil veri, Wi-Fi, ses, Bluetooth, pil ve sensörleri denetler ve elle
  denenecek adımları listeler. Hiçbir ayarı değiştirmez. Hata
  bildirirken çıktısını ekleyin.
- **Kilit ekranı açılmıyor:** PIN'i değiştirdiyseniz yeni PIN'i kullanın.
  Varsayılan `147147`'dir.
- **Mobil veri çalışmıyor:** Ayarlar → Mobil Ağ'da APN ayarını denetleyin
  (APN çoğu operatör için kendiliğinden seçilir; seçilmezse
  operatörünüzün APN adını elle girin).

## Sık sorulan sorular

**WhatsApp, banka uygulamaları ya da başka Android uygulamaları çalışır mı?**
Hayır. Pardus Mobil bir Linux dağıtımıdır, Android uygulamalarını
çalıştıramaz. Android uygulamalarını çalıştıran Waydroid, Pardus
deposunda bulunmuyor ve henüz desteklenmiyor. Birçok hizmetin web sürümünü
Web tarayıcısından kullanabilirsiniz.

**Hangi telefonlara kurulabilir?**
Snapdragon 845 işlemcili bazı modellere (OnePlus 6/6T, Xiaomi Poco F1
vb.; liste için [cihazlar/sdm845/KURULUM.md](../cihazlar/sdm845/KURULUM.md))
ve bilgisayarda sanal telefona (QEMU). Durum çizelgesi:
[CIHAZLAR.md](CIHAZLAR.md).

**Android'e geri dönebilir miyim?**
Evet. Üreticinin resmî Android imajını fastboot ile yeniden yazarak
dönebilirsiniz. Ayrıntılar KURULUM.md dosyasının sonundadır.

**Kişisel verilerim bir yere gönderiliyor mu?**
Hayır. Pardus Mobil kendisi veri toplamaz. Yalnızca güncelleme denetimi
için Pardus deposuna bağlanır.

**Pardus Mobil resmî bir Pardus ürünü mü?**
Hayır. Pardus 25 üzerine kurulmuş bağımsız bir projedir. TÜBİTAK
ULAKBİM'in resmî ürünü değildir.

**Kaynak koduna nereden ulaşabilirim?**
[docs/KAYNAK-KODU.md](KAYNAK-KODU.md).
