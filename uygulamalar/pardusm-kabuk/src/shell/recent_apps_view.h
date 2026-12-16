// Recent applications switcher screen (K3.01, DR5.6, --recents).
// Shows open windows as swipeable cards with pinning and Close-all actions.
#pragma once

#include "core/recent_apps_model.h"

#include <QElapsedTimer>
#include <QPointF>
#include <QWidget>

#include <cstdint>

class QHBoxLayout;
class QKeyEvent;
class QLabel;
class QMouseEvent;
class QPushButton;
class QScrollArea;
class ToplevelTracker;

class RecentCard : public QWidget
{
    Q_OBJECT

public:
    explicit RecentCard(const shell::recents::RecentCard &card, QWidget *parent = nullptr);
    std::uint32_t window_id() const { return card_.id; }

Q_SIGNALS:
    void activated(std::uint32_t id);
    void close_requested(std::uint32_t id);
    void pin_toggled(std::uint32_t id);

protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *ev) override;
    void mouseMoveEvent(QMouseEvent *ev) override;
    void mouseReleaseEvent(QMouseEvent *ev) override;

private:
    shell::recents::RecentCard card_;
    bool dragging_ = false;
    QPointF drag_origin_;
    double drag_dy_ = 0.0;
    QElapsedTimer drag_timer_;
};

// Layer surface + session D-Bus adapter (tr.org.pardus.mobil.Son)
class RecentAppsView : public QWidget
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "tr.org.pardus.mobil.Son")

public:
    explicit RecentAppsView(ToplevelTracker *tracker, bool register_dbus = true, QWidget *parent = nullptr);

    void set_layer_shell(bool enabled);
    bool is_layer_shell() const { return layer_shell_; }
    bool is_dbus_ready() const { return dbus_ready_; }
    void refresh_from_list(const shell::core::WindowList &windows);
    void close_unpinned(const shell::core::WindowList &windows);
    shell::recents::RecentsModel &model() { return model_; }
    const shell::recents::RecentsModel &model() const { return model_; }
    int card_count() const { return card_count_; }

public Q_SLOTS:
    Q_SCRIPTABLE void Ac();
    Q_SCRIPTABLE void Kapat();
    Q_SCRIPTABLE void Degistir();
    Q_SCRIPTABLE int AcikSayisi() const;

protected:
    void paintEvent(QPaintEvent *) override;
    void keyPressEvent(QKeyEvent *ev) override;

private:
    void activate_card(std::uint32_t id);
    void close_card(std::uint32_t id);
    void toggle_card_pin(std::uint32_t id);
    void return_home();
    void sync_from_tracker();

    ToplevelTracker *tracker_ = nullptr;
    shell::recents::RecentsModel model_;
    QLabel *title_label_ = nullptr;
    QPushButton *close_all_btn_ = nullptr;
    QScrollArea *scroll_area_ = nullptr;
    QWidget *strip_widget_ = nullptr;
    QHBoxLayout *strip_layout_ = nullptr;
    int card_count_ = 0;
    bool layer_shell_ = false;
    bool dbus_ready_ = false;
};
