#include "core/qr_payload.h"

#include <algorithm>
#include <cctype>

namespace shell::qr {

namespace {

std::string trim(const std::string &in)
{
    const auto first = in.find_first_not_of(" \t\r\n");
    if (first == std::string::npos)
        return {};
    const auto last = in.find_last_not_of(" \t\r\n");
    return in.substr(first, last - first + 1);
}

std::string lower_ascii(const std::string &in)
{
    std::string out = in;
    for (char &ch : out)
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return out;
}

std::string unescape_wifi_field(const std::string &in)
{
    std::string out;
    out.reserve(in.size());
    bool esc = false;
    for (const char ch : in) {
        if (esc) {
            out.push_back(ch);
            esc = false;
        } else if (ch == '\\') {
            esc = true;
        } else {
            out.push_back(ch);
        }
    }
    return out;
}

std::string url_decode_basic(const std::string &in)
{
    std::string out;
    out.reserve(in.size());
    for (std::size_t i = 0; i < in.size(); ++i) {
        if (in[i] == '%' && i + 2 < in.size()
            && std::isxdigit(static_cast<unsigned char>(in[i + 1]))
            && std::isxdigit(static_cast<unsigned char>(in[i + 2]))) {
            const auto hex_val = [](char c) -> int {
                if (c >= '0' && c <= '9')
                    return c - '0';
                return 10 + (std::tolower(static_cast<unsigned char>(c)) - 'a');
            };
            out.push_back(static_cast<char>((hex_val(in[i + 1]) << 4) | hex_val(in[i + 2])));
            i += 2;
        } else if (in[i] == '+') {
            out.push_back(' ');
        } else {
            out.push_back(in[i]);
        }
    }
    return out;
}

std::string extract_host(const std::string &url_lower)
{
    const std::size_t scheme = url_lower.find("://");
    if (scheme == std::string::npos)
        return {};
    const std::size_t host_start = scheme + 3;
    const std::size_t host_end = url_lower.find_first_of(":/?#", host_start);
    return url_lower.substr(host_start, host_end == std::string::npos ? std::string::npos : host_end - host_start);
}

}  // namespace

ParsedQr parse_qr_payload(const std::string &payload)
{
    ParsedQr out;
    const std::string trimmed = trim(payload);
    out.raw = trimmed;
    if (trimmed.empty())
        return out;

    const std::string low = lower_ascii(trimmed);
    if (low.rfind("wifi:", 0) == 0) {
        // Parse WIFI:T:...;S:...;P:...;H:...;; cleanly
        ParsedQr wifi_qr;
        wifi_qr.raw = trimmed;
        wifi_qr.kind = QrKind::Wifi;
        std::string sec_type = "WPA";
        std::string body = trimmed.substr(5);
        std::string token;
        bool esc = false;
        const auto process = [&](const std::string &kv) {
            if (kv.size() < 2 || kv[1] != ':')
                return;
            const char k = static_cast<char>(std::toupper(static_cast<unsigned char>(kv[0])));
            const std::string val = unescape_wifi_field(kv.substr(2));
            if (k == 'S')
                wifi_qr.wifi.ssid = val;
            else if (k == 'P')
                wifi_qr.wifi.psk = val;
            else if (k == 'T') {
                sec_type = val;
                for (char &c : sec_type)
                    c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
            } else if (k == 'H') {
                const std::string lv = lower_ascii(val);
                wifi_qr.wifi.hidden = (lv == "true" || lv == "1" || lv == "yes");
            }
        };
        for (const char ch : body) {
            if (esc) {
                token.push_back('\\');
                token.push_back(ch);
                esc = false;
            } else if (ch == '\\') {
                esc = true;
            } else if (ch == ';') {
                process(token);
                token.clear();
            } else {
                token.push_back(ch);
            }
        }
        if (!token.empty())
            process(token);
        if (!wifi_qr.wifi.ssid.empty()) {
            if (sec_type == "NOPASS" || sec_type == "NONE")
                wifi_qr.wifi.security = shell::wifi::WifiSecurity::Open;
            else if (sec_type == "SAE" || sec_type == "WPA3")
                wifi_qr.wifi.security = shell::wifi::WifiSecurity::Wpa3Sae;
            else
                wifi_qr.wifi.security = shell::wifi::WifiSecurity::WpaPsk;
            wifi_qr.title = wifi_qr.wifi.ssid;
            wifi_qr.subtitle = shell::wifi::security_badge(wifi_qr.wifi.security);
            wifi_qr.open_safe = true;
            return wifi_qr;
        }
    }

    if (low.rfind("otpauth://totp/", 0) == 0 || low.rfind("otpauth://hotp/", 0) == 0) {
        out.kind = QrKind::Totp;
        const std::size_t q = trimmed.find('?');
        const std::string label = url_decode_basic(
            trimmed.substr(15, q == std::string::npos ? std::string::npos : q - 15));
        out.title = label.empty() ? "TOTP" : label;
        out.subtitle = "2FA / TOTP";
        out.open_safe = false;
        return out;
    }

    if (low.rfind("https://", 0) == 0 || low.rfind("http://", 0) == 0) {
        const std::string host = extract_host(low);
        const bool is_edevlet = host == "turkiye.gov.tr"
                                || (host.size() > 15 && host.compare(host.size() - 15, 15, ".turkiye.gov.tr") == 0);
        out.kind = is_edevlet ? QrKind::EDevlet : QrKind::WebUrl;
        out.title = is_edevlet ? "e-Devlet Kapısı" : host;
        out.subtitle = trimmed;
        out.open_safe = (low.rfind("https://", 0) == 0);
        return out;
    }

    out.kind = QrKind::Text;
    out.title = trimmed.size() > 48 ? trimmed.substr(0, 45) + "..." : trimmed;
    out.open_safe = false;
    return out;
}

}  // namespace shell::qr
