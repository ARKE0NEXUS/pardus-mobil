// Qt-free Bluetooth device model for the quick settings page (MS1.06, SY4.07, K2.03).
// Mirrors BlueZ org.bluez.Device1 / Battery1 objects; the D-Bus side lives in
// platform/bluetooth_manager.*. Ordering and filtering rules are unit tested here.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace shell::bt {

enum class DeviceKind { Audio, Phone, Computer, Input, Wearable, Other };

struct Device {
    std::string path;     // D-Bus object path, unique key
    std::string address;  // "AA:BB:CC:DD:EE:FF"
    std::string name;     // Alias (user-visible name), may be empty
    std::string icon;     // BlueZ freedesktop icon name, e.g. "audio-headset"
    bool paired = false;
    bool connected = false;
    bool trusted = false;
    int rssi = 0;          // dBm; 0 = unknown (not seen in current scan)
    int battery = -1;      // percent from org.bluez.Battery1; -1 = unknown
    bool low_energy = false;  // Bluetooth Low Energy (BLE) peripheral
};

// Maps BlueZ "Icon" values (freedesktop naming) to a coarse category.
DeviceKind kind_from_icon(const std::string &icon);

// Validates "AA:BB:CC:DD:EE:FF" (hex, colon separated, case-insensitive).
bool is_valid_address(const std::string &address);

// Validates BlueZ legacy PIN (1..16 printable ASCII chars) and 6-digit passkey ("0".."999999").
bool is_valid_pin_input(const std::string &pin);
bool parse_passkey_input(const std::string &text, std::uint32_t &out);

// True if reported battery level is known and critically low (<= 20%).
inline bool is_low_battery(const Device &device)
{
    return device.battery >= 0 && device.battery <= 20;
}

// Trimmed alias; falls back to the address when the alias is blank or just the
// address written with dashes (BlueZ default for nameless devices).
std::string display_name(const Device &device);

// Hides nameless, unpaired advertisers (BLE beacons) that flood a scan.
bool should_list(const Device &device);

// Connected first, then paired, then by signal strength, then by name.
bool list_order(const Device &a, const Device &b);

// Ordered set keyed by object path.
class DeviceList
{
public:
    // Inserts or replaces the device with the same path. Returns true if new.
    bool upsert(const Device &device);
    bool remove(const std::string &path);
    void clear() { items_.clear(); }
    Device *find(const std::string &path);
    const Device *find(const std::string &path) const;

    std::vector<Device> paired() const;     // ordered, paired only
    std::vector<Device> available() const;  // ordered, unpaired and listable
    bool any_connected() const;
    std::size_t size() const { return items_.size(); }

private:
    std::vector<Device> items_;
};

}  // namespace shell::bt
