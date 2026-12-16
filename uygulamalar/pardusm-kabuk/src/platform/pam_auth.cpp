#include "platform/pam_auth.h"

#include <cstdlib>
#include <cstring>
#include <pwd.h>
#include <security/pam_appl.h>
#include <strings.h>
#include <unistd.h>
#include <vector>

namespace shell::auth {

namespace {

// Zeroes sensitive string buffer on scope exit without dead-store elimination.
struct PasswordWiper {
    std::string &buf;
    ~PasswordWiper()
    {
        if (!buf.empty())
            ::explicit_bzero(buf.data(), buf.size());
    }
};

// PAM conversation callback: responds only to hidden password prompts (ECHO_OFF)
// so credentials are never echoed via PAM_PROMPT_ECHO_ON.
int pam_conversation(int msg_count, const pam_message **msgs, pam_response **responses, void *app_data)
{
    if (msg_count <= 0 || msg_count > PAM_MAX_NUM_MSG)
        return PAM_CONV_ERR;
    auto *resp = static_cast<pam_response *>(std::calloc(static_cast<std::size_t>(msg_count), sizeof(pam_response)));
    if (!resp)
        return PAM_BUF_ERR;

    auto cleanup_resp = [&](int count) {
        for (int k = 0; k < count; ++k) {
            if (resp[k].resp) {
                ::explicit_bzero(resp[k].resp, std::strlen(resp[k].resp));
                std::free(resp[k].resp);
            }
        }
        std::free(resp);
    };

    const auto *password = static_cast<const std::string *>(app_data);
    for (int i = 0; i < msg_count; ++i) {
        const int style = msgs[i]->msg_style;
        if (style == PAM_PROMPT_ECHO_OFF) {
            resp[i].resp = strdup(password->c_str());
            if (!resp[i].resp) {
                cleanup_resp(i);
                return PAM_BUF_ERR;
            }
        } else if (style == PAM_PROMPT_ECHO_ON) {
            cleanup_resp(i);
            return PAM_CONV_ERR;
        }
    }
    *responses = resp;
    return PAM_SUCCESS;
}

}  // namespace

std::string current_username()
{
    long buf_size = ::sysconf(_SC_GETPW_R_SIZE_MAX);
    if (buf_size <= 0)
        buf_size = 4096;
    std::vector<char> buffer(static_cast<std::size_t>(buf_size));
    passwd pw{};
    passwd *result = nullptr;
    if (::getpwuid_r(::getuid(), &pw, buffer.data(), buffer.size(), &result) != 0 || !result || !result->pw_name)
        return "";
    return result->pw_name;
}

bool verify_password(const std::string &username, const std::string &password)
{
    if (username.empty() || password.empty())
        return false;
    std::string copy = password;
    const PasswordWiper wiper{copy};
    const pam_conv conv = {&pam_conversation, &copy};
    pam_handle_t *pamh = nullptr;
    int rc = pam_start("pardusm-kilit", username.c_str(), &conv, &pamh);
    if (rc != PAM_SUCCESS)
        return false;
    rc = pam_authenticate(pamh, 0);
    if (rc == PAM_SUCCESS)
        rc = pam_acct_mgmt(pamh, 0);
    pam_end(pamh, rc);
    return rc == PAM_SUCCESS;
}

}  // namespace shell::auth
