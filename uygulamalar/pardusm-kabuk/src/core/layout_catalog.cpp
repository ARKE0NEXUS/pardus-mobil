#include "core/layout_catalog.h"

#include "core/text_util.h"

#include <algorithm>
#include <cctype>
#include <optional>

namespace shell::layout {

namespace {

struct PinnedApp {
    std::vector<const char *> match_tokens;  // lowercase substring inside desktop ID
    std::size_t color;
    const char *svg_path;                    // 24x24 viewport vector icon
};

const std::vector<PinnedApp> &pinned_apps()
{
    static const std::vector<PinnedApp> apps = {
        {{"org.gnome.calls"}, 0, "M5 4h4l2 5-2.5 1.5a11 11 0 0 0 5 5L15 13l5 2v4a2 2 0 0 1-2 2A16 16 0 0 1 3 6a2 2 0 0 1 2-2z"},
        {{"chatty"}, 1, "M4 5h16v11H9l-5 4z"},
        {{"epiphany"}, 2, "M12 3a9 9 0 1 0 0 18a9 9 0 1 0 0-18zM3 12h18M12 3c3 3.5 3 14.5 0 18M12 3c-3 3.5-3 14.5 0 18"},
        {{"tr.org.pardus.mobil.merkez"}, 3, "M4 7h10M18 7h2M4 17h4M12 17h8M14 5v4M8 15v4"},
        {{"org.gnome.clocks"}, 4, "M12 3a9 9 0 1 0 0 18a9 9 0 1 0 0-18zM12 7v5l3 2"},
        {{"portfolio", "org.gnome.nautilus"}, 5, "M3 6h6l2 2h10v11H3z"},
        {{"megapixels", "org.gnome.snapshot"}, 6, "M4 8h3l2-3h6l2 3h3v11H4zM12 10a3.5 3.5 0 1 0 0 7a3.5 3.5 0 1 0 0-7z"},
        {{"org.gnome.maps"}, 7, "M9 4l6 2 5-2v14l-5 2-6-2-5 2V6zM9 4v14M15 6v14"},
        {{"org.gnome.calendar"}, 8, "M4 6h16v14H4zM4 10h16M8 3v5M16 3v5"},
        {{"amberol"}, 9, "M9 18V6l11-2v12M9 18a3 3 0 1 1-6 0a3 3 0 1 1 6 0zM20 16a3 3 0 1 1-6 0a3 3 0 1 1 6 0z"},
        {{"org.gnome.calculator"}, 10, "M6 3h12v18H6zM9 7h6M9 12h1M14 12h1M9 16h1M14 16h1"},
        {{"org.gnome.weather"}, 11, "M7 18h10a4 4 0 0 0 0-8a6 6 0 0 0-11.5 2A3 3 0 0 0 7 18z"},
    };
    return apps;
}

std::optional<std::size_t> find_pinned(const std::string &desktop_id)
{
    std::string lower = desktop_id;
    std::transform(lower.begin(), lower.end(), lower.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    const auto &apps = pinned_apps();
    for (std::size_t i = 0; i < apps.size(); ++i) {
        for (const char *token : apps[i].match_tokens) {
            if (lower.find(token) != std::string::npos)
                return i;
        }
    }
    return std::nullopt;
}

}  // namespace

std::size_t color_index(const std::string &desktop_id)
{
    if (const auto idx = find_pinned(desktop_id))
        return pinned_apps()[*idx].color;
    std::uint32_t hash = 0x811c9dc5u;  // FNV-1a
    for (const unsigned char b : desktop_id) {
        hash ^= b;
        hash *= 0x01000193u;
    }
    return hash % ICON_COLORS.size();
}

std::pair<std::size_t, std::vector<std::uint32_t>> sort_rank(const std::string &desktop_id, const std::string &name)
{
    const auto idx = find_pinned(desktop_id);
    return {idx ? *idx : pinned_apps().size(), shell::text::sort_key(name)};
}

std::string icon_path(const std::string &desktop_id)
{
    const auto idx = find_pinned(desktop_id);
    return idx ? pinned_apps()[*idx].svg_path : std::string();
}

bool is_light_ceramic_tile(const std::string &desktop_id)
{
    const auto idx = find_pinned(desktop_id);
    if (!idx)
        return false;
    // Clocks (4), Files (5), Camera (6), Calendar (8), Calculator (10), Weather (11)
    switch (*idx) {
    case 4:
    case 5:
    case 6:
    case 8:
    case 10:
    case 11:
        return true;
    default:
        return false;
    }
}

std::vector<std::string> all_glyphs()
{
    std::vector<std::string> out;
    for (const auto &app : pinned_apps())
        out.emplace_back(app.svg_path);
    out.emplace_back(SEARCH_GLYPH);
    out.emplace_back(CLEAR_GLYPH);
    for (const char *g : {WIFI_GLYPH, WIRED_GLYPH, NO_NET_GLYPH, CHARGING_GLYPH, LOCK_GLYPH, BACKSPACE_GLYPH, CONFIRM_GLYPH,
                          BLUETOOTH_GLYPH, AIRPLANE_GLYPH, MOON_GLYPH, THEME_GLYPH, TORCH_GLYPH, SUN_GLYPH, SPEAKER_GLYPH,
                          CELLULAR_GLYPH, SETTINGS_GLYPH, HOTSPOT_GLYPH, QR_SCAN_GLYPH, CAMERA_GLYPH, PHONE_INFO_GLYPH,
                          UPDATE_ARROW_GLYPH, SHIELD_GLYPH, MEDIA_PREV_GLYPH, MEDIA_PLAY_GLYPH, MEDIA_NEXT_GLYPH})
        out.emplace_back(g);
    return out;
}

}  // namespace shell::layout
