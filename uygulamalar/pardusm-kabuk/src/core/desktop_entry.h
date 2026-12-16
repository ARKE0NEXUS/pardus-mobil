// XDG Desktop Entry specification parser and application scanner (Qt-free C++17).
// https://specifications.freedesktop.org/desktop-entry-spec/latest/
#pragma once

#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace shell::desktop {

struct AppEntry {
    std::string id;            // Desktop file ID, e.g. "org.gnome.Calls.desktop"
    std::string file_path;     // Full path on disk
    std::string name;          // Localized Name
    std::string generic_name;  // Localized GenericName
    std::string comment;       // Localized Comment
    std::string icon;          // Icon name or absolute path
    std::string exec;          // Exec command line (general escapes decoded)
    std::string working_dir;   // Path key
    std::string wm_class;      // StartupWMClass when app_id differs from desktop ID
    std::vector<std::string> keywords;
    bool terminal = false;

    std::vector<std::string> search_fields() const;
};

struct Environment {
    std::vector<std::string> languages;    // Priority order, e.g. {"tr_TR", "tr"}
    std::vector<std::string> desktops;     // XDG_CURRENT_DESKTOP, e.g. {"X-PardusM", "GNOME"}
    std::function<bool(const std::string &)> is_executable;  // TryExec check
};

// Reads languages, desktops, and PATH executable check from process environment.
Environment from_environment();

// Returns $XDG_DATA_HOME/applications followed by $XDG_DATA_DIRS/*/applications.
std::vector<std::string> application_dirs();

// Parses `[Desktop Entry]`. Returns nullopt if hidden, non-Application, excluded, or invalid.
std::optional<AppEntry> parse(const std::string &content, const std::string &id,
                              const std::string &file_path, const Environment &env);

// Scans application directories in priority order; higher-priority entries shadow lower ones.
std::vector<AppEntry> scan(const std::vector<std::string> &dirs, const Environment &env);

// Splits Exec into argv tokens, handling quotes and %i/%c/%k/%% field codes (drops %f/%F/%u/%U).
// Returns empty vector on unterminated quotes.
std::vector<std::string> build_command(const AppEntry &app);

}  // namespace shell::desktop
