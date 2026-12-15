// Uygulama listesi: freedesktop "Desktop Entry" belirtimine göre .desktop dosyaları.
// https://specifications.freedesktop.org/desktop-entry-spec/latest/
// Qt'den bağımsızdır; birim testleriyle sınanır.
#pragma once

#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace kabuk::masaustu {

struct Uygulama {
    std::string kimlik;          // masaüstü dosyası kimliği: "org.gnome.Calls.desktop"
    std::string dosya;           // tam yol
    std::string ad;              // yerelleştirilmiş Name
    std::string genel_ad;        // GenericName
    std::string aciklama;        // Comment
    std::string simge;           // Icon (tema adı ya da mutlak yol)
    std::string exec;            // Exec (genel kaçışları çözülmüş)
    std::string calisma_dizini;  // Path
    std::string wm_sinifi;       // StartupWMClass (pencerenin app_id'si dosya adından farklıysa)
    std::vector<std::string> anahtar_sozcukler;  // Keywords
    bool terminal = false;

    // Arama alanları: ad, genel ad, açıklama, anahtar sözcükler, komut, kimlik
    std::vector<std::string> arama_alanlari() const;
};

struct Ortam {
    std::vector<std::string> diller;       // öncelik sırasıyla: {"tr_TR", "tr"}
    std::vector<std::string> masaustleri;  // XDG_CURRENT_DESKTOP: {"PardusM", "GNOME"}
    std::function<bool(const std::string &)> calistirilabilir;  // TryExec denetimi
};

// Ortam değişkenlerinden (LC_ALL / LC_MESSAGES / LANG, XDG_CURRENT_DESKTOP, PATH).
Ortam ortamdan();

// $XDG_DATA_HOME/applications ve $XDG_DATA_DIRS/*/applications, öncelik sırasıyla.
std::vector<std::string> uygulama_dizinleri();

// Bir .desktop dosyasının metninden uygulama; gösterilmeyecekse (Hidden, NoDisplay,
// OnlyShowIn/NotShowIn, TryExec, Type≠Application, Exec yok) boş.
std::optional<Uygulama> coz(const std::string &metin, const std::string &kimlik,
                            const std::string &dosya, const Ortam &ortam);

// Dizinlerdeki uygulamalar. Aynı kimlik birden çok dizinde varsa öncelikli dizindeki
// geçerlidir (oradaki Hidden=true ötekini de gizler).
std::vector<Uygulama> tara(const std::vector<std::string> &dizinler, const Ortam &ortam);

// Exec satırından argüman listesi: tırnaklar ve alan kodları (%f %u %i %c %k %%) çözülür;
// dosya/adres verilmediğinden %f %F %u %U atılır. Hatalı tırnakta boş.
std::vector<std::string> komut(const Uygulama &u);

}  // namespace kabuk::masaustu
