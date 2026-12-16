#include "platform/toplevel_tracker.h"

#include "common/log.h"

#include "wlr-foreign-toplevel-management-unstable-v1-client-protocol.h"

#include <QSocketNotifier>

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <wayland-client.h>

namespace {

void on_output_noop(void *, zwlr_foreign_toplevel_handle_v1 *, wl_output *) {}
void on_parent_noop(void *, zwlr_foreign_toplevel_handle_v1 *, zwlr_foreign_toplevel_handle_v1 *) {}

}  // namespace

static const wl_registry_listener REGISTRY_LISTENER = {
    &ToplevelTracker::on_registry_global,
    &ToplevelTracker::on_registry_remove,
};

static const zwlr_foreign_toplevel_manager_v1_listener MANAGER_LISTENER = {
    &ToplevelTracker::on_toplevel_added,
    &ToplevelTracker::on_manager_finished,
};

static const zwlr_foreign_toplevel_handle_v1_listener HANDLE_LISTENER = {
    &ToplevelTracker::on_title,
    &ToplevelTracker::on_app_id,
    &on_output_noop,
    &on_output_noop,
    &ToplevelTracker::on_state,
    &ToplevelTracker::on_done,
    &ToplevelTracker::on_closed,
    &on_parent_noop,
};

ToplevelTracker::ToplevelTracker(QObject *parent) : QObject(parent)
{
    display_ = wl_display_connect(nullptr);
    if (!display_) {
        shell::log_line(QStringLiteral("PARDUSM-WINDOWS warning: failed to connect to Wayland display"));
        return;
    }
    registry_ = wl_display_get_registry(display_);
    wl_registry_add_listener(registry_, &REGISTRY_LISTENER, this);
    wl_display_roundtrip(display_);
    wl_display_roundtrip(display_);
    notifier_ = new QSocketNotifier(wl_display_get_fd(display_), QSocketNotifier::Read, this);
    connect(notifier_, &QSocketNotifier::activated, this, &ToplevelTracker::read_events);
}

ToplevelTracker::~ToplevelTracker()
{
    if (!display_)
        return;
    for (auto &[handle, entry] : handles_)
        zwlr_foreign_toplevel_handle_v1_destroy(handle);
    handles_.clear();
    if (manager_) {
        zwlr_foreign_toplevel_manager_v1_stop(manager_);
        zwlr_foreign_toplevel_manager_v1_destroy(manager_);
    }
    if (seat_)
        wl_seat_destroy(seat_);
    if (registry_)
        wl_registry_destroy(registry_);
    wl_display_flush(display_);
    wl_display_disconnect(display_);
}

void ToplevelTracker::handle_disconnect()
{
    if (notifier_)
        notifier_->setEnabled(false);
    for (auto &[handle, entry] : handles_) {
        windows_.remove(entry.id);
        zwlr_foreign_toplevel_handle_v1_destroy(handle);
    }
    handles_.clear();
    manager_ = nullptr;
    Q_EMIT changed();
}

void ToplevelTracker::read_events()
{
    if (!display_)
        return;
    while (wl_display_prepare_read(display_) != 0) {
        if (wl_display_dispatch_pending(display_) == -1) {
            shell::log_line(QStringLiteral("PARDUSM-WINDOWS warning: Wayland connection lost"));
            handle_disconnect();
            return;
        }
    }
    if (wl_display_flush(display_) == -1 && errno != EAGAIN) {
        wl_display_cancel_read(display_);
        shell::log_line(QStringLiteral("PARDUSM-WINDOWS warning: Wayland write error"));
        handle_disconnect();
        return;
    }
    if (wl_display_read_events(display_) == -1 || wl_display_dispatch_pending(display_) == -1) {
        shell::log_line(QStringLiteral("PARDUSM-WINDOWS warning: Wayland connection lost"));
        handle_disconnect();
    }
}

void ToplevelTracker::flush_display()
{
    if (!display_)
        return;
    if (wl_display_flush(display_) == -1 && errno != EAGAIN)
        shell::log_line(QStringLiteral("PARDUSM-WINDOWS warning: Wayland flush failed"));
    wl_display_dispatch_pending(display_);
}

ToplevelTracker::HandleEntry *ToplevelTracker::find_entry(std::uint32_t id)
{
    for (auto &[handle, entry] : handles_) {
        if (entry.id == id)
            return &entry;
    }
    return nullptr;
}

int ToplevelTracker::minimize_all()
{
    int minimized_count = 0;
    for (auto &[handle, entry] : handles_) {
        if (!entry.minimized) {
            zwlr_foreign_toplevel_handle_v1_set_minimized(handle);
            ++minimized_count;
        }
    }
    if (minimized_count > 0)
        flush_display();
    return minimized_count;
}

void ToplevelTracker::activate_window(std::uint32_t window_id)
{
    HandleEntry *entry = find_entry(window_id);
    if (!entry)
        return;
    if (entry->minimized)
        zwlr_foreign_toplevel_handle_v1_unset_minimized(entry->handle);
    if (seat_)
        zwlr_foreign_toplevel_handle_v1_activate(entry->handle, seat_);
    flush_display();
}

void ToplevelTracker::close_window(std::uint32_t window_id)
{
    if (HandleEntry *entry = find_entry(window_id)) {
        zwlr_foreign_toplevel_handle_v1_close(entry->handle);
        flush_display();
    }
}

void ToplevelTracker::on_registry_global(void *data, wl_registry *reg, uint32_t name, const char *interface,
                                          uint32_t version)
{
    auto *self = static_cast<ToplevelTracker *>(data);
    if (std::strcmp(interface, zwlr_foreign_toplevel_manager_v1_interface.name) == 0 && !self->manager_) {
        self->manager_ = static_cast<zwlr_foreign_toplevel_manager_v1 *>(
            wl_registry_bind(reg, name, &zwlr_foreign_toplevel_manager_v1_interface, std::min(version, 3u)));
        zwlr_foreign_toplevel_manager_v1_add_listener(self->manager_, &MANAGER_LISTENER, self);
    } else if (std::strcmp(interface, wl_seat_interface.name) == 0 && !self->seat_) {
        self->seat_ = static_cast<wl_seat *>(wl_registry_bind(reg, name, &wl_seat_interface, 1));
    }
}

void ToplevelTracker::on_registry_remove(void *, wl_registry *, uint32_t) {}

void ToplevelTracker::on_toplevel_added(void *data, zwlr_foreign_toplevel_manager_v1 *, zwlr_foreign_toplevel_handle_v1 *h)
{
    auto *self = static_cast<ToplevelTracker *>(data);
    HandleEntry entry;
    entry.handle = h;
    entry.id = self->next_id_++;
    self->handles_[h] = entry;
    self->windows_.add(entry.id);
    zwlr_foreign_toplevel_handle_v1_add_listener(h, &HANDLE_LISTENER, self);
}

void ToplevelTracker::on_manager_finished(void *data, zwlr_foreign_toplevel_manager_v1 *)
{
    auto *self = static_cast<ToplevelTracker *>(data);
    zwlr_foreign_toplevel_manager_v1 *old_mgr = self->manager_;
    self->handle_disconnect();
    if (old_mgr)
        zwlr_foreign_toplevel_manager_v1_destroy(old_mgr);
}

void ToplevelTracker::on_title(void *data, zwlr_foreign_toplevel_handle_v1 *h, const char *title)
{
    auto *self = static_cast<ToplevelTracker *>(data);
    const auto it = self->handles_.find(h);
    if (it != self->handles_.end())
        it->second.title = title ? title : "";
}

void ToplevelTracker::on_app_id(void *data, zwlr_foreign_toplevel_handle_v1 *h, const char *app_id)
{
    auto *self = static_cast<ToplevelTracker *>(data);
    const auto it = self->handles_.find(h);
    if (it != self->handles_.end())
        it->second.app_id = app_id ? app_id : "";
}

void ToplevelTracker::on_state(void *data, zwlr_foreign_toplevel_handle_v1 *h, wl_array *state)
{
    auto *self = static_cast<ToplevelTracker *>(data);
    const auto it = self->handles_.find(h);
    if (it == self->handles_.end())
        return;
    HandleEntry &entry = it->second;
    entry.active = false;
    entry.minimized = false;
    const auto *vals = static_cast<const uint32_t *>(state->data);
    for (std::size_t k = 0; k < state->size / sizeof(uint32_t); ++k) {
        if (vals[k] == ZWLR_FOREIGN_TOPLEVEL_HANDLE_V1_STATE_ACTIVATED)
            entry.active = true;
        else if (vals[k] == ZWLR_FOREIGN_TOPLEVEL_HANDLE_V1_STATE_MINIMIZED)
            entry.minimized = true;
    }
}

void ToplevelTracker::on_done(void *data, zwlr_foreign_toplevel_handle_v1 *h)
{
    auto *self = static_cast<ToplevelTracker *>(data);
    const auto it = self->handles_.find(h);
    if (it == self->handles_.end())
        return;
    const HandleEntry &entry = it->second;
    self->windows_.update(entry.id, entry.app_id, entry.title, entry.active, entry.minimized);
    Q_EMIT self->changed();
}

void ToplevelTracker::on_closed(void *data, zwlr_foreign_toplevel_handle_v1 *h)
{
    auto *self = static_cast<ToplevelTracker *>(data);
    const auto it = self->handles_.find(h);
    if (it != self->handles_.end()) {
        self->windows_.remove(it->second.id);
        self->handles_.erase(it);
    }
    zwlr_foreign_toplevel_handle_v1_destroy(h);
    Q_EMIT self->changed();
}
