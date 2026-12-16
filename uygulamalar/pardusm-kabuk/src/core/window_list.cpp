#include "core/window_list.h"

#include <algorithm>
#include <cctype>

namespace shell::core {

namespace {

std::string ascii_lower(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

std::string strip_desktop_suffix(std::string s)
{
    const std::string suffix = ".desktop";
    if (s.size() > suffix.size() && s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0)
        s.resize(s.size() - suffix.size());
    return s;
}

}  // namespace

WindowInfo *WindowList::find_mut(std::uint32_t id)
{
    const auto it = std::find_if(windows_.begin(), windows_.end(), [&](const WindowInfo &w) { return w.id == id; });
    return it == windows_.end() ? nullptr : &*it;
}

void WindowList::add(std::uint32_t id)
{
    if (find_mut(id))
        return;
    WindowInfo info;
    info.id = id;
    windows_.push_back(info);
}

void WindowList::update(std::uint32_t id, const std::string &app_id, const std::string &title, bool active, bool minimized)
{
    WindowInfo *win = find_mut(id);
    if (!win) {
        add(id);
        win = find_mut(id);
    }
    win->app_id = app_id;
    win->title = title;
    if (active && !win->active)
        win->last_active_seq = ++seq_counter_;
    win->active = active;
    win->minimized = minimized;
}

void WindowList::remove(std::uint32_t id)
{
    windows_.erase(
        std::remove_if(windows_.begin(), windows_.end(), [&](const WindowInfo &w) { return w.id == id; }),
        windows_.end());
}

std::vector<std::uint32_t> WindowList::visible_ids() const
{
    std::vector<std::uint32_t> out;
    for (const auto &w : windows_) {
        if (!w.minimized)
            out.push_back(w.id);
    }
    return out;
}

std::optional<std::uint32_t> WindowList::active_id() const
{
    for (const auto &w : windows_) {
        if (w.active && !w.minimized)
            return w.id;
    }
    return std::nullopt;
}

std::optional<std::uint32_t> WindowList::most_recent_id() const
{
    const WindowInfo *latest = nullptr;
    for (const auto &w : windows_) {
        if (!latest || w.last_active_seq > latest->last_active_seq)
            latest = &w;
    }
    return latest ? std::optional<std::uint32_t>(latest->id) : std::nullopt;
}

std::optional<std::uint32_t> WindowList::neighbor_id(int direction) const
{
    const auto act = active_id();
    if (!act)
        return most_recent_id();
    const auto it = std::find_if(windows_.begin(), windows_.end(), [&](const WindowInfo &w) { return w.id == *act; });
    const long next_index = static_cast<long>(it - windows_.begin()) + (direction >= 0 ? 1 : -1);
    if (next_index < 0 || next_index >= static_cast<long>(windows_.size()))
        return std::nullopt;
    return windows_[static_cast<std::size_t>(next_index)].id;
}

std::optional<std::uint32_t> WindowList::find_by_desktop(const std::string &desktop_id, const std::string &wm_class) const
{
    const std::string base_id = strip_desktop_suffix(ascii_lower(desktop_id));
    const std::string lower_wm = ascii_lower(wm_class);

    const WindowInfo *best = nullptr;
    for (const auto &w : windows_) {
        const std::string win_app = strip_desktop_suffix(ascii_lower(w.app_id));
        if (win_app.empty() || (win_app != base_id && (lower_wm.empty() || win_app != lower_wm)))
            continue;
        if (!best || w.last_active_seq > best->last_active_seq)
            best = &w;
    }
    return best ? std::optional<std::uint32_t>(best->id) : std::nullopt;
}

}  // namespace shell::core
