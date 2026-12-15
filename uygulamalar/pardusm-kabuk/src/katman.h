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
};

// Compositor zwlr_layer_shell_v1 sunuyor mu? (Kısa ömürlü ayrı bir Wayland bağlantısıyla
// sorulur; Qt'nin iç API'lerine dokunulmaz.)
bool destekleniyor();

// Pencereyi katman yüzeyi yapar; gösterilmeden ÖNCE çağrılır. Layer-shell yoksa (ör. GNOME
// masaüstünde geliştirme) false döner.
bool kur(QWidget *pencere, Yuzey yuzey);

}  // namespace katman
