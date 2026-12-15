#include "dogrulama.h"

#include <cstdlib>
#include <cstring>
#include <pwd.h>
#include <security/pam_appl.h>
#include <strings.h>
#include <unistd.h>
#include <vector>

namespace dogrulama {

namespace {

// Derleyici optimizasyonunun (DSE) silemediği parola bellek temizleyicisi
struct ParolaSilici {
    std::string &s;
    ~ParolaSilici()
    {
        if (!s.empty())
            ::explicit_bzero(s.data(), s.size());
    }
};

// PAM konuşması: yalnızca gizli parola istemine (PAM_PROMPT_ECHO_OFF) yanıt verir;
// açık metin isteminde (ECHO_ON) parolayı asla sızdırmaz.
int konusma(int sayi, const pam_message **iletiler, pam_response **yanitlar, void *veri)
{
    if (sayi <= 0 || sayi > PAM_MAX_NUM_MSG)
        return PAM_CONV_ERR;
    auto *y = static_cast<pam_response *>(std::calloc(static_cast<std::size_t>(sayi), sizeof(pam_response)));
    if (!y)
        return PAM_BUF_ERR;
    auto temizle = [&](int n) {
        for (int k = 0; k < n; ++k) {
            if (y[k].resp) {
                ::explicit_bzero(y[k].resp, std::strlen(y[k].resp));
                std::free(y[k].resp);
            }
        }
        std::free(y);
    };
    const auto *parola = static_cast<const std::string *>(veri);
    for (int i = 0; i < sayi; ++i) {
        const int tur = iletiler[i]->msg_style;
        if (tur == PAM_PROMPT_ECHO_OFF) {
            y[i].resp = strdup(parola->c_str());
            if (!y[i].resp) {
                temizle(i);
                return PAM_BUF_ERR;
            }
        } else if (tur == PAM_PROMPT_ECHO_ON) {
            temizle(i);
            return PAM_CONV_ERR;
        }
    }
    *yanitlar = y;
    return PAM_SUCCESS;
}

}  // namespace

std::string kullanici()
{
    long boy = ::sysconf(_SC_GETPW_R_SIZE_MAX);
    if (boy <= 0)
        boy = 4096;
    std::vector<char> tampon(static_cast<std::size_t>(boy));
    passwd kayit{};
    passwd *sonuc = nullptr;
    if (::getpwuid_r(::getuid(), &kayit, tampon.data(), tampon.size(), &sonuc) != 0 || !sonuc || !sonuc->pw_name)
        return "";
    return sonuc->pw_name;
}

bool dogru_mu(const std::string &ad, const std::string &parola)
{
    if (ad.empty() || parola.empty())
        return false;
    std::string kopya = parola;
    const ParolaSilici silici{kopya};
    const pam_conv konusma_bilgisi = {&konusma, &kopya};
    pam_handle_t *h = nullptr;
    int r = pam_start("pardusm-kilit", ad.c_str(), &konusma_bilgisi, &h);
    if (r != PAM_SUCCESS)
        return false;
    r = pam_authenticate(h, 0);
    if (r == PAM_SUCCESS)
        r = pam_acct_mgmt(h, 0);
    pam_end(h, r);
    return r == PAM_SUCCESS;
}

}  // namespace dogrulama
