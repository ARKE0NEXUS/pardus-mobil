// Bottom gesture navigation bar (--nav): fast flick up -> home, hold -> recents,
// horizontal swipe -> switch open windows via wlr-foreign-toplevel.
#pragma once

#include "core/gesture.h"
#include "core/spring.h"

#include <QElapsedTimer>
#include <QTimer>
#include <QWidget>

#include <optional>

class ToplevelTracker;

class NavBar : public QWidget
{
    Q_OBJECT

public:
    static constexpr int HEIGHT = 22;  // Logical px

    explicit NavBar(ToplevelTracker *tracker, QWidget *parent = nullptr);
    void set_layer_shell(bool enabled) { layer_shell_ = enabled; }

protected:
    bool event(QEvent *ev) override;
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *ev) override;
    void mouseMoveEvent(QMouseEvent *ev) override;
    void mouseReleaseEvent(QMouseEvent *ev) override;
    void leaveEvent(QEvent *ev) override;
    void showEvent(QShowEvent *ev) override;

private:
    void begin_gesture(const QPointF &pt, double t_ms);
    void update_gesture(const QPointF &pt, double t_ms);
    void finish_gesture(const QPointF &pt, double t_ms);
    void reset_pill();
    void go_home();
    void follow_finger(const QPointF &delta);
    void evaluate_release();
    void step_pill();
    void log_ready_status();

    ToplevelTracker *tracker_ = nullptr;
    std::optional<shell::gesture::Tracker> tracker_trail_;
    shell::core::Spring spring_;
    shell::core::SpringValue pill_x_, pill_y_, pill_stretch_;
    QTimer pill_timer_;
    QElapsedTimer pill_clock_;
    QElapsedTimer gesture_clock_;
    int active_touch_id_ = -1;
    bool layer_shell_ = false;
    bool first_show_ = true;
};
