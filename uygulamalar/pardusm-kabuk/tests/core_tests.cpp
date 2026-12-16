// Zero-dependency unit tests for the Pardus Mobile shell core (standard C++17).
// Runs both natively and inside minimal Debian chroot builds without Qt.
#include "core/bluetooth_model.h"
#include "core/brightness.h"
#include "core/desktop_entry.h"
#include "core/emergency_info.h"
#include "core/gesture.h"
#include "core/idle_manager.h"
#include "core/layout_catalog.h"
#include "core/lock_state.h"
#include "core/notification_store.h"
#include "core/qr_payload.h"
#include "core/recent_apps_model.h"
#include "core/spring.h"
#include "core/svg_path.h"
#include "core/text_util.h"
#include "core/wifi_model.h"
#include "core/window_list.h"

#include <algorithm>
#include <clocale>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <vector>

namespace {

struct TestCase {
    const char *name;
    void (*fn)();
};

std::vector<TestCase> &registry()
{
    static std::vector<TestCase> list;
    return list;
}

int failures = 0;

struct Registrar {
    Registrar(const char *name, void (*fn)()) { registry().push_back({name, fn}); }
};

#define SHELL_TEST(name)                        \
    void name();                                \
    const Registrar reg_##name(#name, name);    \
    void name()

#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            std::fprintf(stderr, "    FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            ++failures;                                                          \
        }                                                                        \
    } while (0)

#define CHECK_EQ(a, b)                                                                            \
    do {                                                                                          \
        const auto &a_ = (a);                                                                     \
        const auto &b_ = (b);                                                                     \
        if (!(a_ == b_)) {                                                                        \
            std::fprintf(stderr, "    FAIL %s:%d: %s == %s\n", __FILE__, __LINE__, #a, #b);       \
            ++failures;                                                                           \
        }                                                                                         \
    } while (0)

#define CHECK_NEAR(a, b, tol)                                                                                \
    do {                                                                                                     \
        const double a_ = (a);                                                                               \
        const double b_ = (b);                                                                               \
        if (!(std::abs(a_ - b_) <= (tol))) {                                                                 \
            std::fprintf(stderr, "    FAIL %s:%d: |%s - %s| <= %g\n", __FILE__, __LINE__, #a, #b, (tol));    \
            ++failures;                                                                                      \
        }                                                                                                    \
    } while (0)

using namespace shell::core;
using StringList = std::vector<std::string>;

std::pair<double, double> run_spring(const Spring &spring, SpringValue val, double threshold)
{
    double elapsed = 0.0;
    double peak = val.value;
    while (!spring.advance(val, 1.0 / 60.0, threshold)) {
        elapsed += 1.0 / 60.0;
        peak = std::max(peak, val.value);
        if (elapsed > 5.0)
            break;
    }
    CHECK(val.value == val.target);
    return {elapsed, peak};
}

SHELL_TEST(spring_settles_quickly_with_minimal_overshoot)
{
    const auto [elapsed, peak] = run_spring(Spring{}, SpringValue(0.0, 1.0), 0.0008);
    CHECK(elapsed < 0.6);
    CHECK(peak > 1.005 && peak < 1.02);
}

SHELL_TEST(spring_critical_damping_has_no_overshoot)
{
    const auto [elapsed, peak] = run_spring(Spring{380.0, 1.0}, SpringValue(0.0, 1.0), 0.0008);
    (void)elapsed;
    CHECK(peak <= 1.0 + 1e-9);
}

SHELL_TEST(spring_carries_initial_velocity)
{
    const Spring spring;
    SpringValue still(0.0, 100.0);
    SpringValue flung = still;
    flung.velocity = 2000.0;
    spring.advance(still, 0.05, 0.4);
    spring.advance(flung, 0.05, 0.4);
    CHECK(flung.value > still.value + 30.0);
}

SHELL_TEST(spring_is_frame_rate_independent)
{
    const Spring spring;
    SpringValue a(0.0, 1.0);
    SpringValue b(0.0, 1.0);
    for (int i = 0; i < 12; ++i)
        spring.advance(a, 1.0 / 60.0, 0.0);
    for (int i = 0; i < 24; ++i)
        spring.advance(b, 1.0 / 120.0, 0.0);
    CHECK(std::abs(a.value - b.value) < 1e-3);
}

SHELL_TEST(spring_clamps_long_frames)
{
    const Spring spring;
    SpringValue a(0.0, 1.0);
    SpringValue b(0.0, 1.0);
    spring.advance(a, 1.0, 0.0);
    spring.advance(b, 0.05, 0.0);
    CHECK(a.value == b.value && a.velocity == b.velocity);
}

shell::gesture::Tracker build_trail(const std::vector<std::pair<double, double>> &pts, double step_ms)
{
    shell::gesture::Tracker tracker(pts[0].first, pts[0].second, 0.0);
    for (std::size_t i = 1; i < pts.size(); ++i)
        tracker.push(pts[i].first, pts[i].second, static_cast<double>(i) * step_ms);
    return tracker;
}

const auto ALLOW_ALL = [](int) { return true; };

SHELL_TEST(gesture_bottom_edge_detection)
{
    CHECK(shell::gesture::is_in_edge_zone(830.0, 844.0));
    CHECK(!shell::gesture::is_in_edge_zone(790.0, 844.0));
}

SHELL_TEST(gesture_fast_flick_triggers_home)
{
    const auto tracker = build_trail({{195, 830}, {195, 760}, {195, 680}, {195, 630}}, 16.0);
    CHECK(tracker.release(390.0, ALLOW_ALL) == shell::gesture::Intent::Home);
}

SHELL_TEST(gesture_drag_and_pause_triggers_recents)
{
    auto tracker = build_trail({{195, 830}, {195, 700}, {195, 630}}, 16.0);
    tracker.push(195, 630, 100.0);
    tracker.push(195, 630, 250.0);
    CHECK(tracker.release(390.0, ALLOW_ALL) == shell::gesture::Intent::Recents);
}

SHELL_TEST(gesture_short_drag_cancels)
{
    const auto tracker = build_trail({{195, 830}, {195, 800}}, 200.0);
    CHECK(tracker.release(390.0, ALLOW_ALL) == shell::gesture::Intent::Cancel);
}

SHELL_TEST(gesture_horizontal_swipe_switches_app)
{
    const auto tracker = build_trail({{195, 830}, {120, 820}, {60, 815}}, 30.0);
    int requested_dir = 0;
    const auto intent = tracker.release(390.0, [&](int dir) {
        requested_dir = dir;
        return true;
    });
    CHECK(intent == shell::gesture::Intent::SwitchApp);
    CHECK_EQ(requested_dir, 1);
}

SHELL_TEST(gesture_horizontal_swipe_cancels_without_neighbor)
{
    const auto tracker = build_trail({{195, 830}, {120, 820}, {60, 815}}, 30.0);
    CHECK(tracker.release(390.0, [](int) { return false; }) == shell::gesture::Intent::Cancel);
}

SHELL_TEST(gesture_app_scale_bounds)
{
    CHECK(shell::gesture::app_scale(0.0, 844.0) == 1.0);
    CHECK_NEAR(shell::gesture::app_scale(10000.0, 844.0), 0.58, 1e-9);
    CHECK_NEAR(shell::gesture::app_scale(50.0, 0.0), 1.0, 1e-9);
}

SHELL_TEST(text_turkish_lowercase_rules)
{
    CHECK_EQ(shell::text::to_lower("IŞIK İzmir ĞÜÇÖ"), std::string("ışık izmir ğüçö"));
}

SHELL_TEST(text_diacritic_insensitive_matching)
{
    CHECK(shell::text::matches("isik", {"Işık Ayarı"}));
    CHECK(shell::text::matches("ÇAĞRI", {"çağrılar"}));
    CHECK(shell::text::matches("cagri", {"Çağrılar"}));
    CHECK(shell::text::matches("", {"anything"}));
    CHECK(shell::text::matches("  web ", {"Browser", "Web"}));
    CHECK(!shell::text::matches("maps", {"Calendar", "takvim"}));
}

SHELL_TEST(text_turkish_alphabet_collation)
{
    StringList items = {"Çizim", "Ses", "Ilık", "İnce", "Cep", "Şema", "Dosyalar", "2048"};
    std::sort(items.begin(), items.end(), [](const std::string &a, const std::string &b) {
        return shell::text::sort_key(a) < shell::text::sort_key(b);
    });
    CHECK_EQ(items, (StringList{"2048", "Cep", "Çizim", "Dosyalar", "Ilık", "İnce", "Ses", "Şema"}));
}

SHELL_TEST(text_date_and_time_formatting)
{
    CHECK_EQ(shell::text::format_date(2, 15, 12, true), std::string("Salı, 15 Aralık"));
    CHECK_EQ(shell::text::format_date(7, 1, 1, true), std::string("Pazar, 1 Ocak"));
    CHECK_EQ(shell::text::format_date(2, 15, 12, false), std::string("Tuesday, December 15"));
    CHECK_EQ(shell::text::format_time(9, 5), std::string("09:05"));
}

SHELL_TEST(text_utf8_round_trip)
{
    const std::string sample = "Pardus Mobil — ğüşiöç İI ✓ 𐰀";
    CHECK_EQ(shell::text::encode_utf8(shell::text::decode_utf8(sample)), sample);
}

SHELL_TEST(layout_pinned_apps_first_then_alphabetical)
{
    std::vector<std::pair<std::string, std::string>> entries = {
        {"org.gnome.Weather.desktop", "Weather"},       {"org.gnome.TextEditor.desktop", "Text Editor"},
        {"org.gnome.Calls.desktop", "Calls"},           {"org.gnome.Console.desktop", "Console"},
        {"org.gnome.Epiphany.desktop", "Web"},          {"io.bassi.Amberol.desktop", "Amberol"},
    };
    std::sort(entries.begin(), entries.end(), [](const auto &a, const auto &b) {
        return shell::layout::sort_rank(a.first, a.second) < shell::layout::sort_rank(b.first, b.second);
    });
    StringList names;
    for (const auto &[id, title] : entries)
        names.push_back(title);
    CHECK_EQ(names, (StringList{"Calls", "Web", "Amberol", "Weather", "Console", "Text Editor"}));
}

SHELL_TEST(layout_color_palette_and_hash_bounds)
{
    CHECK_EQ(std::string(shell::layout::ICON_COLORS[shell::layout::color_index("tr.org.pardus.mobil.Merkez.desktop")]),
             std::string("#0284C7"));
    CHECK_EQ(std::string(shell::layout::ICON_COLORS[shell::layout::color_index("org.gnome.Calls.desktop")]),
             std::string("#22C55E"));
    CHECK_EQ(shell::layout::color_index("sample.desktop"), shell::layout::color_index("sample.desktop"));
    CHECK(shell::layout::color_index("sample.desktop") < shell::layout::ICON_COLORS.size());
}

shell::desktop::Environment make_test_env()
{
    shell::desktop::Environment env;
    env.languages = {"tr_TR", "tr"};
    env.desktops = {"X-PardusM", "GNOME"};
    env.is_executable = [](const std::string &cmd) { return cmd != "/missing/bin"; };
    return env;
}

const char *const SAMPLE_CALLS_DESKTOP = R"([Desktop Entry]
# comment
Name=Calls
Name[tr]=Aramalar
GenericName=Phone
Comment=Make phone calls
Comment[tr_TR]=Telefon araması yap
Icon=org.gnome.Calls
Exec=gnome-calls %U
Type=Application
Keywords=Telephone;Call\;Dial;
Keywords[tr]=Telefon;Arama;

[Desktop Action new]
Name=Other action
Exec=wrong
)";

SHELL_TEST(desktop_localized_fields_and_action_isolation)
{
    const auto app = shell::desktop::parse(SAMPLE_CALLS_DESKTOP, "org.gnome.Calls.desktop",
                                           "/x/org.gnome.Calls.desktop", make_test_env());
    CHECK(app.has_value());
    if (!app)
        return;
    CHECK_EQ(app->name, std::string("Aramalar"));
    CHECK_EQ(app->comment, std::string("Telefon araması yap"));
    CHECK_EQ(app->generic_name, std::string("Phone"));
    CHECK_EQ(app->exec, std::string("gnome-calls %U"));
    CHECK_EQ(app->keywords, (StringList{"Telefon", "Arama"}));
    CHECK(shell::text::matches("telefon", app->search_fields()));
}

SHELL_TEST(desktop_escaped_semicolon_list)
{
    auto env = make_test_env();
    env.languages.clear();
    const auto app = shell::desktop::parse(SAMPLE_CALLS_DESKTOP, "a.desktop", "/x/a.desktop", env);
    CHECK(app.has_value());
    if (app)
        CHECK_EQ(app->keywords, (StringList{"Telephone", "Call;Dial"}));
}

SHELL_TEST(desktop_visibility_filters)
{
    const auto env = make_test_env();
    const std::string base = "[Desktop Entry]\nName=A\nExec=a\n";
    CHECK(shell::desktop::parse(base + "Type=Application\n", "a", "a", env).has_value());
    CHECK(!shell::desktop::parse(base + "Type=Link\n", "a", "a", env).has_value());
    CHECK(!shell::desktop::parse(base + "Type=Application\nNoDisplay=true\n", "a", "a", env).has_value());
    CHECK(!shell::desktop::parse(base + "Type=Application\nHidden=true\n", "a", "a", env).has_value());
    CHECK(!shell::desktop::parse(base + "Type=Application\nOnlyShowIn=KDE;\n", "a", "a", env).has_value());
    CHECK(shell::desktop::parse(base + "Type=Application\nOnlyShowIn=KDE;GNOME;\n", "a", "a", env).has_value());
    CHECK(!shell::desktop::parse(base + "Type=Application\nNotShowIn=X-PardusM;\n", "a", "a", env).has_value());
    CHECK(!shell::desktop::parse(base + "Type=Application\nTryExec=/missing/bin\n", "a", "a", env).has_value());
    CHECK(!shell::desktop::parse("[Desktop Entry]\nName=A\nType=Application\n", "a", "a", env).has_value());
}

shell::desktop::AppEntry app_with_exec(const std::string &exec)
{
    shell::desktop::AppEntry app;
    app.name = "AppName";
    app.icon = "app-icon";
    app.file_path = "/d/a.desktop";
    app.exec = exec;
    return app;
}

SHELL_TEST(desktop_exec_field_codes)
{
    CHECK_EQ(shell::desktop::build_command(app_with_exec("gnome-calls %U")), (StringList{"gnome-calls"}));
    CHECK_EQ(shell::desktop::build_command(app_with_exec("app %i --name=%c %k %%x")),
             (StringList{"app", "--icon", "app-icon", "--name=AppName", "/d/a.desktop", "%x"}));
    CHECK_EQ(shell::desktop::build_command(app_with_exec("  a   b  ")), (StringList{"a", "b"}));
}

SHELL_TEST(desktop_exec_quoting_and_escapes)
{
    CHECK_EQ(shell::desktop::build_command(app_with_exec(R"(sh -c "echo \"hello world\" \$HOME")")),
             (StringList{"sh", "-c", "echo \"hello world\" $HOME"}));
    CHECK_EQ(shell::desktop::build_command(app_with_exec(R"("/opt/My App/run" --x)")),
             (StringList{"/opt/My App/run", "--x"}));
    CHECK_EQ(shell::desktop::build_command(app_with_exec(R"(a "unclosed)")), StringList{});
}

SHELL_TEST(desktop_scan_directory_precedence)
{
    namespace fs = std::filesystem;
    const fs::path root = fs::temp_directory_path() / "pardusm-shell-core-test";
    fs::remove_all(root);
    fs::create_directories(root / "home");
    fs::create_directories(root / "system" / "kde");
    auto write_file = [](const fs::path &p, const std::string &s) { std::ofstream(p) << s; };
    const std::string prefix = "[Desktop Entry]\nType=Application\nExec=x\nName=";
    write_file(root / "system" / "a.desktop", prefix + "System A\n");
    write_file(root / "system" / "b.desktop", prefix + "B\n");
    write_file(root / "system" / "kde" / "c.desktop", prefix + "C\n");
    write_file(root / "system" / "text.txt", prefix + "Ignored\n");
    write_file(root / "home" / "a.desktop", prefix + "Home A\n");
    write_file(root / "home" / "b.desktop", prefix + "B\nHidden=true\n");

    const auto apps =
        shell::desktop::scan({(root / "home").string(), (root / "system").string(), (root / "missing").string()},
                             make_test_env());
    StringList names, ids;
    for (const auto &app : apps) {
        names.push_back(app.name);
        ids.push_back(app.id);
    }
    CHECK_EQ(names, (StringList{"Home A", "C"}));
    CHECK_EQ(ids, (StringList{"a.desktop", "kde-c.desktop"}));
    fs::remove_all(root);
}

SHELL_TEST(desktop_wm_class_parsing)
{
    const auto app = shell::desktop::parse(
        "[Desktop Entry]\nType=Application\nName=F\nExec=firefox\nStartupWMClass=firefox-esr\n",
        "firefox.desktop", "/x", make_test_env());
    CHECK(app.has_value() && app->wm_class == "firefox-esr");
}

SHELL_TEST(svg_relative_commands_and_rect)
{
    using shell::svg::Segment;
    const auto segs = shell::svg::parse("M4 6h16v14H4z");
    CHECK_EQ(segs.size(), std::size_t{5});
    if (segs.size() != 5)
        return;
    CHECK(segs[0].type == Segment::Move && segs[0].a.x == 4 && segs[0].a.y == 6);
    CHECK(segs[1].type == Segment::Line && segs[1].a.x == 20 && segs[1].a.y == 6);
    CHECK(segs[2].a.x == 20 && segs[2].a.y == 20);
    CHECK(segs[3].a.x == 4 && segs[3].a.y == 20);
    CHECK(segs[4].type == Segment::Close);
}

SHELL_TEST(svg_repeated_arguments)
{
    using shell::svg::Segment;
    const auto segs = shell::svg::parse("M5 4h4l2 5-2.5 1.5M1 1 2 2 3 3");
    CHECK_EQ(segs.size(), std::size_t{7});
    if (segs.size() != 7)
        return;
    CHECK_NEAR(segs[2].a.x, 11.0, 1e-6);
    CHECK_NEAR(segs[2].a.y, 9.0, 1e-6);
    CHECK_NEAR(segs[3].a.x, 8.5, 1e-6);
    CHECK_NEAR(segs[3].a.y, 10.5, 1e-6);
    CHECK(segs[4].type == Segment::Move && segs[5].type == Segment::Line && segs[6].a.x == 3);
}

SHELL_TEST(svg_arc_generates_circle_curves)
{
    using shell::svg::Segment;
    const auto segs = shell::svg::parse("M12 3a9 9 0 1 0 0 18");
    CHECK(segs.size() >= 3);
    for (std::size_t i = 1; i < segs.size(); ++i) {
        CHECK(segs[i].type == Segment::Curve);
        CHECK_NEAR(std::hypot(segs[i].c.x - 12.0, segs[i].c.y - 12.0), 9.0, 1e-9);
    }
    CHECK_NEAR(segs.back().c.x, 12.0, 1e-6);
    CHECK_NEAR(segs.back().c.y, 21.0, 1e-6);
    CHECK(segs[1].c.x < 12.0);
}

SHELL_TEST(svg_compact_arc_flags_and_decimals)
{
    const auto segs = shell::svg::parse("M9 18a3 3 0 1 1-6 0M0 0L.5.5");
    CHECK(!segs.empty());
    if (!segs.empty()) {
        CHECK(segs.back().type == shell::svg::Segment::Line);
        CHECK_NEAR(segs.back().a.x, 0.5, 1e-6);
        CHECK_NEAR(segs.back().a.y, 0.5, 1e-6);
    }
}

SHELL_TEST(svg_invalid_paths_return_empty)
{
    CHECK(shell::svg::parse("12 3").empty());
    CHECK(shell::svg::parse("M1").empty());
    CHECK(shell::svg::parse("M1 1 X 3").empty());
    CHECK(shell::svg::parse("M1 1z 3").empty());
    CHECK(shell::svg::parse("").empty());
}

SHELL_TEST(svg_locale_independent_float_parsing)
{
    const char *prev = std::setlocale(LC_NUMERIC, nullptr);
    const std::string backup = prev ? prev : "C";
    std::setlocale(LC_NUMERIC, "tr_TR.UTF-8");
    const auto segs = shell::svg::parse("M2.5 3.75L+10.25 -4.5a1.5 2.5 0 0 1 3.0 0");
    std::setlocale(LC_NUMERIC, backup.c_str());
    CHECK(segs.size() >= 3);
    CHECK_NEAR(segs[0].a.x, 2.5, 1e-6);
    CHECK_NEAR(segs[0].a.y, 3.75, 1e-6);
    CHECK_NEAR(segs[1].a.x, 10.25, 1e-6);
    CHECK_NEAR(segs[1].a.y, -4.5, 1e-6);
}

SHELL_TEST(svg_all_builtin_glyphs_fit_viewport)
{
    for (const auto &path : shell::layout::all_glyphs()) {
        const auto segs = shell::svg::parse(path);
        CHECK(!segs.empty());
        for (const auto &seg : segs) {
            if (seg.type == shell::svg::Segment::Close)
                continue;
            const bool is_curve = seg.type == shell::svg::Segment::Curve;
            const auto &end = is_curve ? seg.c : seg.a;
            CHECK(end.x >= 0.0 && end.x <= 24.0 && end.y >= 0.0 && end.y <= 24.0);
            if (is_curve) {
                for (const auto *pt : {&seg.a, &seg.b})
                    CHECK(pt->x >= -0.5 && pt->x <= 24.5 && pt->y >= -0.5 && pt->y <= 24.5);
            }
        }
    }
    CHECK(!shell::layout::icon_path("org.gnome.Calls.desktop").empty());
    CHECK(shell::layout::icon_path("unknown.desktop").empty());
}

SHELL_TEST(windows_active_and_most_recent)
{
    WindowList list;
    list.add(1);
    list.add(2);
    list.update(1, "org.gnome.Calls", "Calls", true, false);
    list.update(2, "org.gnome.Epiphany", "Web", true, false);
    list.update(1, "org.gnome.Calls", "Calls", false, false);
    CHECK_EQ(list.active_id(), std::optional<std::uint32_t>(2));
    CHECK_EQ(list.most_recent_id(), std::optional<std::uint32_t>(2));
    CHECK_EQ(list.visible_ids(), (std::vector<std::uint32_t>{1, 2}));

    list.update(2, "org.gnome.Epiphany", "Web", true, true);
    CHECK(!list.active_id().has_value());
    CHECK_EQ(list.most_recent_id(), std::optional<std::uint32_t>(2));
    CHECK_EQ(list.visible_ids(), (std::vector<std::uint32_t>{1}));
}

SHELL_TEST(windows_neighbor_navigation)
{
    WindowList list;
    for (const std::uint32_t id : {10u, 20u, 30u})
        list.update(id, "a", "", false, false);
    list.update(20, "a", "", true, false);
    CHECK_EQ(list.neighbor_id(1), std::optional<std::uint32_t>(30));
    CHECK_EQ(list.neighbor_id(-1), std::optional<std::uint32_t>(10));

    list.update(20, "a", "", false, false);
    list.update(30, "a", "", true, false);
    CHECK(!list.neighbor_id(1).has_value());

    list.update(30, "a", "", false, true);
    CHECK_EQ(list.neighbor_id(-1), std::optional<std::uint32_t>(30));

    list.remove(30);
    CHECK_EQ(list.most_recent_id(), std::optional<std::uint32_t>(20));
    WindowList empty;
    CHECK(!empty.neighbor_id(1).has_value() && !empty.most_recent_id().has_value());
}

SHELL_TEST(windows_desktop_id_and_wm_class_matching)
{
    WindowList list;
    list.update(1, "org.gnome.Calls", "", false, false);
    list.update(2, "org.gnome.Calls", "", true, false);
    list.update(3, "firefox-esr", "", false, false);
    list.update(7, "org.gnome.Clocks.desktop", "Clocks", false, false);
    CHECK_EQ(list.find_by_desktop("org.gnome.Calls.desktop"), std::optional<std::uint32_t>(2));
    CHECK_EQ(list.find_by_desktop("ORG.GNOME.CALLS.desktop"), std::optional<std::uint32_t>(2));
    CHECK_EQ(list.find_by_desktop("firefox.desktop", "firefox-esr"), std::optional<std::uint32_t>(3));
    CHECK_EQ(list.find_by_desktop("org.gnome.Clocks.desktop"), std::optional<std::uint32_t>(7));
    CHECK(!list.find_by_desktop("org.gnome.Maps.desktop").has_value());
}

SHELL_TEST(notifications_push_and_replace)
{
    using namespace shell::notify;
    NotificationBox box;
    const auto id1 = box.push({0, "Messages", "", "Alice", "Hello", {}, Urgency::Normal, -1, 100, false});
    const auto id2 = box.push({0, "Calls", "", "Missed call", "0555", {}, Urgency::Normal, -1, 200, false});
    CHECK(id1 > 0 && id2 > id1);
    CHECK_EQ(box.count(), std::size_t{2});
    CHECK_EQ(box.all().front().id, id2);

    const auto id1b = box.push({0, "Messages", "", "Alice", "Updated", {}, Urgency::Normal, -1, 300, false}, id1);
    CHECK_EQ(id1b, id1);
    CHECK_EQ(box.count(), std::size_t{2});
    CHECK_EQ(box.all().front().id, id1);
    CHECK_EQ(box.all().front().body, std::string("Updated"));
}

SHELL_TEST(notifications_limit_preserves_critical)
{
    using namespace shell::notify;
    NotificationBox box;
    const auto critical_id =
        box.push({0, "AFAD", "", "Earthquake Alert", "Take cover", {}, Urgency::Critical, 0, 1, true});
    for (std::size_t i = 0; i < NotificationBox::MAX_NOTIFICATIONS + 10; ++i)
        box.push({0, "App", "", "Title", "Body", {}, Urgency::Normal, -1, static_cast<std::int64_t>(i + 2), false});
    CHECK_EQ(box.count(), NotificationBox::MAX_NOTIFICATIONS);
    CHECK(box.find(critical_id).has_value());
}

SHELL_TEST(notifications_close_and_clear_persistent)
{
    using namespace shell::notify;
    NotificationBox box;
    const auto a = box.push({0, "A", "", "Normal", "", {}, Urgency::Normal, -1, 1, false});
    const auto b = box.push({0, "B", "", "Resident", "", {}, Urgency::Normal, 0, 2, true});
    const auto c = box.push({0, "C", "", "Normal 2", "", {}, Urgency::Normal, -1, 3, false});
    CHECK(box.close(a));
    CHECK(!box.close(a));
    CHECK_EQ(box.clear_all(false), std::size_t{1});
    CHECK_EQ(box.count(), std::size_t{1});
    CHECK(box.find(b).has_value() && !box.find(c).has_value());
    CHECK_EQ(box.clear_all(true), std::size_t{1});
    CHECK_EQ(box.count(), std::size_t{0});
}

SHELL_TEST(notifications_dnd_and_timeouts)
{
    using namespace shell::notify;
    NotificationBox box;
    const Notification normal{0, "Messages", "", "New", "", {}, Urgency::Normal, -1, 0, false};
    const Notification critical{0, "AFAD", "", "Emergency", "", {}, Urgency::Critical, 2000, 0, false};
    const Notification short_item{0, "System", "", "Short", "", {}, Urgency::Normal, 300, 0, false};
    const Notification long_item{0, "System", "", "Long", "", {}, Urgency::Normal, 999999, 0, false};
    CHECK(box.should_show_popup(normal));
    box.set_do_not_disturb(true);
    CHECK(!box.should_show_popup(normal));
    CHECK(box.should_show_popup(critical));
    CHECK_EQ(box.effective_timeout_ms(normal), NotificationBox::DEFAULT_TIMEOUT_MS);
    CHECK_EQ(box.effective_timeout_ms(critical), 0);
    CHECK_EQ(box.effective_timeout_ms(short_item), NotificationBox::MIN_TIMEOUT_MS);
    CHECK_EQ(box.effective_timeout_ms(long_item), NotificationBox::MAX_TIMEOUT_MS);
}

SHELL_TEST(notifications_actions_and_apps)
{
    using namespace shell::notify;
    const auto actions = parse_actions({"reply", "Reply", "read", "Mark Read", "dangling_key"});
    CHECK_EQ(actions.size(), std::size_t{2});
    CHECK_EQ(actions[0].key, std::string("reply"));
    CHECK_EQ(actions[1].label, std::string("Mark Read"));
    CHECK(parse_urgency(0) == Urgency::Low);
    CHECK(parse_urgency(2) == Urgency::Critical);
    CHECK(parse_urgency(99) == Urgency::Normal);

    NotificationBox box;
    box.push({0, "Messages", "", "1", "", {}, Urgency::Normal, -1, 1, false});
    box.push({0, "Phone", "", "2", "", {}, Urgency::Normal, -1, 2, false});
    box.push({0, "Messages", "", "3", "", {}, Urgency::Normal, -1, 3, false});
    const auto apps = box.apps();
    CHECK_EQ(apps.size(), std::size_t{2});
    CHECK_EQ(apps[0], std::string("Messages"));
    CHECK_EQ(apps[1], std::string("Phone"));
}

SHELL_TEST(recents_ordering_and_pinning)
{
    WindowList list;
    list.update(1, "org.gnome.Calls", "Calls", true, false);
    list.update(1, "org.gnome.Calls", "Calls", false, false);
    list.update(2, "org.gnome.Epiphany", "Web", true, false);
    list.update(2, "org.gnome.Epiphany", "Web", false, false);
    list.update(3, "tr.org.pardus.mobil.Merkez", "Center", true, false);

    shell::recents::RecentsModel model;
    model.set_pinned(2, true);
    CHECK(model.is_pinned(2));
    CHECK(!model.is_pinned(1));

    const auto cards = model.build_cards(list);
    CHECK_EQ(cards.size(), std::size_t{3});
    CHECK_EQ(cards[0].id, std::uint32_t{3});
    CHECK(cards[0].active && !cards[0].pinned);
    CHECK_EQ(cards[1].id, std::uint32_t{2});
    CHECK(cards[1].pinned);
    CHECK_EQ(cards[2].id, std::uint32_t{1});

    CHECK_EQ(model.closable_ids(list), (std::vector<std::uint32_t>{1, 3}));

    list.remove(2);
    model.prune_closed(list);
    CHECK(!model.is_pinned(2));
    CHECK_EQ(model.pinned_count(), std::size_t{0});
}

SHELL_TEST(recents_swipe_up_thresholds)
{
    CHECK(shell::recents::is_swipe_up_close(-100.0, -0.1));
    CHECK(shell::recents::is_swipe_up_close(-50.0, -0.8));
    CHECK(!shell::recents::is_swipe_up_close(-30.0, -0.9));
    CHECK(!shell::recents::is_swipe_up_close(-60.0, -0.2));
    CHECK(!shell::recents::is_swipe_up_close(40.0, 0.5));
}

SHELL_TEST(lock_state_backoff_and_persistence)
{
    using namespace shell::lock;
    CHECK_EQ(penalty_seconds_for_failures(0), 0);
    CHECK_EQ(penalty_seconds_for_failures(2), 0);
    CHECK_EQ(penalty_seconds_for_failures(3), 5);
    CHECK_EQ(penalty_seconds_for_failures(4), 10);
    CHECK_EQ(penalty_seconds_for_failures(5), 20);
    CHECK_EQ(penalty_seconds_for_failures(20), MAX_PENALTY_SEC);

    LockPenaltyState state;
    state = record_failed_attempt(state, 1000);
    state = record_failed_attempt(state, 1001);
    CHECK_EQ(remaining_penalty_seconds(state, 1001), 0);
    state = record_failed_attempt(state, 1002);
    CHECK_EQ(state.failures, 3);
    CHECK_EQ(remaining_penalty_seconds(state, 1002), 5);
    CHECK_EQ(remaining_penalty_seconds(state, 1005), 2);
    CHECK_EQ(remaining_penalty_seconds(state, 1010), 0);
    CHECK_EQ(remaining_penalty_seconds(state, 100), MAX_PENALTY_SEC);

    const std::string path = (std::filesystem::temp_directory_path() / "pardusm-lock-test" / "penalty.txt").string();
    CHECK(write_to_file(path, state));
    const auto loaded = read_from_file(path);
    CHECK_EQ(loaded.failures, 3);
    CHECK_EQ(loaded.until_epoch_sec, std::int64_t{1007});
    clear_file(path);
    CHECK_EQ(read_from_file(path).failures, 0);
}

SHELL_TEST(lock_state_corrupt_and_legacy_input)
{
    const auto bad = shell::lock::decode("failures=-5\nuntil=9999999999999999999999999\n");
    CHECK_EQ(bad.failures, 0);
    CHECK_EQ(bad.until_epoch_sec, std::int64_t{0});
    const auto legacy = shell::lock::decode("garbage=yes\nhata=7\r\nbitis=5000\r\n");
    CHECK_EQ(legacy.failures, 7);
    CHECK_EQ(legacy.until_epoch_sec, std::int64_t{5000});
}

SHELL_TEST(emergency_info_codec_and_dial_whitelist)
{
    using namespace shell::emergency;
    CHECK(is_emergency_number("112"));
    CHECK(is_emergency_number(" 112 "));
    CHECK(is_emergency_number("911"));
    CHECK(!is_emergency_number("05551234567"));
    CHECK(!is_emergency_number("112;rm"));
    CHECK(!is_emergency_number(""));

    EmergencyInfo info;
    CHECK(info.is_empty());
    info.full_name = "Ayşe Yılmaz";
    info.blood_type = "A Rh+";
    info.allergies = "Penicillin";
    info.contacts.emplace_back("Mother", "+90 555 000 0000");
    CHECK(!info.is_empty());

    const auto decoded = decode(encode(info));
    CHECK_EQ(decoded.full_name, std::string("Ayşe Yılmaz"));
    CHECK_EQ(decoded.blood_type, std::string("A Rh+"));
    CHECK_EQ(decoded.allergies, std::string("Penicillin"));
    CHECK_EQ(decoded.contacts.size(), std::size_t{1});
    CHECK_EQ(decoded.contacts[0].first, std::string("Mother"));

    const auto legacy = decode("ad=Ali\nkan_grubu=0 Rh-\nkisi=Veli|12345\n");
    CHECK_EQ(legacy.full_name, std::string("Ali"));
    CHECK_EQ(legacy.blood_type, std::string("0 Rh-"));
    CHECK_EQ(legacy.contacts.size(), std::size_t{1});
}

SHELL_TEST(brightness_perceptual_curve_and_wpctl_parser)
{
    using namespace shell::brightness;
    CHECK(percent_to_raw(5, 1000) >= 1);
    CHECK_EQ(percent_to_raw(100, 1000), 1000);
    CHECK(percent_to_raw(50, 1000) < 300);  // Gamma 2.2 gives perceptual midpoint below linear 500
    CHECK_EQ(raw_to_percent(1000, 1000), 100);
    CHECK_EQ(raw_to_percent(0, 1000), MIN_PERCENT);
    const int rt = raw_to_percent(percent_to_raw(42, 4095), 4095);
    CHECK(rt >= 41 && rt <= 43);

    const auto v1 = parse_wpctl_volume("Volume: 0.72\n");
    CHECK(v1.has_value() && v1->percent == 72 && !v1->muted);
    const auto v2 = parse_wpctl_volume("Volume: 0.45 [MUTED]\n");
    CHECK(v2.has_value() && v2->percent == 45 && v2->muted);
    CHECK(!parse_wpctl_volume("Volume: -1.0").has_value());
    CHECK(!parse_wpctl_volume("no volume here").has_value());
}

SHELL_TEST(idle_manager_transitions_and_inhibitors)
{
    using namespace shell::idle;
    IdleManager mgr({10, 30, true}, 0);
    CHECK(mgr.state() == IdleState::Active);
    CHECK(mgr.tick(9000).is_noop());

    const auto dim = mgr.tick(10000);
    CHECK(dim.dim_screen && !dim.lock_screen);
    CHECK(mgr.state() == IdleState::Dimmed);

    const auto wake = mgr.record_activity(12000);
    CHECK(wake.restore_brightness);
    CHECK(mgr.state() == IdleState::Active);

    mgr.acquire_inhibitor(15000);
    CHECK(mgr.tick(999999).is_noop());
    mgr.release_inhibitor(20000);
    CHECK(mgr.tick(25000).is_noop());

    const auto locked = mgr.tick(55000);
    CHECK(locked.lock_screen && locked.blank_screen);
    CHECK(mgr.state() == IdleState::Locked);
}

SHELL_TEST(bluetooth_kind_address_and_names)
{
    using namespace shell::bt;
    CHECK(kind_from_icon("audio-headset") == DeviceKind::Audio);
    CHECK(kind_from_icon("audio-card") == DeviceKind::Audio);
    CHECK(kind_from_icon("phone") == DeviceKind::Phone);
    CHECK(kind_from_icon("input-keyboard") == DeviceKind::Input);
    CHECK(kind_from_icon("computer") == DeviceKind::Computer);
    CHECK(kind_from_icon("") == DeviceKind::Other);

    CHECK(is_valid_address("AA:BB:cc:00:11:9F"));
    CHECK(!is_valid_address("AA:BB:CC:00:11"));
    CHECK(!is_valid_address("AA-BB-CC-00-11-22"));
    CHECK(!is_valid_address("GG:BB:CC:00:11:22"));

    Device d;
    d.address = "AA:BB:CC:00:11:22";
    d.name = "  Kulaklık  ";
    CHECK_EQ(display_name(d), std::string("Kulaklık"));
    d.name = "AA-BB-CC-00-11-22";
    CHECK_EQ(display_name(d), d.address);
    CHECK(!should_list(d));
    d.paired = true;
    CHECK(should_list(d));
    d.paired = false;
    d.name = "";
    CHECK_EQ(display_name(d), d.address);
    CHECK(!should_list(d));
}

SHELL_TEST(bluetooth_device_list_ordering)
{
    using namespace shell::bt;
    DeviceList list;
    const Device beacon{"/org/bluez/hci0/dev_01", "00:00:00:00:00:01", "", "", false, false, false, -40, -1};
    const Device far{"/org/bluez/hci0/dev_02", "00:00:00:00:00:02", "Hoparlör", "audio-card", false, false, false, -90, -1};
    const Device near{"/org/bluez/hci0/dev_03", "00:00:00:00:00:03", "Zil", "audio-card", false, false, false, -50, -1};
    const Device car{"/org/bluez/hci0/dev_04", "00:00:00:00:00:04", "Araba", "", true, false, true, 0, -1};
    Device live{"/org/bluez/hci0/dev_05", "00:00:00:00:00:05", "Kulaklık", "audio-headset", true, true, true, 0, 80};
    CHECK(list.upsert(beacon));
    CHECK(list.upsert(far));
    CHECK(list.upsert(near));
    CHECK(list.upsert(car));
    CHECK(list.upsert(live));
    CHECK_EQ(list.size(), std::size_t(5));

    const auto avail = list.available();
    CHECK_EQ(avail.size(), std::size_t(2));
    if (avail.size() == 2) {
        CHECK_EQ(avail[0].name, std::string("Zil"));
        CHECK_EQ(avail[1].name, std::string("Hoparlör"));
    }

    const auto known = list.paired();
    CHECK_EQ(known.size(), std::size_t(2));
    if (!known.empty())
        CHECK_EQ(known[0].name, std::string("Kulaklık"));
    CHECK(list.any_connected());

    live.connected = false;
    CHECK(!list.upsert(live));
    CHECK(!list.any_connected());
    const auto after = list.paired();
    CHECK_EQ(after.front().name, std::string("Araba"));

    CHECK(list.remove(live.path));
    CHECK(!list.remove(live.path));
    CHECK(list.find(live.path) == nullptr);
    CHECK(list.find(far.path) != nullptr);

    CHECK(is_low_battery(Device{"", "", "", "", true, true, true, 0, 15}));
    CHECK(!is_low_battery(Device{"", "", "", "", true, true, true, 0, 80}));
    CHECK(!is_low_battery(Device{"", "", "", "", true, true, true, 0, -1}));
    CHECK(is_valid_pin_input("0000"));
    CHECK(!is_valid_pin_input("   "));
    CHECK(!is_valid_pin_input("12345678901234567"));
    std::uint32_t pk = 0;
    CHECK(parse_passkey_input("482910", pk) && pk == 482910U);
    CHECK(!parse_passkey_input("12ab", pk));
    CHECK(!parse_passkey_input("1234567", pk));
}

SHELL_TEST(wifi_nmcli_enterprise_wpa3_and_hotspot_qr)
{
    using namespace shell::wifi;
    CHECK(security_from_nm_flags("WPA3 SAE") == WifiSecurity::Wpa3Sae);
    CHECK(security_from_nm_flags("WPA2 802.1X") == WifiSecurity::EnterprisePeap);
    CHECK(security_from_nm_flags("--") == WifiSecurity::Open);

    const std::string scan =
        " :Kafe:11\\:22\\:33\\:44\\:55\\:66:40:2412 MHz:--\n"
        "*:eduroam:AA\\:BB\\:CC\\:DD\\:EE\\:FF:88:5180 MHz:WPA2 802.1X\n"
        " :eduroam:AA\\:BB\\:CC\\:DD\\:EE\\:00:52:2437 MHz:WPA2 802.1X\n";
    const auto nets = parse_nmcli_scan(scan);
    CHECK_EQ(nets.size(), std::size_t(2));
    if (nets.size() == 2) {
        CHECK_EQ(nets[0].ssid, std::string("eduroam"));
        CHECK(nets[0].active);
        CHECK_EQ(nets[0].frequency_mhz, 5180);
        CHECK_EQ(nets[1].ssid, std::string("Kafe"));
        CHECK(nets[1].security == WifiSecurity::Open);
    }

    WifiConnectSpec peap;
    peap.ssid = "eduroam";
    peap.security = WifiSecurity::EnterprisePeap;
    peap.hidden = true;
    peap.identity = "ogrenci@uni.edu.tr";
    peap.psk = "sifre";
    const auto args = build_nmcli_connect_args(peap, "pardus-eduroam");
    CHECK(std::find(args.begin(), args.end(), std::string("peap")) != args.end());
    CHECK(std::find(args.begin(), args.end(), std::string("mschapv2")) != args.end());
    CHECK(std::find(args.begin(), args.end(), std::string("wifi.hidden")) != args.end());

    const std::string qr_text = build_hotspot_qr_payload("Pardus;Net", "pass:1234", true);
    CHECK_EQ(qr_text, std::string("WIFI:T:SAE;S:Pardus\\;Net;P:pass\\:1234;;"));
    const QrMatrix qr = encode_qr_code(qr_text);
    CHECK(qr.size == 29 || qr.size == 33);
    CHECK(qr.at(0, 0));   // top-left finder outer corner
    CHECK(!qr.at(1, 1));  // finder separator ring
    CHECK(qr.at(3, 3));   // finder center square
}

SHELL_TEST(qr_payload_classification)
{
    using namespace shell::qr;
    const ParsedQr w = parse_qr_payload("WIFI:T:SAE;S:Lab\\:5G;P:secret\\;key;H:true;;");
    CHECK(w.kind == QrKind::Wifi);
    CHECK_EQ(w.wifi.ssid, std::string("Lab:5G"));
    CHECK_EQ(w.wifi.psk, std::string("secret;key"));
    CHECK(w.wifi.hidden);
    CHECK(w.wifi.security == shell::wifi::WifiSecurity::Wpa3Sae);

    const ParsedQr ed = parse_qr_payload("https://giris.turkiye.gov.tr/Giris/qr?id=99");
    CHECK(ed.kind == QrKind::EDevlet);
    CHECK(ed.open_safe);

    const ParsedQr totp = parse_qr_payload("otpauth://totp/Pardus:ali?secret=SECRET123");
    CHECK(totp.kind == QrKind::Totp);
    CHECK_EQ(totp.title, std::string("Pardus:ali"));
    CHECK(!totp.open_safe);

    // Numeric PIN mode is default when no alphanumeric config flag is set.
    CHECK(!shell::lock::is_alpha_password_enabled());
}

}  // namespace

int main()
{
    int failed_tests = 0;
    for (const auto &tc : registry()) {
        const int before = failures;
        tc.fn();
        const bool passed = (failures == before);
        failed_tests += passed ? 0 : 1;
        std::printf("  [%s] %s\n", passed ? "PASS" : "FAIL", tc.name);
    }
    std::printf("RESULT: %zu passed, %d failed\n", registry().size() - failed_tests, failed_tests);
    return failed_tests == 0 ? 0 : 1;
}
