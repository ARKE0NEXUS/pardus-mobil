// Edge swipe gesture recognizer: translates touch trails into shell navigation intents.
// Independent of rendering and Wayland; coordinates are logical pixels and milliseconds.
#pragma once

#include <deque>
#include <functional>
#include <utility>

namespace shell::gesture {

// Bottom edge zone (logical px): gestures must begin within this band.
constexpr double EDGE_ZONE_PX = 44.0;

// Recognized navigation intent on bottom-edge gesture release.
enum class Intent {
    Home,         // Fast upward flick
    Recents,      // Drag upward and pause
    SwitchApp,    // Horizontal swipe to adjacent app
    Cancel,       // Released before crossing threshold
};

bool is_in_edge_zone(double y, double viewport_height);

// Classifies an ongoing swipe. dx: horizontal displacement, upward: max(0, -dy), vy: px/ms.
Intent classify_intent(double dx, double upward, double vy);

// Interactive scale of an app dragged upward: reaches 0.58 at 55% screen height.
double app_scale(double upward, double viewport_height);

// Touch trail over the trailing 90 ms velocity window (x, y in px; t in ms).
class Tracker
{
public:
    Tracker(double x, double y, double t_ms);
    void push(double x, double y, double t_ms);
    std::pair<double, double> delta() const;     // displacement from origin (dx, dy)
    std::pair<double, double> velocity() const;  // velocity over recent 90 ms window (px/ms)

    // Evaluates release decision. `can_switch(dir)` reports whether an adjacent window exists
    // in that direction (+1 next / left swipe, -1 previous). Insufficient horizontal swipes cancel.
    Intent release(double viewport_width, const std::function<bool(int)> &can_switch) const;

private:
    struct Sample {
        double x, y, t;
    };
    double start_x_, start_y_;
    std::deque<Sample> samples_;
};

}  // namespace shell::gesture
