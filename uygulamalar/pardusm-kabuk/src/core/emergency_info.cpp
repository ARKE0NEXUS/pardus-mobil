#include "core/emergency_info.h"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <sstream>

namespace shell::emergency {

namespace {

std::string sanitize(const std::string &s, std::size_t max_len = 160)
{
    std::string out;
    out.reserve(std::min(s.size(), max_len));
    for (const unsigned char ch : s) {
        if (out.size() >= max_len)
            break;
        if (ch == '\r' || ch == '\n' || ch == '\0')
            continue;
        if (ch < 0x20 && ch != '\t')
            continue;
        out.push_back(static_cast<char>(ch));
    }
    while (!out.empty() && (out.front() == ' ' || out.front() == '\t'))
        out.erase(out.begin());
    while (!out.empty() && (out.back() == ' ' || out.back() == '\t'))
        out.pop_back();
    return out;
}

std::string legacy_config_path()
{
    const char *xdg_cfg = std::getenv("XDG_CONFIG_HOME");
    if (xdg_cfg && xdg_cfg[0] == '/')
        return std::string(xdg_cfg) + "/pardusm/acil-bilgi.conf";
    const char *home = std::getenv("HOME");
    if (home && home[0] == '/')
        return std::string(home) + "/.config/pardusm/acil-bilgi.conf";
    return {};
}

}  // namespace

bool EmergencyInfo::is_empty() const
{
    return full_name.empty() && blood_type.empty() && allergies.empty() && medications.empty() && notes.empty()
           && contacts.empty();
}

bool is_emergency_number(const std::string &number)
{
    std::string digits;
    for (const unsigned char ch : number) {
        if (ch == ' ' || ch == '-' || ch == '\t')
            continue;
        if (ch < '0' || ch > '9')
            return false;
        digits.push_back(static_cast<char>(ch));
    }
    return digits == "112" || digits == "155" || digits == "156" || digits == "110" || digits == "911";
}

std::string encode(const EmergencyInfo &info)
{
    std::ostringstream out;
    if (!info.full_name.empty())
        out << "name=" << sanitize(info.full_name) << '\n';
    if (!info.blood_type.empty())
        out << "blood_type=" << sanitize(info.blood_type, 24) << '\n';
    if (!info.allergies.empty())
        out << "allergies=" << sanitize(info.allergies) << '\n';
    if (!info.medications.empty())
        out << "medications=" << sanitize(info.medications) << '\n';
    if (!info.notes.empty())
        out << "notes=" << sanitize(info.notes) << '\n';
    std::size_t count = 0;
    for (const auto &[cname, phone] : info.contacts) {
        if (count >= 5)
            break;
        const std::string clean_name = sanitize(cname, 64);
        const std::string clean_phone = sanitize(phone, 32);
        if (!clean_name.empty() && !clean_phone.empty()) {
            out << "contact=" << clean_name << '|' << clean_phone << '\n';
            ++count;
        }
    }
    return out.str();
}

EmergencyInfo decode(const std::string &content)
{
    EmergencyInfo info;
    std::istringstream stream(content);
    std::string line;
    int line_count = 0;
    while (std::getline(stream, line) && line_count < 64) {
        ++line_count;
        const std::string clean = sanitize(line, 256);
        if (clean.empty() || clean[0] == '#')
            continue;
        const std::size_t eq = clean.find('=');
        if (eq == std::string::npos)
            continue;
        const std::string key = sanitize(clean.substr(0, eq), 32);
        const std::string val = sanitize(clean.substr(eq + 1), 160);
        if (val.empty())
            continue;
        if (key == "name" || key == "ad")
            info.full_name = val;
        else if (key == "blood_type" || key == "kan_grubu")
            info.blood_type = sanitize(val, 24);
        else if (key == "allergies" || key == "alerjiler")
            info.allergies = val;
        else if (key == "medications" || key == "ilaclar")
            info.medications = val;
        else if (key == "notes" || key == "notlar")
            info.notes = val;
        else if ((key == "contact" || key == "kisi") && info.contacts.size() < 5) {
            const std::size_t pipe = val.find('|');
            if (pipe != std::string::npos) {
                const std::string cname = sanitize(val.substr(0, pipe), 64);
                const std::string phone = sanitize(val.substr(pipe + 1), 32);
                if (!cname.empty() && !phone.empty())
                    info.contacts.emplace_back(cname, phone);
            }
        }
    }
    return info;
}

std::string default_config_path()
{
    const char *xdg_cfg = std::getenv("XDG_CONFIG_HOME");
    if (xdg_cfg && xdg_cfg[0] == '/')
        return std::string(xdg_cfg) + "/pardusm/emergency-info.conf";
    const char *home = std::getenv("HOME");
    if (home && home[0] == '/')
        return std::string(home) + "/.config/pardusm/emergency-info.conf";
    return {};
}

EmergencyInfo read_from_file(const std::string &path)
{
    std::string target = path;
    std::ifstream stream(target);
    if (!stream && path == default_config_path()) {
        const std::string legacy = legacy_config_path();
        if (!legacy.empty()) {
            stream.open(legacy);
        }
    }
    if (!stream)
        return {};
    std::ostringstream buf;
    buf << stream.rdbuf();
    return decode(buf.str());
}

}  // namespace shell::emergency
