#include "masaustu.h"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <sys/stat.h>
#include <system_error>
#include <unistd.h>

namespace fs = std::filesystem;

namespace kabuk::masaustu {

namespace {

std::string ortam(const char *ad)
{
    const char *d = std::getenv(ad);
    return d ? d : "";
}

std::vector<std::string> bol(const std::string &s, char ayrac)
{
    std::vector<std::string> o;
    std::string p;
    std::istringstream g(s);
    while (std::getline(g, p, ayrac))
        if (!p.empty())
            o.push_back(p);
    return o;
}

std::string kirp(const std::string &s)
{
    const auto bas = s.find_first_not_of(" \t");
    if (bas == std::string::npos)
        return {};
    return s.substr(bas, s.find_last_not_of(" \t") - bas + 1);
}

// Genel kaçışlar: \s \n \t \r \\ (liste değerlerinde \; ayrıca korunur)
std::string kacis_coz(const std::string &s, bool liste = false)
{
    std::string o;
    for (std::size_t i = 0; i < s.size(); ++i) {
        if (s[i] != '\\' || i + 1 == s.size()) {
            o.push_back(s[i]);
            continue;
        }
        const char c = s[++i];
        switch (c) {
        case 's': o.push_back(' '); break;
        case 'n': o.push_back('\n'); break;
        case 't': o.push_back('\t'); break;
        case 'r': o.push_back('\r'); break;
        case '\\': o.push_back('\\'); break;
        case ';':
            if (liste) {
                o.push_back('\x1f');  // bölmeden sonra ';' olur
                break;
            }
            [[fallthrough]];
        default:
            o.push_back('\\');
            o.push_back(c);
        }
    }
    return o;
}

std::vector<std::string> liste(const std::string &ham)
{
    std::vector<std::string> o = bol(kacis_coz(ham, true), ';');
    for (auto &s : o)
        std::replace(s.begin(), s.end(), '\x1f', ';');
    return o;
}

bool dogru(const std::string &s)
{
    return s == "true";
}

bool dosya_calisir_mi(const std::string &yol)
{
    struct stat st{};
    return ::stat(yol.c_str(), &st) == 0 && S_ISREG(st.st_mode) && ::access(yol.c_str(), X_OK) == 0;
}

bool calistirilabilir_mi(const std::string &ad)
{
    if (ad.empty())
        return false;
    if (ad.find('/') != std::string::npos)
        return dosya_calisir_mi(ad);
    std::string yol;
    for (const auto &d : bol(ortam("PATH"), ':')) {
        yol.assign(d).append(1, '/').append(ad);
        if (dosya_calisir_mi(yol))
            return true;
    }
    return false;
}

}  // namespace

std::vector<std::string> Uygulama::arama_alanlari() const
{
    std::vector<std::string> o = {ad, genel_ad, aciklama};
    o.insert(o.end(), anahtar_sozcukler.begin(), anahtar_sozcukler.end());
    o.push_back(exec);
    o.push_back(kimlik);
    return o;
}

Ortam ortamdan()
{
    Ortam o;
    std::string dil = ortam("LC_ALL");
    if (dil.empty())
        dil = ortam("LC_MESSAGES");
    if (dil.empty())
        dil = ortam("LANG");
    dil = dil.substr(0, dil.find_first_of(".@"));
    if (!dil.empty() && dil != "C" && dil != "POSIX") {
        o.diller.push_back(dil);
        const auto alt = dil.find('_');
        if (alt != std::string::npos)
            o.diller.push_back(dil.substr(0, alt));
    }
    o.masaustleri = bol(ortam("XDG_CURRENT_DESKTOP"), ':');
    o.calistirilabilir = calistirilabilir_mi;
    return o;
}

std::vector<std::string> uygulama_dizinleri()
{
    std::vector<std::string> o;
    std::string ev = ortam("XDG_DATA_HOME");
    if (ev.empty() && !ortam("HOME").empty())
        ev = ortam("HOME") + "/.local/share";
    if (!ev.empty())
        o.push_back(ev + "/applications");
    std::string dizinler = ortam("XDG_DATA_DIRS");
    if (dizinler.empty())
        dizinler = "/usr/local/share:/usr/share";
    for (const auto &d : bol(dizinler, ':'))
        o.push_back(d + "/applications");
    return o;
}

std::optional<Uygulama> coz(const std::string &metin, const std::string &kimlik,
                            const std::string &dosya, const Ortam &o)
{
    // [Desktop Entry] grubundaki anahtarlar ("Name", "Name[tr]" …)
    std::map<std::string, std::string> d;
    bool grupta = false;
    std::istringstream g(metin);
    std::string satir;
    while (std::getline(g, satir)) {
        if (!satir.empty() && satir.back() == '\r')
            satir.pop_back();
        const std::string k = kirp(satir);
        if (k.empty() || k[0] == '#')
            continue;
        if (k[0] == '[') {
            grupta = (k == "[Desktop Entry]");
            continue;
        }
        const auto esit = k.find('=');
        if (!grupta || esit == std::string::npos)
            continue;
        d.emplace(kirp(k.substr(0, esit)), kirp(k.substr(esit + 1)));
    }
    auto deger = [&](const std::string &a) {
        const auto i = d.find(a);
        return i == d.end() ? std::string() : i->second;
    };
    auto yerel = [&](const std::string &a) {
        std::string anahtar;
        for (const auto &dil : o.diller) {
            anahtar.assign(a).append(1, '[').append(dil).append(1, ']');
            const auto i = d.find(anahtar);
            if (i != d.end())
                return i->second;
        }
        return deger(a);
    };

    if (deger("Type") != "Application" || dogru(deger("Hidden")) || dogru(deger("NoDisplay")))
        return std::nullopt;
    auto kesisir = [&](const std::string &l) {
        const auto ls = liste(l);
        return std::any_of(o.masaustleri.begin(), o.masaustleri.end(), [&](const std::string &m) {
            return std::find(ls.begin(), ls.end(), m) != ls.end();
        });
    };
    if (!deger("OnlyShowIn").empty() && !kesisir(deger("OnlyShowIn")))
        return std::nullopt;
    if (kesisir(deger("NotShowIn")))
        return std::nullopt;
    const std::string dene = kacis_coz(deger("TryExec"));
    if (!dene.empty() && (!o.calistirilabilir || !o.calistirilabilir(dene)))
        return std::nullopt;

    Uygulama u;
    u.kimlik = kimlik;
    u.dosya = dosya;
    u.ad = kacis_coz(yerel("Name"));
    u.genel_ad = kacis_coz(yerel("GenericName"));
    u.aciklama = kacis_coz(yerel("Comment"));
    u.simge = kacis_coz(yerel("Icon"));
    u.exec = kacis_coz(deger("Exec"));
    u.calisma_dizini = kacis_coz(deger("Path"));
    u.wm_sinifi = kacis_coz(deger("StartupWMClass"));
    u.anahtar_sozcukler = liste(yerel("Keywords"));
    u.terminal = dogru(deger("Terminal"));
    if (u.ad.empty() || u.exec.empty())
        return std::nullopt;
    return u;
}

std::vector<Uygulama> tara(const std::vector<std::string> &dizinler, const Ortam &o)
{
    std::vector<Uygulama> sonuc;
    std::set<std::string> gorulen;
    for (const auto &dizin : dizinler) {
        std::error_code h;
        if (!fs::is_directory(dizin, h))
            continue;
        std::vector<fs::path> dosyalar;
        for (fs::recursive_directory_iterator i(dizin, fs::directory_options::skip_permission_denied, h), son;
             !h && i != son; i.increment(h)) {
            std::error_code eh;
            if (i->path().extension() == ".desktop" && i->is_regular_file(eh) && !eh)
                dosyalar.push_back(i->path());
        }
        std::sort(dosyalar.begin(), dosyalar.end());
        for (const auto &p : dosyalar) {
            std::error_code eh;
            const auto boy = fs::file_size(p, eh);
            if (eh || boy > 262144)
                continue;
            // Kimlik: dizine göre yol, '/' yerine '-'
            std::string kimlik = fs::relative(p, dizin, eh).generic_string();
            if (eh || kimlik.empty())
                continue;
            std::replace(kimlik.begin(), kimlik.end(), '/', '-');
            if (!gorulen.insert(kimlik).second)
                continue;
            std::ifstream f(p, std::ios::binary);
            std::stringstream ic;
            ic << f.rdbuf();
            if (auto u = coz(ic.str(), kimlik, p.string(), o))
                sonuc.push_back(std::move(*u));
        }
    }
    return sonuc;
}

std::vector<std::string> komut(const Uygulama &u)
{
    // 1. Tırnaklara göre argümanlar; çift tırnak içinde \" \` \$ \\ kaçışları
    std::vector<std::pair<std::string, bool>> ham;  // (argüman, tırnaklı mı)
    std::string a;
    bool var = false, tirnakta = false, tirnakli = false;
    for (std::size_t i = 0; i < u.exec.size(); ++i) {
        const char c = u.exec[i];
        if (tirnakta) {
            if (c == '"') {
                tirnakta = false;
            } else if (c == '\\' && i + 1 < u.exec.size() &&
                       std::string("\"`$\\").find(u.exec[i + 1]) != std::string::npos) {
                a.push_back(u.exec[++i]);
            } else {
                a.push_back(c);
            }
        } else if (c == '"') {
            tirnakta = tirnakli = var = true;
        } else if (c == ' ' || c == '\t') {
            if (var)
                ham.emplace_back(a, tirnakli);
            a.clear();
            var = tirnakli = false;
        } else {
            a.push_back(c);
            var = true;
        }
    }
    if (tirnakta)
        return {};
    if (var)
        ham.emplace_back(a, tirnakli);

    // 2. Alan kodları (tırnaksız argümanlarda)
    std::vector<std::string> o;
    for (const auto &[arg, tirnak] : ham) {
        if (tirnak) {
            o.push_back(arg);
            continue;
        }
        if (arg == "%i") {
            if (!u.simge.empty()) {
                o.push_back("--icon");
                o.push_back(u.simge);
            }
            continue;
        }
        if (arg == "%f" || arg == "%F" || arg == "%u" || arg == "%U")
            continue;
        std::string s;
        for (std::size_t i = 0; i < arg.size(); ++i) {
            if (arg[i] != '%' || i + 1 == arg.size()) {
                s.push_back(arg[i]);
                continue;
            }
            switch (arg[++i]) {
            case '%': s.push_back('%'); break;
            case 'c': s += u.ad; break;
            case 'k': s += u.dosya; break;
            default: break;  // %f %u %d %n %v %m … : atılır
            }
        }
        if (!s.empty())
            o.push_back(s);
    }
    return o;
}

}  // namespace kabuk::masaustu
