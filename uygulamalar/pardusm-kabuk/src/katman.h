// Kabuk yüzeylerinin Wayland katmanı (wlr-layer-shell, layer-shell-qt ile).
#pragma once

class QWidget;

namespace katman {

enum class Yuzey {
    // Ekranı kaplayan "bottom" katmanı: uygulama pencereleri onun üstünde açılır; klavye
    // yalnızca arama kutusuna dokununca alınır.
    AnaEkran,
    // Alt kenarda, "top" katmanında ince şerit; yüksekliği kadar yer ayırır (uygulamalar
    // üstünde biter), klavye almaz.
    Gezinme,
    // Üst kenarda durum çubuğu; yüksekliği kadar yer ayırır, klavye almaz.
    Panel,
    // Kilit ekranı: "overlay" katmanında her şeyin üstünde, ayrılmış bölgeleri de kaplar,
    // klavyeyi tek başına alır.
    Kilit,
    // Bildirim balonu: üst çubuğun hemen altında yüzen kart; yer ayırmaz, klavye almaz.
    Bildirim,
    // Bildirim ve hızlı ayarlar çekmecesi: "overlay" katmanında, odak istendiğinde klavye alır.
    Cekmece,
    // Son uygulamalar (görev değiştirici): "overlay" katmanında, odak istendiğinde klavye alır.
    Son,
};

// Compositor zwlr_layer_shell_v1 sunuyor mu? (Kısa ömürlü ayrı bir Wayland bağlantısıyla
// sorulur; Qt'nin iç API'lerine dokunulmaz.)
bool destekleniyor();

// Pencereyi katman yüzeyi yapar; gösterilmeden ÖNCE çağrılır. Layer-shell yoksa (ör. GNOME
// masaüstünde geliştirme) false döner.
bool kur(QWidget *pencere, Yuzey yuzey);

// Ana ekran yüzeyini uygulama pencerelerinin üstüne (LayerTop) ya da altına (LayerBottom)
// alır. phoc gibi küçültülen pencereleri gizlemeyen compositor'lerde ana ekrana dönüş için.
void one_al(QWidget *pencere, bool ustte);

}  // namespace katman
