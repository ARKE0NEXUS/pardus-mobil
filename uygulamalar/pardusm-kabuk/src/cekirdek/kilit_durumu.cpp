#include "kilit_durumu.h"

#include <algorithm>
#include <cerrno>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace kabuk::kilit {

namespace {

bool tam_sayi_oku(const std::string &s, std::int64_t &cikti)
{
    if (s.empty() || s.size() > 20)
        return false;
    char *son = nullptr;
    errno = 0;
    const long long v = std::strtoll(s.c_str(), &son, 10);
    if (errno != 0 || son != s.c_str() + s.size() || v < 0)
        return false;
    cikti = static_cast<std::int64_t>(v);
    return true;
}

}  // namespace

int ceza_suresi_sn(int hata_sayisi)
{
    if (hata_sayisi < 3)
        return 0;
    const int us = std::min(hata_sayisi - 3, 6);
    return std::min(EN_COK_CEZA_SN, 5 << us);
}

int kalan_ceza_sn(const CezaDurumu &d, std::int64_t simdi_sn)
{
    if (d.bitis_sn <= simdi_sn)
        return 0;
    const std::int64_t fark = d.bitis_sn - simdi_sn;
    return static_cast<int>(std::min<std::int64_t>(EN_COK_CEZA_SN, fark));
}

CezaDurumu yanlis_deneme_ekle(const CezaDurumu &onceki, std::int64_t simdi_sn)
{
    CezaDurumu yeni;
    yeni.hata_sayisi = std::clamp(onceki.hata_sayisi, 0, 999) + 1;
    const int sure = ceza_suresi_sn(yeni.hata_sayisi);
    yeni.bitis_sn = (sure > 0 && simdi_sn > 0) ? (simdi_sn + sure) : 0;
    return yeni;
}

std::string kodla(const CezaDurumu &d)
{
    return "hata=" + std::to_string(std::max(0, d.hata_sayisi)) + "\nbitis="
           + std::to_string(std::max<std::int64_t>(0, d.bitis_sn)) + "\n";
}

CezaDurumu coz(const std::string &metin)
{
    CezaDurumu d;
    std::istringstream akis(metin);
    std::string satir;
    int satir_sayisi = 0;
    while (std::getline(akis, satir) && satir_sayisi < 16) {
        ++satir_sayisi;
        if (!satir.empty() && satir.back() == '\r')
            satir.pop_back();
        const std::size_t esit = satir.find('=');
        if (esit == std::string::npos)
            continue;
        const std::string anahtar = satir.substr(0, esit);
        const std::string deger = satir.substr(esit + 1);
        std::int64_t v = 0;
        if (!tam_sayi_oku(deger, v))
            continue;
        if (anahtar == "hata")
            d.hata_sayisi = static_cast<int>(std::min<std::int64_t>(1000, v));
        else if (anahtar == "bitis")
            d.bitis_sn = v;
    }
    return d;
}

std::string varsayilan_durum_yolu()
{
    const char *state = std::getenv("XDG_STATE_HOME");
    if (state && state[0] == '/')
        return std::string(state) + "/pardusm/kilit-ceza.txt";
    const char *home = std::getenv("HOME");
    if (home && home[0] == '/')
        return std::string(home) + "/.local/state/pardusm/kilit-ceza.txt";
    return {};
}

CezaDurumu dosyadan_oku(const std::string &yol)
{
    if (yol.empty())
        return {};
    std::ifstream f(yol);
    if (!f)
        return {};
    std::ostringstream ss;
    ss << f.rdbuf();
    return coz(ss.str());
}

bool dosyaya_yaz(const std::string &yol, const CezaDurumu &d)
{
    if (yol.empty())
        return false;
    namespace fs = std::filesystem;
    std::error_code ec;
    const fs::path p(yol);
    const fs::path ust = p.parent_path();
    if (!ust.empty()) {
        fs::create_directories(ust, ec);
        if (ec)
            return false;
        ::chmod(ust.c_str(), 0700);
    }
    const std::string gecici = yol + ".tmp";
    const int fd = ::open(gecici.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
    if (fd < 0)
        return false;
    const std::string icerik = kodla(d);
    const ssize_t yazilan = ::write(fd, icerik.data(), icerik.size());
    const bool ok = (yazilan == static_cast<ssize_t>(icerik.size())) && (::fsync(fd) == 0);
    ::close(fd);
    if (!ok) {
        ::unlink(gecici.c_str());
        return false;
    }
    if (::rename(gecici.c_str(), yol.c_str()) != 0) {
        ::unlink(gecici.c_str());
        return false;
    }
    return true;
}

void dosyayi_temizle(const std::string &yol)
{
    if (!yol.empty())
        ::unlink(yol.c_str());
}

}  // namespace kabuk::kilit
