#include "core/bluetooth_model.h"

#include <algorithm>
#include <cctype>
#include <iterator>

namespace shell::bt {

namespace {

bool starts_with(const std::string &s, const char *prefix)
{
    return s.rfind(prefix, 0) == 0;
}

std::string trim(const std::string &s)
{
    const auto first = s.find_first_not_of(" \t\r\n");
    if (first == std::string::npos)
        return {};
    const auto last = s.find_last_not_of(" \t\r\n");
    return s.substr(first, last - first + 1);
}

// True when `name` is the address with ':' or '-' separators (BlueZ default alias).
bool is_address_alias(const std::string &name, const std::string &address)
{
    if (name.size() != address.size() || address.empty())
        return false;
    for (std::size_t i = 0; i < name.size(); ++i) {
        const char n = name[i];
        const char a = address[i];
        if (a == ':') {
            if (n != ':' && n != '-')
                return false;
        } else if (std::toupper(static_cast<unsigned char>(n)) != std::toupper(static_cast<unsigned char>(a))) {
            return false;
        }
    }
    return true;
}

int rank(const Device &d)
{
    if (d.connected)
        return 0;
    if (d.paired)
        return 1;
    return 2;
}

}  // namespace

DeviceKind kind_from_icon(const std::string &icon)
{
    if (starts_with(icon, "audio-") || icon == "multimedia-player")
        return DeviceKind::Audio;
    if (icon == "phone")
        return DeviceKind::Phone;
    if (icon == "computer")
        return DeviceKind::Computer;
    if (starts_with(icon, "input-"))
        return DeviceKind::Input;
    if (icon == "wearable" || starts_with(icon, "watch"))
        return DeviceKind::Wearable;
    return DeviceKind::Other;
}

bool is_valid_address(const std::string &address)
{
    if (address.size() != 17)
        return false;
    for (std::size_t i = 0; i < address.size(); ++i) {
        const auto c = static_cast<unsigned char>(address[i]);
        if (i % 3 == 2) {
            if (c != ':')
                return false;
        } else if (!std::isxdigit(c)) {
            return false;
        }
    }
    return true;
}

bool is_valid_pin_input(const std::string &pin)
{
    const std::string trimmed = trim(pin);
    if (trimmed.empty() || trimmed.size() > 16)
        return false;
    return std::all_of(trimmed.begin(), trimmed.end(), [](unsigned char c) { return c >= 0x20 && c <= 0x7E; });
}

bool parse_passkey_input(const std::string &text, std::uint32_t &out)
{
    const std::string trimmed = trim(text);
    if (trimmed.empty() || trimmed.size() > 6)
        return false;
    std::uint32_t val = 0;
    for (const unsigned char c : trimmed) {
        if (!std::isdigit(c))
            return false;
        val = val * 10U + static_cast<std::uint32_t>(c - '0');
    }
    if (val > 999999U)
        return false;
    out = val;
    return true;
}

std::string display_name(const Device &device)
{
    std::string name = trim(device.name);
    if (name.empty() || is_address_alias(name, device.address))
        return device.address;
    return name;
}

bool should_list(const Device &device)
{
    if (device.paired || device.connected)
        return true;
    return display_name(device) != device.address;
}

bool list_order(const Device &a, const Device &b)
{
    const int ra = rank(a);
    const int rb = rank(b);
    if (ra != rb)
        return ra < rb;
    // Unknown RSSI (0) sorts after any measured value.
    const int sa = a.rssi == 0 ? -1000 : a.rssi;
    const int sb = b.rssi == 0 ? -1000 : b.rssi;
    if (ra == 2 && sa != sb)
        return sa > sb;
    const std::string na = display_name(a);
    const std::string nb = display_name(b);
    if (na != nb)
        return na < nb;
    return a.path < b.path;
}

bool DeviceList::upsert(const Device &device)
{
    if (Device *existing = find(device.path)) {
        *existing = device;
        return false;
    }
    items_.push_back(device);
    return true;
}

bool DeviceList::remove(const std::string &path)
{
    const auto it = std::find_if(items_.begin(), items_.end(), [&](const Device &d) { return d.path == path; });
    if (it == items_.end())
        return false;
    items_.erase(it);
    return true;
}

Device *DeviceList::find(const std::string &path)
{
    const auto it = std::find_if(items_.begin(), items_.end(), [&](const Device &d) { return d.path == path; });
    return it == items_.end() ? nullptr : &*it;
}

const Device *DeviceList::find(const std::string &path) const
{
    const auto it = std::find_if(items_.begin(), items_.end(), [&](const Device &d) { return d.path == path; });
    return it == items_.end() ? nullptr : &*it;
}

std::vector<Device> DeviceList::paired() const
{
    std::vector<Device> out;
    std::copy_if(items_.begin(), items_.end(), std::back_inserter(out), [](const Device &d) { return d.paired; });
    std::sort(out.begin(), out.end(), list_order);
    return out;
}

std::vector<Device> DeviceList::available() const
{
    std::vector<Device> out;
    std::copy_if(items_.begin(), items_.end(), std::back_inserter(out),
                 [](const Device &d) { return !d.paired && should_list(d); });
    std::sort(out.begin(), out.end(), list_order);
    return out;
}

bool DeviceList::any_connected() const
{
    return std::any_of(items_.begin(), items_.end(), [](const Device &d) { return d.connected; });
}

}  // namespace shell::bt
