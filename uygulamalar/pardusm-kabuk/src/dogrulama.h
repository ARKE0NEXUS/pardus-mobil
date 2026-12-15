// Kilit ekranı parola doğrulaması: PAM ("pardusm-kilit" hizmeti, /etc/pam.d/pardusm-kilit).
// Oturumun kendi kullanıcısının parolası sorulur; root gerekmez (pam_unix, unix_chkpwd ile).
// Yanlış parolada PAM bilerek bekletir (pam_faildelay): çağıran bunu ayrı iş parçacığında yapar.
#pragma once

#include <string>

namespace dogrulama {

// Oturum kullanıcısının adı
std::string kullanici();

// Parola doğruysa ve hesap kullanılabilir durumdaysa true
bool dogru_mu(const std::string &kullanici, const std::string &parola);

}  // namespace dogrulama
