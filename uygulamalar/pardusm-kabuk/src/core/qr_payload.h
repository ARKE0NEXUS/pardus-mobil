// Qt-free QR / barcode payload parser (MS1.07: Wi-Fi, TOTP, e-Devlet, HTTPS URLs).
#pragma once

#include "core/wifi_model.h"

#include <string>

namespace shell::qr {

enum class QrKind {
    Wifi,
    Totp,
    EDevlet,
    WebUrl,
    Text,
};

struct ParsedQr {
    QrKind kind = QrKind::Text;
    std::string raw;
    std::string title;
    std::string subtitle;
    shell::wifi::WifiConnectSpec wifi;
    bool open_safe = false;
};

ParsedQr parse_qr_payload(const std::string &payload);

}  // namespace shell::qr
