// Wayland wlr-foreign-toplevel-management-v1 client tracking open application windows.
// Uses a dedicated wl_display socket integrated via QSocketNotifier without touching Qt internals.
#pragma once

#include "core/window_list.h"

#include <QObject>

#include <cstdint>
#include <map>
#include <string>

class QSocketNotifier;
struct wl_display;
struct wl_registry;
struct wl_seat;
struct zwlr_foreign_toplevel_manager_v1;
struct zwlr_foreign_toplevel_handle_v1;

class ToplevelTracker : public QObject
{
    Q_OBJECT

public:
    explicit ToplevelTracker(QObject *parent = nullptr);
    ~ToplevelTracker() override;

    bool is_ready() const { return manager_ != nullptr; }
    bool has_seat() const { return seat_ != nullptr; }
    const shell::core::WindowList &windows() const { return windows_; }

    // Minimizes all visible windows (returns number minimized).
    int minimize_all();
    // Unminimizes (if needed) and activates `window_id`.
    void activate_window(std::uint32_t window_id);
    // Requests window close for `window_id`.
    void close_window(std::uint32_t window_id);

Q_SIGNALS:
    void changed();

private:
    struct HandleEntry {
        zwlr_foreign_toplevel_handle_v1 *handle = nullptr;
        std::uint32_t id = 0;
        std::string app_id;
        std::string title;
        bool active = false;
        bool minimized = false;
    };

    void read_events();
    void flush_display();
    void handle_disconnect();
    HandleEntry *find_entry(std::uint32_t id);

public:
    // Wayland C callbacks
    static void on_registry_global(void *data, wl_registry *, uint32_t name, const char *interface, uint32_t version);
    static void on_registry_remove(void *, wl_registry *, uint32_t);
    static void on_toplevel_added(void *data, zwlr_foreign_toplevel_manager_v1 *, zwlr_foreign_toplevel_handle_v1 *h);
    static void on_manager_finished(void *data, zwlr_foreign_toplevel_manager_v1 *);
    static void on_title(void *data, zwlr_foreign_toplevel_handle_v1 *, const char *title);
    static void on_app_id(void *data, zwlr_foreign_toplevel_handle_v1 *, const char *app_id);
    static void on_state(void *data, zwlr_foreign_toplevel_handle_v1 *, struct wl_array *state);
    static void on_done(void *data, zwlr_foreign_toplevel_handle_v1 *h);
    static void on_closed(void *data, zwlr_foreign_toplevel_handle_v1 *h);

private:
    wl_display *display_ = nullptr;
    wl_registry *registry_ = nullptr;
    wl_seat *seat_ = nullptr;
    zwlr_foreign_toplevel_manager_v1 *manager_ = nullptr;
    QSocketNotifier *notifier_ = nullptr;
    std::map<zwlr_foreign_toplevel_handle_v1 *, HandleEntry> handles_;
    std::uint32_t next_id_ = 1;
    shell::core::WindowList windows_;
};
