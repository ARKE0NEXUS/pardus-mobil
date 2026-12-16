// Wayland-independent window list model driven by foreign-toplevel events.
// Tracks open order, active/minimized state, most recently used window,
// adjacent app switching, and desktop ID / WMClass resolution.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace shell::core {

struct WindowInfo {
    std::uint32_t id = 0;
    std::string app_id;
    std::string title;
    bool active = false;
    bool minimized = false;
    std::uint64_t last_active_seq = 0;
};

class WindowList
{
public:
    void add(std::uint32_t id);
    void update(std::uint32_t id, const std::string &app_id, const std::string &title, bool active, bool minimized);
    void remove(std::uint32_t id);

    const std::vector<WindowInfo> &all() const { return windows_; }
    std::vector<std::uint32_t> visible_ids() const;
    std::optional<std::uint32_t> active_id() const;
    std::optional<std::uint32_t> most_recent_id() const;
    std::optional<std::uint32_t> neighbor_id(int direction) const;
    std::optional<std::uint32_t> find_by_desktop(const std::string &desktop_id,
                                                 const std::string &wm_class = {}) const;

private:
    WindowInfo *find_mut(std::uint32_t id);

    std::vector<WindowInfo> windows_;
    std::uint64_t seq_counter_ = 0;
};

}  // namespace shell::core
