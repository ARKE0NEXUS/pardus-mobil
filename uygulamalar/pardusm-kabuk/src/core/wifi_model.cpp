#include "core/wifi_model.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdlib>
#include <limits>
#include <unordered_map>

namespace shell::wifi {

namespace {

std::string upper_ascii(const std::string &in)
{
    std::string out = in;
    for (char &ch : out)
        ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    return out;
}

std::string trim(const std::string &in)
{
    const auto first = in.find_first_not_of(" \t\r\n");
    if (first == std::string::npos)
        return {};
    const auto last = in.find_last_not_of(" \t\r\n");
    return in.substr(first, last - first + 1);
}

std::vector<std::string> split_nmcli_terse_line(const std::string &line)
{
    std::vector<std::string> cols;
    std::string cur;
    bool escaped = false;
    for (const char ch : line) {
        if (escaped) {
            cur.push_back(ch);
            escaped = false;
        } else if (ch == '\\') {
            escaped = true;
        } else if (ch == ':') {
            cols.push_back(cur);
            cur.clear();
        } else {
            cur.push_back(ch);
        }
    }
    cols.push_back(cur);
    return cols;
}

std::string escape_wifi_qr_field(const std::string &raw)
{
    std::string out;
    out.reserve(raw.size() + 4);
    for (const char ch : raw) {
        if (ch == '\\' || ch == ';' || ch == ',' || ch == ':' || ch == '"')
            out.push_back('\\');
        out.push_back(ch);
    }
    return out;
}

// --- Pure ISO/IEC 18004 QR Code Version 1..5 ECC Level-L encoder ---

struct VersionSpec {
    int version;
    int size;
    int total_codewords;
    int data_codewords;
    int ec_codewords;
    int align_center;  // 0 if none (v1)
};

constexpr std::array<VersionSpec, 5> QR_VERSIONS = {{
    {1, 21, 26, 19, 7, 0},
    {2, 25, 44, 34, 10, 18},
    {3, 29, 70, 55, 15, 22},
    {4, 33, 100, 80, 20, 26},
    {5, 37, 134, 108, 26, 30},
}};

std::uint8_t gf_mul(std::uint8_t x, std::uint8_t y)
{
    int r = 0;
    for (int i = 7; i >= 0; --i) {
        r = (r << 1) ^ ((r >> 7) * 0x11D);
        if ((y >> i) & 1)
            r ^= x;
    }
    return static_cast<std::uint8_t>(r);
}

std::vector<std::uint8_t> rs_compute_remainder(const std::vector<std::uint8_t> &data, int degree)
{
    std::vector<std::uint8_t> gen(static_cast<std::size_t>(degree), 0);
    gen.back() = 1;
    std::uint8_t root = 1;
    for (int i = 0; i < degree; ++i) {
        for (int j = 0; j < degree; ++j) {
            const std::uint8_t prod = gf_mul(gen[static_cast<std::size_t>(j)], root);
            gen[static_cast<std::size_t>(j)] =
                (j + 1 < degree) ? static_cast<std::uint8_t>(prod ^ gen[static_cast<std::size_t>(j + 1)]) : prod;
        }
        root = gf_mul(root, 0x02);
    }

    std::vector<std::uint8_t> rem(static_cast<std::size_t>(degree), 0);
    for (const std::uint8_t b : data) {
        const std::uint8_t factor = static_cast<std::uint8_t>(b ^ rem[0]);
        std::rotate(rem.begin(), rem.begin() + 1, rem.end());
        rem.back() = 0;
        for (int j = 0; j < degree; ++j)
            rem[static_cast<std::size_t>(j)] ^= gf_mul(gen[static_cast<std::size_t>(j)], factor);
    }
    return rem;
}

std::vector<std::uint8_t> build_qr_codewords(const std::string &text, const VersionSpec &spec)
{
    std::vector<std::uint8_t> bits;
    const auto push_bits = [&bits](std::uint32_t val, int len) {
        for (int i = len - 1; i >= 0; --i)
            bits.push_back(static_cast<std::uint8_t>((val >> i) & 1U));
    };

    push_bits(0x4U, 4);  // Byte mode
    push_bits(static_cast<std::uint32_t>(text.size()), 8);
    for (const unsigned char ch : text)
        push_bits(ch, 8);

    const std::size_t cap_bits = static_cast<std::size_t>(spec.data_codewords) * 8U;
    const std::size_t term = std::min<std::size_t>(4U, cap_bits - bits.size());
    for (std::size_t i = 0; i < term; ++i)
        bits.push_back(0);
    while (bits.size() % 8U != 0U)
        bits.push_back(0);

    std::vector<std::uint8_t> data;
    data.reserve(static_cast<std::size_t>(spec.data_codewords));
    for (std::size_t i = 0; i < bits.size(); i += 8U) {
        std::uint8_t b = 0;
        for (std::size_t j = 0; j < 8U; ++j)
            b = static_cast<std::uint8_t>((b << 1) | bits[i + j]);
        data.push_back(b);
    }
    bool alt = false;
    while (data.size() < static_cast<std::size_t>(spec.data_codewords)) {
        data.push_back(alt ? 0x11U : 0xECU);
        alt = !alt;
    }

    const std::vector<std::uint8_t> ec = rs_compute_remainder(data, spec.ec_codewords);
    data.insert(data.end(), ec.begin(), ec.end());
    return data;
}

std::uint32_t format_bits_ecc_l(int mask)
{
    const std::uint32_t base = static_cast<std::uint32_t>((0x01 << 3) | (mask & 0x7));  // Level L = 01
    std::uint32_t rem = base;
    for (int i = 0; i < 10; ++i)
        rem = (rem << 1) ^ ((rem >> 9) * 0x537U);
    return ((base << 10) | rem) ^ 0x5412U;
}

int penalty_score(const QrMatrix &m)
{
    const int n = m.size;
    int score = 0;
    for (int r = 0; r < n; ++r) {
        int run_h = 1;
        int run_v = 1;
        for (int c = 1; c < n; ++c) {
            if (m.at(c, r) == m.at(c - 1, r))
                ++run_h;
            else {
                if (run_h >= 5)
                    score += run_h - 2;
                run_h = 1;
            }
            if (m.at(r, c) == m.at(r, c - 1))
                ++run_v;
            else {
                if (run_v >= 5)
                    score += run_v - 2;
                run_v = 1;
            }
        }
        if (run_h >= 5)
            score += run_h - 2;
        if (run_v >= 5)
            score += run_v - 2;
    }
    for (int r = 0; r + 1 < n; ++r) {
        for (int c = 0; c + 1 < n; ++c) {
            const bool k = m.at(c, r);
            if (m.at(c + 1, r) == k && m.at(c, r + 1) == k && m.at(c + 1, r + 1) == k)
                score += 3;
        }
    }
    return score;
}

bool mask_bit(int mask, int r, int c)
{
    switch (mask) {
    case 0: return ((r + c) % 2) == 0;
    case 1: return (r % 2) == 0;
    case 2: return (c % 3) == 0;
    case 3: return ((r + c) % 3) == 0;
    case 4: return (((r / 2) + (c / 3)) % 2) == 0;
    case 5: return ((r * c) % 2 + (r * c) % 3) == 0;
    case 6: return ((((r * c) % 2) + ((r * c) % 3)) % 2) == 0;
    default: return ((((r + c) % 2) + ((r * c) % 3)) % 2) == 0;
    }
}

}  // namespace

WifiSecurity security_from_nm_flags(const std::string &flags)
{
    const std::string u = upper_ascii(trim(flags));
    if (u.empty() || u == "--" || u == "NONE" || u == "OPEN")
        return WifiSecurity::Open;
    if (u.find("802.1X") != std::string::npos || u.find("EAP") != std::string::npos)
        return WifiSecurity::EnterprisePeap;
    if (u.find("SAE") != std::string::npos || u.find("WPA3") != std::string::npos)
        return WifiSecurity::Wpa3Sae;
    return WifiSecurity::WpaPsk;
}

std::string security_badge(WifiSecurity sec)
{
    switch (sec) {
    case WifiSecurity::Open: return "Açık";
    case WifiSecurity::WpaPsk: return "WPA2";
    case WifiSecurity::Wpa3Sae: return "WPA3";
    case WifiSecurity::EnterprisePeap: return "Kurumsal · PEAP";
    case WifiSecurity::EnterpriseTls: return "Kurumsal · EAP-TLS";
    }
    return "WPA2";
}

std::vector<WifiNetwork> parse_nmcli_scan(const std::string &terse_output)
{
    std::unordered_map<std::string, WifiNetwork> by_ssid;
    std::size_t pos = 0;
    while (pos < terse_output.size()) {
        std::size_t nl = terse_output.find('\n', pos);
        if (nl == std::string::npos)
            nl = terse_output.size();
        const std::string line = terse_output.substr(pos, nl - pos);
        pos = nl + 1;

        const auto cols = split_nmcli_terse_line(line);
        if (cols.size() < 6)
            continue;
        WifiNetwork net;
        net.active = trim(cols[0]) == "*";
        net.ssid = trim(cols[1]);
        if (net.ssid.empty())
            continue;
        net.bssid = trim(cols[2]);
        net.signal = std::clamp(std::atoi(cols[3].c_str()), 0, 100);
        net.frequency_mhz = std::max(0, std::atoi(cols[4].c_str()));
        net.security = security_from_nm_flags(cols[5]);

        auto it = by_ssid.find(net.ssid);
        if (it == by_ssid.end() || net.active || (!it->second.active && net.signal > it->second.signal))
            by_ssid[net.ssid] = std::move(net);
    }

    std::vector<WifiNetwork> result;
    result.reserve(by_ssid.size());
    for (auto &kv : by_ssid)
        result.push_back(std::move(kv.second));
    std::sort(result.begin(), result.end(), [](const WifiNetwork &a, const WifiNetwork &b) {
        if (a.active != b.active)
            return a.active;
        if (a.signal != b.signal)
            return a.signal > b.signal;
        return a.ssid < b.ssid;
    });
    return result;
}

std::vector<std::string> build_nmcli_connect_args(const WifiConnectSpec &spec, const std::string &connection_name)
{
    if (spec.ssid.empty())
        return {};

    // Simple Open / WPA2-PSK non-hidden flows use `nmcli device wifi connect`.
    if (spec.security == WifiSecurity::Open && !spec.hidden)
        return {"device", "wifi", "connect", spec.ssid};
    if (spec.security == WifiSecurity::WpaPsk && !spec.hidden && !spec.psk.empty())
        return {"device", "wifi", "connect", spec.ssid, "password", spec.psk};

    // Hidden SSID, WPA3-SAE, or Enterprise (eduroam PEAP / EAP-TLS) create an explicit 802-11 profile.
    std::vector<std::string> args = {
        "connection", "add",
        "type", "wifi",
        "con-name", connection_name.empty() ? spec.ssid : connection_name,
        "ssid", spec.ssid,
    };
    if (spec.hidden) {
        args.emplace_back("wifi.hidden");
        args.emplace_back("yes");
    }

    switch (spec.security) {
    case WifiSecurity::Open:
        break;
    case WifiSecurity::WpaPsk:
        args.emplace_back("wifi-sec.key-mgmt");
        args.emplace_back("wpa-psk");
        if (!spec.psk.empty()) {
            args.emplace_back("wifi-sec.psk");
            args.emplace_back(spec.psk);
        }
        break;
    case WifiSecurity::Wpa3Sae:
        args.emplace_back("wifi-sec.key-mgmt");
        args.emplace_back("sae");
        if (!spec.psk.empty()) {
            args.emplace_back("wifi-sec.psk");
            args.emplace_back(spec.psk);
        }
        break;
    case WifiSecurity::EnterprisePeap:
        args.emplace_back("wifi-sec.key-mgmt");
        args.emplace_back("wpa-eap");
        args.emplace_back("802-1x.eap");
        args.emplace_back("peap");
        args.emplace_back("802-1x.phase2-auth");
        args.emplace_back(spec.phase2_auth.empty() ? "mschapv2" : spec.phase2_auth);
        if (!spec.identity.empty()) {
            args.emplace_back("802-1x.identity");
            args.emplace_back(spec.identity);
        }
        if (!spec.anonymous_identity.empty()) {
            args.emplace_back("802-1x.anonymous-identity");
            args.emplace_back(spec.anonymous_identity);
        }
        if (!spec.psk.empty()) {
            args.emplace_back("802-1x.password");
            args.emplace_back(spec.psk);
        }
        if (!spec.ca_cert_path.empty()) {
            args.emplace_back("802-1x.ca-cert");
            args.emplace_back(spec.ca_cert_path);
        }
        break;
    case WifiSecurity::EnterpriseTls:
        args.emplace_back("wifi-sec.key-mgmt");
        args.emplace_back("wpa-eap");
        args.emplace_back("802-1x.eap");
        args.emplace_back("tls");
        if (!spec.identity.empty()) {
            args.emplace_back("802-1x.identity");
            args.emplace_back(spec.identity);
        }
        if (!spec.ca_cert_path.empty()) {
            args.emplace_back("802-1x.ca-cert");
            args.emplace_back(spec.ca_cert_path);
        }
        if (!spec.client_cert_path.empty()) {
            args.emplace_back("802-1x.client-cert");
            args.emplace_back(spec.client_cert_path);
        }
        if (!spec.private_key_path.empty()) {
            args.emplace_back("802-1x.private-key");
            args.emplace_back(spec.private_key_path);
        }
        if (!spec.private_key_password.empty()) {
            args.emplace_back("802-1x.private-key-password");
            args.emplace_back(spec.private_key_password);
        }
        break;
    }
    return args;
}

std::string build_hotspot_qr_payload(const std::string &ssid, const std::string &passphrase, bool wpa3)
{
    if (ssid.empty())
        return {};
    std::string auth = "nopass";
    if (!passphrase.empty())
        auth = wpa3 ? "SAE" : "WPA";
    std::string out = "WIFI:T:" + auth + ";S:" + escape_wifi_qr_field(ssid) + ";";
    if (!passphrase.empty())
        out += "P:" + escape_wifi_qr_field(passphrase) + ";";
    out.push_back(';');
    return out;
}

QrMatrix encode_qr_code(const std::string &text)
{
    if (text.empty())
        return {};
    const VersionSpec *chosen = nullptr;
    for (const auto &v : QR_VERSIONS) {
        if (text.size() <= static_cast<std::size_t>(v.data_codewords - 2)) {
            chosen = &v;
            break;
        }
    }
    if (!chosen || chosen->size < 21 || chosen->size > 177)
        return {};

    const int n = chosen->size;
    const std::size_t un = static_cast<std::size_t>(n);
    std::vector<std::uint8_t> fn_mask(un * un, 0);
    std::vector<std::uint8_t> fn_vals(un * un, 0);
    const auto set_fn = [&](int x, int y, bool dark) {
        if (x < 0 || y < 0 || x >= n || y >= n)
            return;
        const std::size_t idx = static_cast<std::size_t>(y) * un + static_cast<std::size_t>(x);
        if (idx >= fn_mask.size() || idx >= fn_vals.size())
            return;
        fn_mask[idx] = 1;
        fn_vals[idx] = dark ? 1U : 0U;
    };

    const auto draw_finder = [&](int ox, int oy) {
        for (int dy = -1; dy <= 7; ++dy) {
            for (int dx = -1; dx <= 7; ++dx) {
                const int x = ox + dx;
                const int y = oy + dy;
                if (x < 0 || y < 0 || x >= n || y >= n)
                    continue;
                const int dist = std::max(std::abs(dx - 3), std::abs(dy - 3));
                set_fn(x, y, dist != 2 && dist != 4);
            }
        }
    };
    draw_finder(0, 0);
    draw_finder(n - 7, 0);
    draw_finder(0, n - 7);

    if (chosen->align_center > 0) {
        const int ac = chosen->align_center;
        for (int dy = -2; dy <= 2; ++dy) {
            for (int dx = -2; dx <= 2; ++dx) {
                const int dist = std::max(std::abs(dx), std::abs(dy));
                set_fn(ac + dx, ac + dy, dist != 1);
            }
        }
    }

    for (int i = 8; i < n - 8; ++i) {
        const bool dark = (i % 2) == 0;
        if (!fn_mask[static_cast<std::size_t>(6 * n + i)])
            set_fn(i, 6, dark);
        if (!fn_mask[static_cast<std::size_t>(i * n + 6)])
            set_fn(6, i, dark);
    }
    set_fn(8, n - 8, true);  // dark module

    for (int i = 0; i < 9; ++i) {
        if (!fn_mask[static_cast<std::size_t>(8 * n + i)])
            set_fn(i, 8, false);
        if (!fn_mask[static_cast<std::size_t>(i * n + 8)])
            set_fn(8, i, false);
    }
    for (int i = 0; i < 8; ++i) {
        if (!fn_mask[static_cast<std::size_t>(8 * n + (n - 1 - i))])
            set_fn(n - 1 - i, 8, false);
    }
    for (int i = 0; i < 7; ++i) {
        if (!fn_mask[static_cast<std::size_t>((n - 1 - i) * n + 8)])
            set_fn(8, n - 1 - i, false);
    }

    const std::vector<std::uint8_t> codewords = build_qr_codewords(text, *chosen);

    QrMatrix best;
    int best_score = std::numeric_limits<int>::max();
    for (int mask = 0; mask < 8; ++mask) {
        QrMatrix cand;
        cand.size = n;
        cand.modules = fn_vals;

        int bit_idx = 0;
        const int total_bits = static_cast<int>(codewords.size()) * 8;
        bool up = true;
        for (int right = n - 1; right >= 1; right -= 2) {
            if (right == 6)
                right = 5;
            for (int step = 0; step < n; ++step) {
                const int r = up ? (n - 1 - step) : step;
                for (int j = 0; j < 2; ++j) {
                    const int c = right - j;
                    if (fn_mask[static_cast<std::size_t>(r * n + c)])
                        continue;
                    bool bit = false;
                    if (bit_idx < total_bits) {
                        bit = ((codewords[static_cast<std::size_t>(bit_idx / 8)] >> (7 - (bit_idx % 8))) & 1U) != 0;
                        ++bit_idx;
                    }
                    cand.modules[static_cast<std::size_t>(r * n + c)] = (bit ^ mask_bit(mask, r, c)) ? 1U : 0U;
                }
            }
            up = !up;
        }

        const std::uint32_t fmt = format_bits_ecc_l(mask);
        for (int i = 0; i < 15; ++i) {
            const std::uint8_t b = static_cast<std::uint8_t>((fmt >> i) & 1U);
            if (i < 6)
                cand.modules[static_cast<std::size_t>(8 * n + i)] = b;
            else if (i < 8)
                cand.modules[static_cast<std::size_t>(8 * n + i + 1)] = b;
            else
                cand.modules[static_cast<std::size_t>((14 - i) * n + 8)] = b;

            if (i < 8)
                cand.modules[static_cast<std::size_t>((n - 1 - i) * n + 8)] = b;
            else
                cand.modules[static_cast<std::size_t>(8 * n + (n - 15 + i))] = b;
        }

        const int s = penalty_score(cand);
        if (s < best_score) {
            best_score = s;
            best = std::move(cand);
        }
    }
    return best;
}

}  // namespace shell::wifi
