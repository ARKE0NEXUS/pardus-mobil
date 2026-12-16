#include "core/gesture.h"

#include <algorithm>
#include <cmath>

namespace shell::gesture {

namespace {
constexpr double VELOCITY_WINDOW_MS = 90.0;
constexpr double CANCEL_THRESHOLD_PX = 50.0;
constexpr double HORIZONTAL_THRESHOLD_PX = 30.0;
constexpr double HORIZONTAL_RATIO = 1.2;
constexpr double FLICK_VELOCITY_PX_MS = -0.6;
constexpr double SWITCH_DISTANCE_RATIO = 0.2;
constexpr double SWITCH_VELOCITY_PX_MS = 0.4;
}  // namespace

bool is_in_edge_zone(double y, double viewport_height)
{
    return y > viewport_height - EDGE_ZONE_PX;
}

Intent classify_intent(double dx, double upward, double vy)
{
    if (std::abs(dx) > HORIZONTAL_THRESHOLD_PX && std::abs(dx) > upward * HORIZONTAL_RATIO)
        return Intent::SwitchApp;
    if (upward < CANCEL_THRESHOLD_PX)
        return Intent::Cancel;
    if (vy < FLICK_VELOCITY_PX_MS)
        return Intent::Home;
    return Intent::Recents;
}

double app_scale(double upward, double viewport_height)
{
    if (viewport_height <= 0.0)
        return 1.0;
    const double t = std::clamp(upward / (viewport_height * 0.55), 0.0, 1.0);
    return 1.0 - 0.42 * t;
}

Tracker::Tracker(double x, double y, double t_ms) : start_x_(x), start_y_(y), samples_{{x, y, t_ms}} {}

void Tracker::push(double x, double y, double t_ms)
{
    samples_.push_back({x, y, t_ms});
    while (samples_.size() > 2 && t_ms - samples_.front().t > VELOCITY_WINDOW_MS)
        samples_.pop_front();
}

std::pair<double, double> Tracker::delta() const
{
    return {samples_.back().x - start_x_, samples_.back().y - start_y_};
}

std::pair<double, double> Tracker::velocity() const
{
    const Sample &first = samples_.front();
    const Sample &last = samples_.back();
    const double dt = std::max(1.0, last.t - first.t);
    return {(last.x - first.x) / dt, (last.y - first.y) / dt};
}

Intent Tracker::release(double viewport_width, const std::function<bool(int)> &can_switch) const
{
    const auto [dx, dy] = delta();
    const auto [vx, vy] = velocity();
    const Intent intent = classify_intent(dx, std::max(0.0, -dy), vy);
    if (intent != Intent::SwitchApp)
        return intent;
    const int direction = dx < 0.0 ? 1 : -1;
    const bool strong_enough =
        std::abs(dx) > viewport_width * SWITCH_DISTANCE_RATIO || std::abs(vx) > SWITCH_VELOCITY_PX_MS;
    return (strong_enough && can_switch(direction)) ? Intent::SwitchApp : Intent::Cancel;
}

}  // namespace shell::gesture
