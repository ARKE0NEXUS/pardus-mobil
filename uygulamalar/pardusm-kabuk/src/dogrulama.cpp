#include "dogrulama.h"

#include <cstdlib>
#include <cstring>
#include <pwd.h>
#include <security/pam_appl.h>
#include <unistd.h>

namespace dogrulama {

namespace {

// PAM konuşması: parola istendiğinde verilen parolayı yanıtlar, bilgi iletilerini geçer.
int konusma(int sayi, const pam_message **iletiler, pam_response **yanitlar, void *veri)
{
    if (sayi <= 0 || sayi > PAM_MAX_NUM_MSG)
        return PAM_CONV_ERR;
    auto *y = static_cast<pam_response *>(std::calloc(static_cast<std::size_t>(sayi), sizeof(pam_response)));
    if (!y)
        return PAM_BUF_ERR;
    const auto *parola = static_cast<const std::string *>(veri);
    for (int i = 0; i < sayi; ++i) {
        const int tur = iletiler[i]->msg_style;
        if (tur == PAM_PROMPT_ECHO_OFF || tur == PAM_PROMPT_ECHO_ON) {
            y[i].resp = strdup(parola->c_str());
            if (!y[i].resp) {
                for (int k = 0; k < i; ++k)
                    std::free(y[k].resp);
                std::free(y);
                return PAM_BUF_ERR;
            }
        }
    }
    *yanitlar = y;
    return PAM_SUCCESS;
}

}  // namespace

std::string kullanici()
{
    const passwd *p = getpwuid(getuid());
    return p && p->pw_name ? p->pw_name : "";
}

bool dogru_mu(const std::string &ad, const std::string &parola)
{
    if (ad.empty() || parola.empty())
        return false;
    std::string kopya = parola;
    const pam_conv konusma_bilgisi = {&konusma, &kopya};
    pam_handle_t *h = nullptr;
    int r = pam_start("pardusm-kilit", ad.c_str(), &konusma_bilgisi, &h);
    if (r != PAM_SUCCESS)
        return false;
    r = pam_authenticate(h, 0);
    if (r == PAM_SUCCESS)
        r = pam_acct_mgmt(h, 0);
    pam_end(h, r);
    // Parolanın kopyası bellekte kalmasın
    std::memset(kopya.data(), 0, kopya.size());
    return r == PAM_SUCCESS;
}

}  // namespace dogrulama
