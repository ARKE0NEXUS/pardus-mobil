// Persistent lock-screen authentication backoff state (GL1.06): Qt-free C++17.
// Failed attempts and lockout timestamps persist across crashes and reboots under $XDG_STATE_HOME.
#pragma once

#include <cstdint>
#include <string>

namespace shell::lock {

constexpr int MAX_PENALTY_SEC = 300;  // 5 minute cap

struct LockPenaltyState {
    int failures = 0;
    std::int64_t until_epoch_sec = 0;  // 0 means no active lockout
};

// Backoff schedule: 1-2 failures -> 0s, 3 -> 5s, 4 -> 10s, ..., capped at MAX_PENALTY_SEC.
int penalty_seconds_for_failures(int failures);

// Remaining lockout seconds at `now_sec`; bounded by MAX_PENALTY_SEC even on clock skew backward.
int remaining_penalty_seconds(const LockPenaltyState &state, std::int64_t now_sec);

// Returns updated state after another failed authentication attempt.
LockPenaltyState record_failed_attempt(const LockPenaltyState &previous, std::int64_t now_sec);

std::string encode(const LockPenaltyState &state);
LockPenaltyState decode(const std::string &content);

// Resolves $XDG_STATE_HOME/pardusm/lock-penalty.txt or $HOME/.local/state/pardusm/lock-penalty.txt.
std::string default_state_path();

LockPenaltyState read_from_file(const std::string &path);
bool write_to_file(const std::string &path, const LockPenaltyState &state);
void clear_file(const std::string &path);

// Returns true only when alphanumeric/letter unlock mode is explicitly configured
// in $XDG_CONFIG_HOME/pardusm/lock.conf, ~/.config/pardusm/lock.conf, or /etc/pardusm/lock.conf.
bool is_alpha_password_enabled();

}  // namespace shell::lock
