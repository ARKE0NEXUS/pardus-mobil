// Qt-free Wi-Fi model, WPA3/Enterprise(eduroam) nmcli argument builder, and
// ISO/IEC 18004 QR Code Byte-mode matrix encoder for Hotspot sharing (MS1.05).
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace shell::wifi {

enum class WifiSecurity {
    Open,
    WpaPsk,
    Wpa3Sae,
    EnterprisePeap,
    EnterpriseTls,
};

struct WifiNetwork {
    std::string ssid;
    std::string bssid;
    int signal = 0;         // 0..100
    int frequency_mhz = 0;  // 2412..5825
    WifiSecurity security = WifiSecurity::Open;
    bool active = false;
    bool saved = false;
    bool hidden = false;
};

struct WifiConnectSpec {
    std::string ssid;
    WifiSecurity security = WifiSecurity::WpaPsk;
    std::string psk;
    bool hidden = false;
    std::string identity;
    std::string anonymous_identity;
    std::string ca_cert_path;
    std::string client_cert_path;
    std::string private_key_path;
    std::string private_key_password;
    std::string phase2_auth = "mschapv2";
};

struct QrMatrix {
    int size = 0;
    std::vector<std::uint8_t> modules;  // row-major size*size, 1 = dark, 0 = light

    bool at(int x, int y) const
    {
        if (x < 0 || y < 0 || x >= size || y >= size)
            return false;
        return modules[static_cast<std::size_t>(y * size + x)] != 0;
    }
};

// Maps NetworkManager SECURITY field (e.g. "WPA2", "WPA3 SAE", "WPA2 802.1X", "--") to WifiSecurity.
WifiSecurity security_from_nm_flags(const std::string &flags);

// Human-readable security pill tag ("WPA3", "Kurumsal", "WPA2", "Açık").
std::string security_badge(WifiSecurity sec);

// Parses `nmcli -t -f IN-USE,SSID,BSSID,SIGNAL,FREQ,SECURITY device wifi list` output,
// deduplicating BSSIDs per SSID (preferring active and strongest signal).
std::vector<WifiNetwork> parse_nmcli_scan(const std::string &terse_output);

// Builds safe argv vector for `nmcli` connection setup without invoking a subshell.
// Supports Open, WPA2-PSK, WPA3-SAE, hidden SSIDs, and Enterprise eduroam (PEAP / EAP-TLS).
std::vector<std::string> build_nmcli_connect_args(const WifiConnectSpec &spec, const std::string &connection_name);

// Escapes and formats a standard `WIFI:...;;` QR string (WPA, WPA3/SAE, or nopass).
std::string build_hotspot_qr_payload(const std::string &ssid, const std::string &passphrase, bool wpa3 = false);

// Encodes UTF-8 `text` into a scannable Version 1..5 ECC Level-L QR Code matrix.
// Returns an empty QrMatrix (size == 0) if text is empty or exceeds Version 5 capacity (106 bytes).
QrMatrix encode_qr_code(const std::string &text);

}  // namespace shell::wifi
