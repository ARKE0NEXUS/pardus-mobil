// Idle screen dimming and auto-lock state machine (K2.07).
//
// Pure C++17 state transitions:
//   Active --(dim_sec)--> Dimmed --(lock_sec)--> Locked
// Any user input restores Active immediately. Wake-lock inhibitors (video playback,
// active phone call, navigation) defer both dimming and locking.
#pragma once

#include <cstdint>

namespace shell::idle {

enum class IdleState {
    Active,
    Dimmed,
    Locked,
};

struct IdleConfig {
    int dim_sec = 45;
    int lock_sec = 60;
    bool enabled = true;
};

struct IdleAction {
    bool dim_screen = false;
    bool restore_brightness = false;
    bool lock_screen = false;
    bool blank_screen = false;

    bool is_noop() const
    {
        return !dim_screen && !restore_brightness && !lock_screen && !blank_screen;
    }
};

class IdleManager
{
public:
    explicit IdleManager(IdleConfig config = {}, std::int64_t start_ms = 0);

    void configure(IdleConfig config);
    const IdleConfig &config() const { return config_; }
    IdleState state() const { return state_; }
    int inhibitor_count() const { return inhibitors_; }

    IdleAction record_activity(std::int64_t now_ms);
    IdleAction acquire_inhibitor(std::int64_t now_ms);
    void release_inhibitor(std::int64_t now_ms);
    IdleAction tick(std::int64_t now_ms);
    void sync_external_lock(std::int64_t now_ms);

private:
    IdleConfig config_;
    IdleState state_ = IdleState::Active;
    std::int64_t last_activity_ms_ = 0;
    int inhibitors_ = 0;
};

}  // namespace shell::idle
