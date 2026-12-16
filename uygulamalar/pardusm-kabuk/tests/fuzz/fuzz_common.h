// Shared fuzz entry points used by both libFuzzer targets (-DSHELL_FUZZ=ON)
// and deterministic fuzz smoke tests (fuzz-smoke, GL6.05 / Q1.06).
#pragma once

#include "core/brightness.h"
#include "core/desktop_entry.h"
#include "core/emergency_info.h"
#include "core/lock_state.h"
#include "core/notification_store.h"
#include "core/qr_payload.h"
#include "core/svg_path.h"
#include "core/text_util.h"
#include "core/wifi_model.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace shell::fuzz {

inline void fuzz_desktop(const std::uint8_t *data, std::size_t size)
{
    const std::string content(reinterpret_cast<const char *>(data), size);
    shell::desktop::Environment env;
    env.languages = {"tr_TR", "tr"};
    env.desktops = {"X-PardusM", "GNOME"};
    env.is_executable = [](const std::string &cmd) { return !cmd.empty() && cmd[0] != '!'; };
    const auto app = shell::desktop::parse(content, "fuzz.desktop", "/tmp/fuzz.desktop", env);
    if (app) {
        (void)shell::desktop::build_command(*app);
        (void)app->search_fields();
    }
}

inline void fuzz_svg_path(const std::uint8_t *data, std::size_t size)
{
    const std::string path_str(reinterpret_cast<const char *>(data), size);
    (void)shell::svg::parse(path_str);
}

inline void fuzz_text(const std::uint8_t *data, std::size_t size)
{
    const std::string s(reinterpret_cast<const char *>(data), size);
    const auto cps = shell::text::decode_utf8(s);
    (void)shell::text::encode_utf8(cps);
    (void)shell::text::to_lower(s);
    (void)shell::text::fold_accents(s);
    (void)shell::text::sort_key(s);
    const std::size_t mid = size / 2;
    const std::string query(reinterpret_cast<const char *>(data), mid);
    const std::string field(reinterpret_cast<const char *>(data + mid), size - mid);
    (void)shell::text::matches(query, {field, s});
}

inline void fuzz_notifications(const std::uint8_t *data, std::size_t size)
{
    shell::notify::NotificationBox box;
    std::size_t i = 0;
    while (i < size) {
        const std::uint8_t op = data[i++] % 5;
        if (op == 0) {
            shell::notify::Notification item;
            const std::size_t app_len = (i < size) ? (data[i++] % 24) : 0;
            const std::size_t actual_app = std::min(app_len, size - i);
            item.app_name.assign(reinterpret_cast<const char *>(data + i), actual_app);
            i += actual_app;
            const std::size_t sum_len = (i < size) ? (data[i++] % 40) : 0;
            const std::size_t actual_sum = std::min(sum_len, size - i);
            item.summary.assign(reinterpret_cast<const char *>(data + i), actual_sum);
            i += actual_sum;
            item.urgency = shell::notify::parse_urgency((i < size) ? static_cast<int>(data[i++]) : 1);
            item.persistent = (i < size) && ((data[i++] & 1u) != 0);
            item.timeout_ms = (i < size) ? static_cast<std::int32_t>(static_cast<std::int8_t>(data[i++])) * 200 : -1;
            const std::uint32_t replace_id = (i < size) ? static_cast<std::uint32_t>(data[i++] % 8) : 0;
            item.actions = shell::notify::parse_actions({item.app_name, item.summary, "k"});
            const std::uint32_t id = box.push(std::move(item), replace_id);
            if (const auto stored = box.find(id)) {
                (void)box.should_show_popup(*stored);
                (void)box.effective_timeout_ms(*stored);
            }
        } else if (op == 1) {
            const std::uint32_t id = (i < size) ? static_cast<std::uint32_t>(data[i++] % 64) : 0;
            (void)box.close(id);
        } else if (op == 2) {
            box.set_do_not_disturb((i < size) && ((data[i++] & 1u) != 0));
        } else if (op == 3) {
            (void)box.clear_all((i < size) && ((data[i++] & 1u) != 0));
        } else {
            (void)box.apps();
        }
    }
}

inline void fuzz_lock_state(const std::uint8_t *data, std::size_t size)
{
    const std::string content(reinterpret_cast<const char *>(data), size);
    const auto state = shell::lock::decode(content);
    (void)shell::lock::encode(state);
    (void)shell::lock::remaining_penalty_seconds(state, 1000000);
}

inline void fuzz_emergency_info(const std::uint8_t *data, std::size_t size)
{
    const std::string content(reinterpret_cast<const char *>(data), size);
    const auto info = shell::emergency::decode(content);
    (void)shell::emergency::encode(info);
    (void)shell::emergency::is_emergency_number(content);
}

inline void fuzz_brightness(const std::uint8_t *data, std::size_t size)
{
    const std::string output(reinterpret_cast<const char *>(data), size);
    (void)shell::brightness::parse_wpctl_volume(output);
    if (size >= 4) {
        const int pct = static_cast<int>(static_cast<std::int8_t>(data[0]));
        const int max_raw = static_cast<int>(data[1]) | (static_cast<int>(data[2]) << 8);
        const int raw = shell::brightness::percent_to_raw(pct, max_raw);
        (void)shell::brightness::raw_to_percent(raw, max_raw);
    }
}

inline void fuzz_wifi_and_qr(const std::uint8_t *data, std::size_t size)
{
    const std::string s(reinterpret_cast<const char *>(data), size);
    (void)shell::wifi::parse_nmcli_scan(s);
    (void)shell::wifi::build_hotspot_qr_payload(s, s, (size & 1U) != 0);
    if (size <= 96)
        (void)shell::wifi::encode_qr_code(s);
    (void)shell::qr::parse_qr_payload(s);
}

}  // namespace shell::fuzz
