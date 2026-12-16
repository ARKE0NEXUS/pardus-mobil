// Lock-screen emergency calling and medical card data model (K2.05, SY3.05): Qt-free C++17.
// Shows blood type, allergies, medications, and ICE contacts without unlocking; only
// whitelisted emergency numbers may be dialed from the lock screen.
#pragma once

#include <string>
#include <utility>
#include <vector>

namespace shell::emergency {

struct EmergencyInfo {
    std::string full_name;
    std::string blood_type;
    std::string allergies;
    std::string medications;
    std::string notes;
    std::vector<std::pair<std::string, std::string>> contacts;  // (name, phone)

    bool is_empty() const;
};

// Whitelisted emergency dial numbers from lock screen (112/155/156/110/911).
bool is_emergency_number(const std::string &number);

std::string encode(const EmergencyInfo &info);
EmergencyInfo decode(const std::string &content);

// Resolves ~/.config/pardusm/emergency-info.conf (with legacy fallback on read).
std::string default_config_path();
EmergencyInfo read_from_file(const std::string &path);

}  // namespace shell::emergency
