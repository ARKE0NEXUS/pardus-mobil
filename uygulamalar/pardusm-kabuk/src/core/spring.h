// Damped harmonic spring physics used across shell transitions and gestures.
//
// Model parameters: stiffness k, damping ratio z (1 = critical damping),
// damping coefficient c = 2 * sqrt(k) * z. Integrated with semi-implicit Euler
// at 240 Hz substeps for frame-rate independence.
#pragma once

namespace shell::core {

// Single scalar animated by a damped spring (scale, position, opacity, etc.).
struct SpringValue {
    double value = 0.0;
    double velocity = 0.0;
    double target = 0.0;

    SpringValue() = default;
    SpringValue(double initial, double tgt) : value(initial), target(tgt) {}
    bool is_settled() const { return value == target && velocity == 0.0; }
};

struct Spring {
    // Default tuned curve: k = 380, z = 0.82 (~1% overshoot, ~0.3s settle)
    double stiffness = 380.0;
    double damping = 0.82;

    // Advances `state` by `dt` seconds. Snaps to target and returns true when
    // within `threshold` and speed drops below `threshold * 10`.
    // Typical thresholds: 0.4 for pixels, 0.0008 for normalized scale/opacity.
    bool advance(SpringValue &state, double dt, double threshold) const;
};

}  // namespace shell::core
