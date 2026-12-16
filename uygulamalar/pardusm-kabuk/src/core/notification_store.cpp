#include "core/notification_store.h"

#include <algorithm>
#include <utility>

namespace shell::notify {

std::vector<Action> parse_actions(const std::vector<std::string> &pairs)
{
    std::vector<Action> out;
    const std::size_t count = pairs.size() / 2;
    out.reserve(count);
    for (std::size_t i = 0; i < count; ++i) {
        const std::string &key = pairs[i * 2];
        const std::string &label = pairs[i * 2 + 1];
        if (!key.empty() && !label.empty())
            out.push_back({key, label});
    }
    return out;
}

Urgency parse_urgency(int raw_value)
{
    if (raw_value == 0)
        return Urgency::Low;
    if (raw_value == 2)
        return Urgency::Critical;
    return Urgency::Normal;
}

std::uint32_t NotificationBox::allocate_id()
{
    std::uint32_t id = next_id_++;
    if (id == 0)
        id = next_id_++;
    return id;
}

void NotificationBox::enforce_limit()
{
    while (items_.size() > MAX_NOTIFICATIONS) {
        // Prefer dropping the oldest non-persistent, non-critical item first.
        bool erased = false;
        for (auto it = items_.end(); it != items_.begin();) {
            --it;
            if (!it->persistent && it->urgency != Urgency::Critical) {
                items_.erase(it);
                erased = true;
                break;
            }
        }
        if (!erased)
            items_.pop_back();
    }
}

std::uint32_t NotificationBox::push(Notification item, std::uint32_t replaces_id)
{
    if (item.app_name.empty())
        item.app_name = "System";
    if (replaces_id != 0) {
        for (auto it = items_.begin(); it != items_.end(); ++it) {
            if (it->id == replaces_id) {
                item.id = replaces_id;
                items_.erase(it);
                items_.insert(items_.begin(), std::move(item));
                return replaces_id;
            }
        }
    }
    const std::uint32_t id = allocate_id();
    item.id = id;
    items_.insert(items_.begin(), std::move(item));
    enforce_limit();
    return id;
}

bool NotificationBox::close(std::uint32_t id)
{
    const auto it = std::find_if(items_.begin(), items_.end(), [id](const Notification &n) { return n.id == id; });
    if (it == items_.end())
        return false;
    items_.erase(it);
    return true;
}

std::size_t NotificationBox::clear_all(bool include_persistent)
{
    const std::size_t before = items_.size();
    if (include_persistent) {
        items_.clear();
        return before;
    }
    items_.erase(std::remove_if(items_.begin(), items_.end(),
                                [](const Notification &n) {
                                    return !n.persistent && n.urgency != Urgency::Critical;
                                }),
                 items_.end());
    return before - items_.size();
}

bool NotificationBox::should_show_popup(const Notification &item) const
{
    if (item.urgency == Urgency::Critical)
        return true;
    return !dnd_;
}

int NotificationBox::effective_timeout_ms(const Notification &item) const
{
    if (item.persistent || item.urgency == Urgency::Critical || item.timeout_ms == 0)
        return 0;
    if (item.timeout_ms < 0)
        return DEFAULT_TIMEOUT_MS;
    return std::clamp(static_cast<int>(item.timeout_ms), MIN_TIMEOUT_MS, MAX_TIMEOUT_MS);
}

std::optional<Notification> NotificationBox::find(std::uint32_t id) const
{
    const auto it = std::find_if(items_.begin(), items_.end(), [id](const Notification &n) { return n.id == id; });
    if (it == items_.end())
        return std::nullopt;
    return *it;
}

std::vector<std::string> NotificationBox::apps() const
{
    std::vector<std::string> out;
    for (const auto &n : items_) {
        if (std::find(out.begin(), out.end(), n.app_name) == out.end())
            out.push_back(n.app_name);
    }
    return out;
}

}  // namespace shell::notify
