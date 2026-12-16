#include "core/desktop_entry.h"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <sys/stat.h>
#include <system_error>
#include <unistd.h>

namespace fs = std::filesystem;

namespace shell::desktop {

namespace {

std::string get_env(const char *name)
{
    const char *val = std::getenv(name);
    return val ? val : "";
}

std::vector<std::string> split_nonempty(const std::string &s, char sep)
{
    std::vector<std::string> out;
    std::string part;
    std::istringstream stream(s);
    while (std::getline(stream, part, sep)) {
        if (!part.empty())
            out.push_back(part);
    }
    return out;
}

std::string trim_spaces(const std::string &s)
{
    const auto begin = s.find_first_not_of(" \t");
    if (begin == std::string::npos)
        return {};
    return s.substr(begin, s.find_last_not_of(" \t") - begin + 1);
}

// Decodes general desktop entry escapes (\s \n \t \r \\); for string lists, preserves \;
std::string unescape(const std::string &s, bool is_list = false)
{
    std::string out;
    for (std::size_t i = 0; i < s.size(); ++i) {
        if (s[i] != '\\' || i + 1 == s.size()) {
            out.push_back(s[i]);
            continue;
        }
        const char next = s[++i];
        switch (next) {
        case 's': out.push_back(' '); break;
        case 'n': out.push_back('\n'); break;
        case 't': out.push_back('\t'); break;
        case 'r': out.push_back('\r'); break;
        case '\\': out.push_back('\\'); break;
        case ';':
            if (is_list) {
                out.push_back('\x1f');
                break;
            }
            [[fallthrough]];
        default:
            out.push_back('\\');
            out.push_back(next);
        }
    }
    return out;
}

std::vector<std::string> parse_list(const std::string &raw)
{
    std::vector<std::string> out = split_nonempty(unescape(raw, true), ';');
    for (auto &item : out)
        std::replace(item.begin(), item.end(), '\x1f', ';');
    return out;
}

bool is_true(const std::string &s)
{
    return s == "true";
}

bool is_exec_file(const std::string &path)
{
    struct stat st{};
    return ::stat(path.c_str(), &st) == 0 && S_ISREG(st.st_mode) && ::access(path.c_str(), X_OK) == 0;
}

bool find_executable(const std::string &cmd)
{
    if (cmd.empty())
        return false;
    if (cmd.find('/') != std::string::npos)
        return is_exec_file(cmd);
    std::string candidate;
    for (const auto &dir : split_nonempty(get_env("PATH"), ':')) {
        candidate.assign(dir).append(1, '/').append(cmd);
        if (is_exec_file(candidate))
            return true;
    }
    return false;
}

}  // namespace

std::vector<std::string> AppEntry::search_fields() const
{
    std::vector<std::string> out = {name, generic_name, comment};
    out.insert(out.end(), keywords.begin(), keywords.end());
    out.push_back(exec);
    out.push_back(id);
    return out;
}

Environment from_environment()
{
    Environment env;
    std::string lang = get_env("LC_ALL");
    if (lang.empty())
        lang = get_env("LC_MESSAGES");
    if (lang.empty())
        lang = get_env("LANG");
    lang = lang.substr(0, lang.find_first_of(".@"));
    if (!lang.empty() && lang != "C" && lang != "POSIX") {
        env.languages.push_back(lang);
        const auto sep = lang.find('_');
        if (sep != std::string::npos)
            env.languages.push_back(lang.substr(0, sep));
    }
    env.desktops = split_nonempty(get_env("XDG_CURRENT_DESKTOP"), ':');
    env.is_executable = find_executable;
    return env;
}

std::vector<std::string> application_dirs()
{
    std::vector<std::string> dirs;
    std::string home_data = get_env("XDG_DATA_HOME");
    if (home_data.empty() && !get_env("HOME").empty())
        home_data = get_env("HOME") + "/.local/share";
    if (!home_data.empty())
        dirs.push_back(home_data + "/applications");
    std::string data_dirs = get_env("XDG_DATA_DIRS");
    if (data_dirs.empty())
        data_dirs = "/usr/local/share:/usr/share";
    for (const auto &dir : split_nonempty(data_dirs, ':'))
        dirs.push_back(dir + "/applications");
    return dirs;
}

std::optional<AppEntry> parse(const std::string &content, const std::string &id,
                              const std::string &file_path, const Environment &env)
{
    std::map<std::string, std::string> kv;
    bool in_main_group = false;
    std::istringstream stream(content);
    std::string line;
    while (std::getline(stream, line)) {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        const std::string trimmed = trim_spaces(line);
        if (trimmed.empty() || trimmed[0] == '#')
            continue;
        if (trimmed[0] == '[') {
            in_main_group = (trimmed == "[Desktop Entry]");
            continue;
        }
        const auto eq = trimmed.find('=');
        if (!in_main_group || eq == std::string::npos)
            continue;
        kv.emplace(trim_spaces(trimmed.substr(0, eq)), trim_spaces(trimmed.substr(eq + 1)));
    }

    auto value = [&](const std::string &key) {
        const auto it = kv.find(key);
        return it == kv.end() ? std::string() : it->second;
    };
    auto localized = [&](const std::string &key) {
        std::string full_key;
        for (const auto &lang : env.languages) {
            full_key.assign(key).append(1, '[').append(lang).append(1, ']');
            const auto it = kv.find(full_key);
            if (it != kv.end())
                return it->second;
        }
        return value(key);
    };

    if (value("Type") != "Application" || is_true(value("Hidden")) || is_true(value("NoDisplay")))
        return std::nullopt;

    auto intersects_desktop = [&](const std::string &list_val) {
        const auto items = parse_list(list_val);
        return std::any_of(env.desktops.begin(), env.desktops.end(), [&](const std::string &desk) {
            return std::find(items.begin(), items.end(), desk) != items.end();
        });
    };
    if (!value("OnlyShowIn").empty() && !intersects_desktop(value("OnlyShowIn")))
        return std::nullopt;
    if (intersects_desktop(value("NotShowIn")))
        return std::nullopt;

    const std::string try_exec = unescape(value("TryExec"));
    if (!try_exec.empty() && (!env.is_executable || !env.is_executable(try_exec)))
        return std::nullopt;

    AppEntry app;
    app.id = id;
    app.file_path = file_path;
    app.name = unescape(localized("Name"));
    app.generic_name = unescape(localized("GenericName"));
    app.comment = unescape(localized("Comment"));
    app.icon = unescape(localized("Icon"));
    app.exec = unescape(value("Exec"));
    app.working_dir = unescape(value("Path"));
    app.wm_class = unescape(value("StartupWMClass"));
    app.keywords = parse_list(localized("Keywords"));
    app.terminal = is_true(value("Terminal"));
    if (app.name.empty() || app.exec.empty())
        return std::nullopt;
    return app;
}

std::vector<AppEntry> scan(const std::vector<std::string> &dirs, const Environment &env)
{
    std::vector<AppEntry> out;
    std::set<std::string> seen;
    for (const auto &dir : dirs) {
        std::error_code ec;
        if (!fs::is_directory(dir, ec))
            continue;
        std::vector<fs::path> files;
        for (fs::recursive_directory_iterator it(dir, fs::directory_options::skip_permission_denied, ec), end;
             !ec && it != end; it.increment(ec)) {
            std::error_code file_ec;
            if (it->path().extension() == ".desktop" && it->is_regular_file(file_ec) && !file_ec)
                files.push_back(it->path());
        }
        std::sort(files.begin(), files.end());
        for (const auto &path : files) {
            std::error_code size_ec;
            const auto size = fs::file_size(path, size_ec);
            if (size_ec || size > 262144)
                continue;
            std::string desktop_id = fs::relative(path, dir, size_ec).generic_string();
            if (size_ec || desktop_id.empty())
                continue;
            std::replace(desktop_id.begin(), desktop_id.end(), '/', '-');
            if (!seen.insert(desktop_id).second)
                continue;
            std::ifstream stream(path, std::ios::binary);
            std::stringstream buf;
            buf << stream.rdbuf();
            if (auto app = parse(buf.str(), desktop_id, path.string(), env))
                out.push_back(std::move(*app));
        }
    }
    return out;
}

std::vector<std::string> build_command(const AppEntry &app)
{
    std::vector<std::pair<std::string, bool>> raw_args;
    std::string current;
    bool has_token = false;
    bool in_quotes = false;
    bool was_quoted = false;

    for (std::size_t i = 0; i < app.exec.size(); ++i) {
        const char ch = app.exec[i];
        if (in_quotes) {
            if (ch == '"') {
                in_quotes = false;
            } else if (ch == '\\' && i + 1 < app.exec.size()
                       && std::string("\"`$\\").find(app.exec[i + 1]) != std::string::npos) {
                current.push_back(app.exec[++i]);
            } else {
                current.push_back(ch);
            }
        } else if (ch == '"') {
            in_quotes = was_quoted = has_token = true;
        } else if (ch == ' ' || ch == '\t') {
            if (has_token)
                raw_args.emplace_back(current, was_quoted);
            current.clear();
            has_token = was_quoted = false;
        } else {
            current.push_back(ch);
            has_token = true;
        }
    }
    if (in_quotes)
        return {};
    if (has_token)
        raw_args.emplace_back(current, was_quoted);

    std::vector<std::string> argv;
    for (const auto &[arg, quoted] : raw_args) {
        if (quoted) {
            argv.push_back(arg);
            continue;
        }
        if (arg == "%i") {
            if (!app.icon.empty()) {
                argv.emplace_back("--icon");
                argv.push_back(app.icon);
            }
            continue;
        }
        if (arg == "%f" || arg == "%F" || arg == "%u" || arg == "%U")
            continue;
        std::string expanded;
        for (std::size_t i = 0; i < arg.size(); ++i) {
            if (arg[i] != '%' || i + 1 == arg.size()) {
                expanded.push_back(arg[i]);
                continue;
            }
            switch (arg[++i]) {
            case '%': expanded.push_back('%'); break;
            case 'c': expanded += app.name; break;
            case 'k': expanded += app.file_path; break;
            default: break;
            }
        }
        if (!expanded.empty())
            argv.push_back(expanded);
    }
    return argv;
}

}  // namespace shell::desktop
