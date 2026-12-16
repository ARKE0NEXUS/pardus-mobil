// Notification store and policy (K2.01): Qt-free C++17.
// Implements org.freedesktop.Notifications 1.2 semantics: urgency levels,
// replaces_id updates, persistence/resident notifications, action pairs, and
// Do-Not-Disturb bypass for critical/emergency alerts (e.g. AFAD).
#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace shell::notify {

enum class Urgency : std::uint8_t {
    Low = 0,
    Normal = 1,
    Critical = 2,
};

struct Action {
    std::string key;
    std::string label;
};

struct Notification {
    std::uint32_t id = 0;
    std::string app_name;
    std::string icon;
    std::string summary;
    std::string body;
    std::vector<Action> actions;
    Urgency urgency = Urgency::Normal;
    std::int32_t timeout_ms = -1;  // <0 server default, 0 sticky, >0 explicit ms
    std::int64_t timestamp_ms = 0;
    bool persistent = false;
};

// Converts flat D-Bus ["key0", "label0", ...] list into paired Action entries.
std::vector<Action> parse_actions(const std::vector<std::string> &pairs);

// Safely maps notification urgency byte into Urgency (out-of-range defaults to Normal).
Urgency parse_urgency(int raw_value);

class NotificationBox
{
public:
    static constexpr std::size_t MAX_NOTIFICATIONS = 50;
    static constexpr int DEFAULT_TIMEOUT_MS = 5000;
    static constexpr int MIN_TIMEOUT_MS = 1500;
    static constexpr int MAX_TIMEOUT_MS = 30000;

    // Inserts a notification or replaces an existing entry matching `replaces_id`.
    std::uint32_t push(Notification item, std::uint32_t replaces_id = 0);

    // Removes the notification with `id`; returns true if found.
    bool close(std::uint32_t id);

    // Clears notifications; preserves persistent/critical entries unless `include_persistent` is true.
    std::size_t clear_all(bool include_persistent = false);

    void set_do_not_disturb(bool enabled) { dnd_ = enabled; }
    bool do_not_disturb() const { return dnd_; }

    // Under Do-Not-Disturb, only Critical notifications surface a popup banner.
    bool should_show_popup(const Notification &item) const;

    // Effective banner display duration in ms (0 means persistent until dismissed).
    int effective_timeout_ms(const Notification &item) const;

    std::optional<Notification> find(std::uint32_t id) const;

    // Unique application names ordered from most recent sender to oldest.
    std::vector<std::string> apps() const;

    const std::vector<Notification> &all() const { return items_; }
    std::size_t count() const { return items_.size(); }

private:
    std::uint32_t allocate_id();
    void enforce_limit();

    std::vector<Notification> items_;
    std::uint32_t next_id_ = 1;
    bool dnd_ = false;
};

}  // namespace shell::notify
