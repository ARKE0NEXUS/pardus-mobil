// Ana ekranın Wayland katmanı (wlr-layer-shell, layer-shell-qt ile).
#pragma once

class QWidget;

namespace katman {

// Compositor zwlr_layer_shell_v1 sunuyor mu? (Kısa ömürlü ayrı bir Wayland bağlantısıyla
// sorulur; Qt'nin iç API'lerine dokunulmaz.)
bool destekleniyor();

// Pencereyi ekranı kaplayan "bottom" katmanı yapar: uygulama pencereleri onun üstünde
// açılır, klavye yalnızca arama kutusuna dokununca alınır. Gösterilmeden ÖNCE çağrılır.
// Layer-shell yoksa (ör. GNOME masaüstünde geliştirme) false döner.
bool kur(QWidget *pencere);

}  // namespace katman
