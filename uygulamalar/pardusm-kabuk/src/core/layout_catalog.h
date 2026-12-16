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
    "#22C55E", "#10B981", "#007AFF", "#0284C7", "#6366F1", "#F59E0B",
    "#475569", "#22C55E", "#EF4444", "#D946EF", "#64748B", "#0EA5E9",
};

// Returns deterministic palette index in ICON_COLORS for `desktop_id`.
std::size_t color_index(const std::string &desktop_id);

// Sort key placing pinned apps first (fixed order), then remaining apps alphabetically.
std::pair<std::size_t, std::vector<std::uint32_t>> sort_rank(const std::string &desktop_id, const std::string &name);

// Built-in vector SVG path (24x24, stroke width 1.9) for default apps; empty if none.
std::string icon_path(const std::string &desktop_id);

// True if `desktop_id` is best framed on a light ceramic tile with an accent glyph
// rather than a full jewel-tone gradient tile (gives visual rhythm to the home grid).
bool is_light_ceramic_tile(const std::string &desktop_id);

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
constexpr const char *AIRPLANE_GLYPH = "M21 16v-2l-8-5V3.5a1.5 1.5 0 0 0-3 0V9l-8 5v2l8-2.5V19l-2 1.5V22l3.5-1 3.5 1v-1.5L13 19v-5.5l8 2.5z";
constexpr const char *MOON_GLYPH = "M20 14.5A8.5 8.5 0 0 1 9.5 4a8.5 8.5 0 1 0 10.5 10.5z";
constexpr const char *THEME_GLYPH = "M12 3a9 9 0 1 0 0 18a9 9 0 1 0 0-18zM12 6v12a6 6 0 0 0 0-12z";
constexpr const char *TORCH_GLYPH = "M8 3h8v4l-2 3v11h-4V10L8 7zM10 14h4";
constexpr const char *SUN_GLYPH = "M12 8a4 4 0 1 0 0 8a4 4 0 1 0 0-8zM12 2v3M12 19v3M2 12h3M19 12h3M5 5l2.2 2.2M16.8 16.8L19 19M19 5l-2.2 2.2M7.2 16.8L5 19";
constexpr const char *SPEAKER_GLYPH = "M4 9h4l5-4v14l-5-4H4zM16.5 8.5a5 5 0 0 1 0 7M19 6a8.5 8.5 0 0 1 0 12";
constexpr const char *CELLULAR_GLYPH = "M4 17v3M8.5 13.5v6.5M13 10v10M17.5 6.5V20";
constexpr const char *SETTINGS_GLYPH = "M4 7h10M18 7h2M4 17h4M12 17h8M14 5v4M8 15v4";
constexpr const char *HOTSPOT_GLYPH = "M12 13a1.5 1.5 0 1 0 0 3a1.5 1.5 0 1 0 0-3zM8 14.5a4 4 0 1 1 8 0M5 14.5a7 7 0 1 1 14 0M12 16v5";
constexpr const char *QR_SCAN_GLYPH = "M4 8V5h3M17 5h3v3M4 16v3h3M17 19h3v-3M8 9h3v3H8zM13 9h3v3h-3zM8 14h3v2H8zM14 14h2v2";
constexpr const char *CAMERA_GLYPH = "M4 8h3l2-2.5h6L17 8h3v11H4zM12 10.5a3 3 0 1 0 0 6a3 3 0 1 0 0-6z";
constexpr const char *PHONE_INFO_GLYPH = "M7 3h10v18H7zM11 18h2";
constexpr const char *UPDATE_ARROW_GLYPH = "M12 19V5M6 11l6-6 6 6";
constexpr const char *SHIELD_GLYPH = "M12 3l7 3v5.5c0 4.5-3 7.8-7 9.5-4-1.7-7-5-7-9.5V6zM9 12l2 2 4-4";
constexpr const char *MEDIA_PREV_GLYPH = "M6 6v12M18 7l-8 5 8 5z";
constexpr const char *MEDIA_PLAY_GLYPH = "M8 6l10 6-10 6z";
constexpr const char *MEDIA_NEXT_GLYPH = "M18 6v12M6 7l8 5-8 5z";

// Returns every built-in glyph path (used by validation unit tests).
std::vector<std::string> all_glyphs();

}  // namespace shell::layout
