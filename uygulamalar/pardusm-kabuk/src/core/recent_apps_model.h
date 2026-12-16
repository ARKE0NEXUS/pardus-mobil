// Recent applications switcher model and swipe-up dismissal threshold (K3.01, DR5.6).
// Orders open windows by most recent activity, shields pinned windows from "Close all",
// and computes card swipe-up dismissal thresholds in Qt-free C++17.
#pragma once

#include "core/window_list.h"

#include <cstdint>
#include <set>
#include <string>
#include <vector>

namespace shell::recents {

struct RecentCard {
    std::uint32_t id = 0;
    std::string app_id;
    std::string title;
    bool active = false;
    bool pinned = false;
    std::uint64_t last_active_seq = 0;
};

// Returns true when an upward drag (dy < 0 px) or flick (vy < 0 px/ms) dismisses the card.
bool is_swipe_up_close(double dy, double vy);

class RecentsModel
{
public:
    void set_pinned(std::uint32_t id, bool pinned);
    void toggle_pinned(std::uint32_t id);
    bool is_pinned(std::uint32_t id) const;

    // Removes pin records for windows that are no longer open.
    void prune_closed(const shell::core::WindowList &windows);

    // Builds card list ordered with active window first, then most recently active.
    std::vector<RecentCard> build_cards(const shell::core::WindowList &windows) const;

    // Window IDs closed by "Close all" (excludes pinned windows).
    std::vector<std::uint32_t> closable_ids(const shell::core::WindowList &windows) const;

    std::size_t pinned_count() const { return pinned_.size(); }

private:
    std::set<std::uint32_t> pinned_;
};

}  // namespace shell::recents
