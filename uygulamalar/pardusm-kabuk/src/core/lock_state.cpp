#include "core/lock_state.h"

#include <algorithm>
#include <cerrno>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <vector>

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace shell::lock {

namespace {

bool parse_nonneg_int64(const std::string &s, std::int64_t &out)
{
    if (s.empty() || s.size() > 20)
        return false;
    char *end = nullptr;
    errno = 0;
    const long long val = std::strtoll(s.c_str(), &end, 10);
    if (errno != 0 || end != s.c_str() + s.size() || val < 0)
        return false;
    out = static_cast<std::int64_t>(val);
    return true;
}

}  // namespace

int penalty_seconds_for_failures(int failures)
{
    if (failures < 3)
        return 0;
    const int exp = std::min(failures - 3, 6);
    return std::min(MAX_PENALTY_SEC, 5 << exp);
}

int remaining_penalty_seconds(const LockPenaltyState &state, std::int64_t now_sec)
{
    if (state.until_epoch_sec <= now_sec)
        return 0;
    const std::int64_t diff = state.until_epoch_sec - now_sec;
    return static_cast<int>(std::min<std::int64_t>(MAX_PENALTY_SEC, diff));
}

LockPenaltyState record_failed_attempt(const LockPenaltyState &previous, std::int64_t now_sec)
{
    LockPenaltyState next;
    next.failures = std::clamp(previous.failures, 0, 999) + 1;
    const int penalty = penalty_seconds_for_failures(next.failures);
    next.until_epoch_sec = (penalty > 0 && now_sec > 0) ? (now_sec + penalty) : 0;
    return next;
}

std::string encode(const LockPenaltyState &state)
{
    return "failures=" + std::to_string(std::max(0, state.failures)) + "\nuntil="
           + std::to_string(std::max<std::int64_t>(0, state.until_epoch_sec)) + "\n";
}

LockPenaltyState decode(const std::string &content)
{
    LockPenaltyState state;
    std::istringstream stream(content);
    std::string line;
    int count = 0;
    while (std::getline(stream, line) && count < 16) {
        ++count;
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        const std::size_t eq = line.find('=');
        if (eq == std::string::npos)
            continue;
        const std::string key = line.substr(0, eq);
        const std::string val_str = line.substr(eq + 1);
        std::int64_t val = 0;
        if (!parse_nonneg_int64(val_str, val))
            continue;
        if (key == "failures" || key == "hata")
            state.failures = static_cast<int>(std::min<std::int64_t>(1000, val));
        else if (key == "until" || key == "bitis")
            state.until_epoch_sec = val;
    }
    return state;
}

std::string default_state_path()
{
    const char *xdg_state = std::getenv("XDG_STATE_HOME");
    if (xdg_state && xdg_state[0] == '/')
        return std::string(xdg_state) + "/pardusm/lock-penalty.txt";
    const char *home = std::getenv("HOME");
    if (home && home[0] == '/')
        return std::string(home) + "/.local/state/pardusm/lock-penalty.txt";
    return {};
}

LockPenaltyState read_from_file(const std::string &path)
{
    if (path.empty())
        return {};
    std::ifstream stream(path);
    if (!stream)
        return {};
    std::ostringstream buf;
    buf << stream.rdbuf();
    return decode(buf.str());
}

bool write_to_file(const std::string &path, const LockPenaltyState &state)
{
    if (path.empty())
        return false;
    namespace fs = std::filesystem;
    std::error_code ec;
    const fs::path p(path);
    const fs::path parent = p.parent_path();
    if (!parent.empty()) {
        fs::create_directories(parent, ec);
        if (ec)
            return false;
        ::chmod(parent.c_str(), 0700);
    }
    const std::string tmp_path = path + ".tmp";
    const int fd = ::open(tmp_path.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
    if (fd < 0)
        return false;
    const std::string payload = encode(state);
    const ssize_t written = ::write(fd, payload.data(), payload.size());
    const bool ok = (written == static_cast<ssize_t>(payload.size())) && (::fsync(fd) == 0);
    ::close(fd);
    if (!ok) {
        ::unlink(tmp_path.c_str());
        return false;
    }
    if (::rename(tmp_path.c_str(), path.c_str()) != 0) {
        ::unlink(tmp_path.c_str());
        return false;
    }
    return true;
}

void clear_file(const std::string &path)
{
    if (!path.empty())
        ::unlink(path.c_str());
}

bool is_alpha_password_enabled()
{
    std::vector<std::string> candidates;
    if (const char *xdg = std::getenv("XDG_CONFIG_HOME"); xdg && xdg[0] == '/')
        candidates.emplace_back(std::string(xdg) + "/pardusm/lock.conf");
    if (const char *home = std::getenv("HOME"); home && home[0] == '/')
        candidates.emplace_back(std::string(home) + "/.config/pardusm/lock.conf");
    candidates.emplace_back("/etc/pardusm/lock.conf");

    for (const auto &cfg : candidates) {
        std::ifstream f(cfg);
        if (!f)
            continue;
        std::string line;
        while (std::getline(f, line)) {
            if (!line.empty() && line.back() == '\r')
                line.pop_back();
            if (line == "alpha_password=true" || line == "alpha_password=1" || line == "mode=password")
                return true;
            if (line == "alpha_password=false" || line == "alpha_password=0" || line == "mode=pin")
                return false;
        }
    }
    return false;
}

}  // namespace shell::lock
