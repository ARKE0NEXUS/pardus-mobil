#include "core/idle_manager.h"

#include <algorithm>

namespace shell::idle {

namespace {

IdleConfig clamp_config(IdleConfig cfg)
{
    constexpr int MIN_SEC = 5;
    constexpr int MAX_SEC = 3600;
    cfg.dim_sec = std::clamp(cfg.dim_sec, MIN_SEC, MAX_SEC);
    cfg.lock_sec = std::clamp(cfg.lock_sec, cfg.dim_sec, MAX_SEC);
    return cfg;
}

}  // namespace

IdleManager::IdleManager(IdleConfig config, std::int64_t start_ms)
    : config_(clamp_config(config)), last_activity_ms_(start_ms)
{
}

void IdleManager::configure(IdleConfig config)
{
    config_ = clamp_config(config);
}

IdleAction IdleManager::record_activity(std::int64_t now_ms)
{
    IdleAction action;
    last_activity_ms_ = now_ms;
    if (state_ != IdleState::Active) {
        state_ = IdleState::Active;
        action.restore_brightness = true;
    }
    return action;
}

IdleAction IdleManager::acquire_inhibitor(std::int64_t now_ms)
{
    ++inhibitors_;
    last_activity_ms_ = now_ms;
    IdleAction action;
    if (state_ == IdleState::Dimmed) {
        state_ = IdleState::Active;
        action.restore_brightness = true;
    }
    return action;
}

void IdleManager::release_inhibitor(std::int64_t now_sec_ms)
{
    if (inhibitors_ > 0)
        --inhibitors_;
    if (inhibitors_ == 0)
        last_activity_ms_ = now_sec_ms;
}

IdleAction IdleManager::tick(std::int64_t now_ms)
{
    IdleAction action;
    if (!config_.enabled || inhibitors_ > 0)
        return action;

    const std::int64_t elapsed_ms = std::max<std::int64_t>(0, now_ms - last_activity_ms_);
    const std::int64_t dim_ms = static_cast<std::int64_t>(config_.dim_sec) * 1000;
    const std::int64_t lock_ms = static_cast<std::int64_t>(config_.lock_sec) * 1000;

    if (state_ != IdleState::Locked && elapsed_ms >= lock_ms) {
        state_ = IdleState::Locked;
        action.lock_screen = true;
        action.blank_screen = true;
        return action;
    }

    if (state_ == IdleState::Active && elapsed_ms >= dim_ms) {
        state_ = IdleState::Dimmed;
        action.dim_screen = true;
        return action;
    }

    return action;
}

void IdleManager::sync_external_lock(std::int64_t now_ms)
{
    state_ = IdleState::Locked;
    last_activity_ms_ = now_ms;
}

}  // namespace shell::idle
