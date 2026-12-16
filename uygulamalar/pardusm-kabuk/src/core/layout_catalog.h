// Home screen grid ordering, built-in vector icon paths (24x24 viewport), and tile palette.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace shell::layout {

// Squircle tile background palette shared across pinned and dynamically discovered apps.
constexpr std::array<const char *, 12> ICON_COLORS = {
    "#2F7F68", "#297F8C", "#3A6FB0", "#326D75", "#7A62B0", "#9A661C",
    "#55626A", "#3B8A55", "#B5473F", "#A3416F", "#5F6E74", "#2F7DB5",
};

// Returns deterministic palette index in ICON_COLORS for `desktop_id`.
std::size_t color_index(const std::string &desktop_id);

// Sort key placing pinned apps first (fixed order), then remaining apps alphabetically.
std::pair<std::size_t, std::vector<std::uint32_t>> sort_rank(const std::string &desktop_id, const std::string &name);

// Built-in vector SVG path (24x24, stroke width 1.8) for default apps; empty if none.
std::string icon_path(const std::string &desktop_id);

// UI glyph SVG paths
constexpr const char *SEARCH_GLYPH = "M11 4a7 7 0 1 0 0 14a7 7 0 1 0 0-14zM20 20l-4-4";
constexpr const char *CLEAR_GLYPH = "M7 7l10 10M17 7L7 17";
constexpr const char *WIFI_GLYPH = "M2.5 9a14 14 0 0 1 19 0M5.5 12.5a9.5 9.5 0 0 1 13 0M8.8 16a5 5 0 0 1 6.4 0M12 19.5h.01";
constexpr const char *WIRED_GLYPH = "M5 14h14v6H5zM9 14V9h6v5M12 9V4";
constexpr const char *NO_NET_GLYPH = "M2.5 9a14 14 0 0 1 19 0M5.5 12.5a9.5 9.5 0 0 1 13 0M8.8 16a5 5 0 0 1 6.4 0M4 4l16 16";
constexpr const char *CHARGING_GLYPH = "M13 3L6 13h5l-1 8 7-10h-5z";
constexpr const char *LOCK_GLYPH = "M6 11h12v9H6zM8.5 11V8a3.5 3.5 0 0 1 7 0v3";
constexpr const char *BACKSPACE_GLYPH = "M9 6h11v12H9l-6-6zM12 9.5l5 5M17 9.5l-5 5";
constexpr const char *CONFIRM_GLYPH = "M5 12.5l4.5 4.5L19 7.5";
constexpr const char *BLUETOOTH_GLYPH = "M7 7l10 10-5 5V2l5 5L7 17";

// Returns every built-in glyph path (used by validation unit tests).
std::vector<std::string> all_glyphs();

}  // namespace shell::layout
