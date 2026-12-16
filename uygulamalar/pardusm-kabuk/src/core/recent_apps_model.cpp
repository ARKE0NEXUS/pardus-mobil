#include "core/recent_apps_model.h"

#include <algorithm>

namespace shell::recents {

bool is_swipe_up_close(double dy, double vy)
{
    return dy <= -95.0 || (dy <= -45.0 && vy <= -0.55);
}

void RecentsModel::set_pinned(std::uint32_t id, bool pinned)
{
    if (id == 0)
        return;
    if (pinned)
        pinned_.insert(id);
    else
        pinned_.erase(id);
}

void RecentsModel::toggle_pinned(std::uint32_t id)
{
    set_pinned(id, !is_pinned(id));
}

bool RecentsModel::is_pinned(std::uint32_t id) const
{
    return pinned_.find(id) != pinned_.end();
}

void RecentsModel::prune_closed(const shell::core::WindowList &windows)
{
    std::set<std::uint32_t> open_ids;
    for (const auto &win : windows.all())
        open_ids.insert(win.id);
    for (auto it = pinned_.begin(); it != pinned_.end();) {
        if (open_ids.find(*it) == open_ids.end())
            it = pinned_.erase(it);
        else
            ++it;
    }
}

std::vector<RecentCard> RecentsModel::build_cards(const shell::core::WindowList &windows) const
{
    std::vector<RecentCard> out;
    out.reserve(windows.all().size());
    for (const auto &win : windows.all()) {
        out.push_back({
            win.id,
            win.app_id,
            win.title,
            win.active && !win.minimized,
            is_pinned(win.id),
            win.last_active_seq,
        });
    }
    std::stable_sort(out.begin(), out.end(), [](const RecentCard &a, const RecentCard &b) {
        if (a.active != b.active)
            return a.active > b.active;
        if (a.last_active_seq != b.last_active_seq)
            return a.last_active_seq > b.last_active_seq;
        return a.id > b.id;
    });
    return out;
}

std::vector<std::uint32_t> RecentsModel::closable_ids(const shell::core::WindowList &windows) const
{
    std::vector<std::uint32_t> out;
    for (const auto &win : windows.all()) {
        if (!is_pinned(win.id))
            out.push_back(win.id);
    }
    return out;
}

}  // namespace shell::recents
