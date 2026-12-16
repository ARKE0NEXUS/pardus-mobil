// Perceptual display brightness curve (gamma 2.2: K2.08) and PipeWire volume parser (K2.12).
// Pure C++17 core module verified by unit tests and fuzz smoke tests.
#pragma once

#include <optional>
#include <string>

namespace shell::brightness {

constexpr int MIN_PERCENT = 5;
constexpr int MAX_PERCENT = 100;
constexpr double PERCEPTUAL_GAMMA = 2.2;

// Maps slider percentage [5..100] to raw hardware value [1..max_raw].
// Guarantees at least 1 so the backlight never shuts off completely via the slider.
int percent_to_raw(int percent, int max_raw);

// Maps hardware brightness [0..max_raw] back into slider percentage [5..100].
int raw_to_percent(int raw, int max_raw);

struct VolumeStatus {
    int percent = 0;  // [0..100]
    bool muted = false;
};

// Parses output from `wpctl get-volume @DEFAULT_AUDIO_SINK@` (e.g. "Volume: 0.72 [MUTED]").
std::optional<VolumeStatus> parse_wpctl_volume(const std::string &output);

}  // namespace shell::brightness
