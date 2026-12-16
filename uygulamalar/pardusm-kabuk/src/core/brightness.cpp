#include "core/brightness.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace shell::brightness {

int percent_to_raw(int percent, int max_raw)
{
    if (max_raw <= 0)
        return 0;
    const int clamped = std::clamp(percent, MIN_PERCENT, MAX_PERCENT);
    if (clamped == MAX_PERCENT)
        return max_raw;
    const double ratio = static_cast<double>(clamped) / 100.0;
    const double curved = std::pow(ratio, PERCEPTUAL_GAMMA);
    const long raw = std::lround(curved * static_cast<double>(max_raw));
    return static_cast<int>(std::clamp<long>(raw, 1L, static_cast<long>(max_raw)));
}

int raw_to_percent(int raw, int max_raw)
{
    if (max_raw <= 0 || raw <= 0)
        return MIN_PERCENT;
    if (raw >= max_raw)
        return MAX_PERCENT;
    const double ratio = static_cast<double>(raw) / static_cast<double>(max_raw);
    const double linear_pct = std::pow(ratio, 1.0 / PERCEPTUAL_GAMMA) * 100.0;
    const long pct = std::lround(linear_pct);
    return static_cast<int>(
        std::clamp<long>(pct, static_cast<long>(MIN_PERCENT), static_cast<long>(MAX_PERCENT)));
}

std::optional<VolumeStatus> parse_wpctl_volume(const std::string &output)
{
    const std::string prefix = "Volume:";
    const std::size_t pos = output.find(prefix);
    if (pos == std::string::npos)
        return std::nullopt;

    std::size_t idx = pos + prefix.size();
    while (idx < output.size() && (output[idx] == ' ' || output[idx] == '\t'))
        ++idx;
    if (idx >= output.size())
        return std::nullopt;

    if ((output[idx] < '0' || output[idx] > '9') && output[idx] != '.')
        return std::nullopt;

    const char *start = output.c_str() + idx;
    char *end = nullptr;
    const double ratio = std::strtod(start, &end);
    if (end == start || !std::isfinite(ratio) || ratio < 0.0)
        return std::nullopt;

    VolumeStatus status;
    const long pct = std::lround(ratio * 100.0);
    status.percent = static_cast<int>(std::clamp<long>(pct, 0L, 100L));
    status.muted = output.find("MUTED", static_cast<std::size_t>(end - output.c_str())) != std::string::npos;
    return status;
}

}  // namespace shell::brightness
