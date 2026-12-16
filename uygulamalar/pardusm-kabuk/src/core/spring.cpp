#include "core/spring.h"

#include <algorithm>
#include <cmath>

namespace shell::core {

namespace {
constexpr double SUBSTEP_HZ = 240.0;
constexpr double MAX_FRAME_SEC = 0.05;
}  // namespace

bool Spring::advance(SpringValue &state, double dt, double threshold) const
{
    dt = std::clamp(dt, 0.0, MAX_FRAME_SEC);
    const double coeff = 2.0 * std::sqrt(stiffness) * damping;
    const int steps = std::max(1, static_cast<int>(std::ceil(dt * SUBSTEP_HZ)));
    const double step_dt = dt / steps;
    for (int i = 0; i < steps; ++i) {
        state.velocity += (stiffness * (state.target - state.value) - coeff * state.velocity) * step_dt;
        state.value += state.velocity * step_dt;
    }
    if (std::abs(state.target - state.value) < threshold && std::abs(state.velocity) < threshold * 10.0) {
        state.value = state.target;
        state.velocity = 0.0;
        return true;
    }
    return false;
}

}  // namespace shell::core
