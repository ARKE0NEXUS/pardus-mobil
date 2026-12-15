# pardusm-kabuk

Pardus Mobil'in kendi mobil kabuğu (deneysel). İlk parça: **ana ekran** (launcher).
Mimari, protokoller ve yol: [`docs/KABUK-TASARIM.md`](../../docs/KABUK-TASARIM.md).
Davranış referansı: etkileşim prototipi (ana ekran + son uygulamalar).

- `src/lib.rs`: çizimden bağımsız çekirdek, birim testli
  - `yay`: sönümlü yay (k = 380, z = 0.82), bütün hareketlerin fiziği
  - `hareket`: alt kenar hareketinin niyeti (fırlat = ana ekran, sürükle-bırak = son
    uygulamalar, yana = uygulama değiştir)
  - `metin`: Türkçe arama (I/İ, şapkasız eşleşme), alfabe sırası, tarih
  - `duzen`: ana ekran sırası ve simge renkleri
- `src/main.rs`: GTK4 + gtk4-layer-shell istemcisi; ekranı `bottom` katmanında kaplar,
  uygulamalar onun üstünde açılır
- `veri/pardusm-kabuk.service`, `veri/pardusm-kabuk-oturum`: phoc üstünde oturum
  (Phosh ile çakışır, varsayılan olarak kapalı)

Derleme (Pardus 25 arm64, internetsiz, Pardus'un Rust paketleriyle):

    sudo ./scripts/uygulama-chroot-derle.sh cikti pardusm-kabuk

Telefonda denemek: `sudo systemctl start pardusm-kabuk.service`;
Phosh'a dönmek: `sudo systemctl start phosh.service`.
