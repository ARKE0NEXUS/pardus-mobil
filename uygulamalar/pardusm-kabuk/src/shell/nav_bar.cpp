#include "shell/nav_bar.h"

#include "common/dbus_contract.h"
#include "common/log.h"
#include "common/painter_utils.h"
#include "common/theme.h"
#include "platform/toplevel_tracker.h"

#include <QEventPoint>
#include <QGuiApplication>
#include <QMouseEvent>
#include <QPainter>
#include <QScreen>
#include <QTouchEvent>
#include <QWindow>

#include <algorithm>
#include <cmath>

NavBar::NavBar(ToplevelTracker *tracker, QWidget *parent) : QWidget(parent), tracker_(tracker)
{
    setWindowTitle(tr("Pardus Mobile navigation"));
    setAccessibleName(tr("Navigation bar"));
    setAttribute(Qt::WA_OpaquePaintEvent);
    setAttribute(Qt::WA_AcceptTouchEvents);
    resize(390, HEIGHT);
    pill_timer_.setTimerType(Qt::PreciseTimer);
    pill_timer_.setInterval(16);
    connect(&pill_timer_, &QTimer::timeout, this, &NavBar::step_pill);
}

void NavBar::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const QScreen *scr = screen() ? screen() : QGuiApplication::primaryScreen();
    const QSizeF virt = shell::gfx::virtual_wallpaper_size(width(), scr ? QSizeF(scr->size()) : QSizeF());
    shell::gfx::paint_wallpaper_slice(painter, virt,
                                      QRectF(0.0, std::max(0.0, virt.height() - height()), width(), height()), false);
    const double pill_w = 136.0 + pill_stretch_.value;
    const double pill_h = 4.5;
    const QRectF pill(width() / 2.0 - pill_w / 2.0 + pill_x_.value, (height() - pill_h) / 2.0 + pill_y_.value,
                      pill_w, pill_h);
    painter.setPen(Qt::NoPen);
    painter.setBrush(tracker_trail_ ? shell::theme::ACCENT : QColor(0x13, 0x22, 0x2B, 175));
    painter.drawRoundedRect(pill, pill_h / 2.0, pill_h / 2.0);
}

void NavBar::follow_finger(const QPointF &delta)
{
    pill_x_.value = std::clamp(delta.x() * 0.5, -70.0, 70.0);
    pill_y_.value = std::clamp(delta.y() * 0.2, -(height() - 5.0) / 2.0, 0.0);
    pill_stretch_.value = std::clamp(-delta.y() * 0.15, 0.0, 46.0);
    pill_x_.velocity = pill_y_.velocity = pill_stretch_.velocity = 0.0;
    update();
}

void NavBar::begin_gesture(const QPointF &pt, double t_ms)
{
    pill_timer_.stop();
    gesture_clock_.start();
    const double t = t_ms > 0.0 ? t_ms : 0.0;
    tracker_trail_.emplace(pt.x(), pt.y(), t);
    shell::log_line(QStringLiteral("PARDUSM-NAV pressed: x=%1 y=%2").arg(pt.x()).arg(pt.y()));
    update();
}

void NavBar::update_gesture(const QPointF &pt, double t_ms)
{
    if (!tracker_trail_)
        return;
    const double t = t_ms > 0.0 ? t_ms : static_cast<double>(gesture_clock_.elapsed());
    tracker_trail_->push(pt.x(), pt.y(), t);
    const auto [dx, dy] = tracker_trail_->delta();
    follow_finger(QPointF(dx, dy));
}

void NavBar::finish_gesture(const QPointF &pt, double t_ms)
{
    if (!tracker_trail_)
        return;
    const double t = t_ms > 0.0 ? t_ms : static_cast<double>(gesture_clock_.elapsed());
    tracker_trail_->push(pt.x(), pt.y(), t);
    evaluate_release();
    tracker_trail_.reset();
    reset_pill();
}

void NavBar::reset_pill()
{
    pill_x_.target = pill_y_.target = pill_stretch_.target = 0.0;
    pill_clock_.start();
    pill_timer_.start();
    update();
}

void NavBar::go_home()
{
    shell::dbus::notify_recents(QStringLiteral("Kapat"));
    const int minimized = tracker_ ? tracker_->minimize_all() : 0;
    shell::dbus::notify_shell(QStringLiteral("AnaEkranaDon"));
    shell::log_line(QStringLiteral("PARDUSM-NAV home: %1 windows minimized").arg(minimized));
}

bool NavBar::event(QEvent *ev)
{
    switch (ev->type()) {
    case QEvent::TouchBegin:
    case QEvent::TouchUpdate:
    case QEvent::TouchEnd:
    case QEvent::TouchCancel: {
        if (ev->type() == QEvent::TouchCancel) {
            tracker_trail_.reset();
            active_touch_id_ = -1;
            reset_pill();
            ev->accept();
            return true;
        }
        const auto *te = static_cast<const QTouchEvent *>(ev);
        const auto &pts = te->points();
        if (pts.isEmpty()) {
            ev->accept();
            return true;
        }
        if (ev->type() == QEvent::TouchBegin) {
            const QEventPoint &first = pts.first();
            active_touch_id_ = first.id();
            begin_gesture(first.position(), static_cast<double>(te->timestamp()));
        } else {
            const QEventPoint *selected = nullptr;
            for (const QEventPoint &pt : pts) {
                if (pt.id() == active_touch_id_) {
                    selected = &pt;
                    break;
                }
            }
            if (!selected) {
                tracker_trail_.reset();
                active_touch_id_ = -1;
                reset_pill();
            } else if (ev->type() == QEvent::TouchEnd || selected->state() == QEventPoint::State::Released) {
                finish_gesture(selected->position(), static_cast<double>(te->timestamp()));
                active_touch_id_ = -1;
            } else {
                update_gesture(selected->position(), static_cast<double>(te->timestamp()));
            }
        }
        ev->accept();
        return true;
    }
    default:
        return QWidget::event(ev);
    }
}

void NavBar::mousePressEvent(QMouseEvent *ev)
{
    if (ev->button() != Qt::LeftButton || active_touch_id_ >= 0)
        return;
    begin_gesture(ev->position(), static_cast<double>(ev->timestamp()));
}

void NavBar::mouseMoveEvent(QMouseEvent *ev)
{
    if (active_touch_id_ >= 0)
        return;
    update_gesture(ev->position(), static_cast<double>(ev->timestamp()));
}

void NavBar::mouseReleaseEvent(QMouseEvent *ev)
{
    if (ev->button() != Qt::LeftButton || active_touch_id_ >= 0)
        return;
    finish_gesture(ev->position(), static_cast<double>(ev->timestamp()));
}

void NavBar::leaveEvent(QEvent *ev)
{
    QWidget::leaveEvent(ev);
    if (!tracker_trail_ || active_touch_id_ >= 0)
        return;
    const auto [dx, dy] = tracker_trail_->delta();
    if (std::abs(dx) > 30.0 && std::abs(dx) > std::max(0.0, -dy) * 1.2) {
        evaluate_release();
    } else if (dy <= 0.0) {
        const std::size_t visible_cnt = tracker_ ? tracker_->windows().visible_ids().size() : 0;
        shell::log_line(QStringLiteral("PARDUSM-NAV released: intent=home (top-edge) dx=%1 dy=%2 windows=%3")
                            .arg(dx, 0, 'f', 0)
                            .arg(dy, 0, 'f', 0)
                            .arg(visible_cnt));
        go_home();
    }
    tracker_trail_.reset();
    reset_pill();
}

void NavBar::evaluate_release()
{
    using shell::gesture::Intent;
    if (!tracker_trail_ || !tracker_)
        return;
    const auto &win_list = tracker_->windows();
    int chosen_dir = 0;
    const Intent intent = tracker_trail_->release(width(), [&](int dir) {
        chosen_dir = dir;
        return win_list.neighbor_id(dir).has_value();
    });
    const auto [dx, dy] = tracker_trail_->delta();
    const auto [vx, vy] = tracker_trail_->velocity();
    static const char *const INTENT_NAMES[] = {"home", "recents", "switch", "cancel"};
    shell::log_line(QStringLiteral("PARDUSM-NAV released: intent=%1 dx=%2 dy=%3 vx=%4 vy=%5 windows=%6")
                        .arg(QString::fromLatin1(INTENT_NAMES[static_cast<int>(intent)]))
                        .arg(dx, 0, 'f', 0)
                        .arg(dy, 0, 'f', 0)
                        .arg(vx, 0, 'f', 2)
                        .arg(vy, 0, 'f', 2)
                        .arg(win_list.visible_ids().size()));

    switch (intent) {
    case Intent::Home:
        go_home();
        break;
    case Intent::Recents:
        shell::dbus::notify_recents(QStringLiteral("Ac"));
        shell::log_line(QStringLiteral("PARDUSM-NAV recents requested"));
        break;
    case Intent::SwitchApp:
        if (const auto neighbor = win_list.neighbor_id(chosen_dir)) {
            shell::dbus::notify_shell(QStringLiteral("UygulamayaDon"));
            tracker_->activate_window(*neighbor);
            shell::log_line(QStringLiteral("PARDUSM-NAV switched app (dir %1)").arg(chosen_dir));
        }
        break;
    case Intent::Cancel:
        break;
    }
}

void NavBar::step_pill()
{
    const double dt = static_cast<double>(pill_clock_.restart()) / 1000.0;
    const bool done_x = spring_.advance(pill_x_, dt, 0.4);
    const bool done_y = spring_.advance(pill_y_, dt, 0.4);
    const bool done_s = spring_.advance(pill_stretch_, dt, 0.4);
    if (done_x && done_y && done_s)
        pill_timer_.stop();
    update();
}

void NavBar::showEvent(QShowEvent *ev)
{
    QWidget::showEvent(ev);
    if (first_show_) {
        first_show_ = false;
        QTimer::singleShot(1000, this, &NavBar::log_ready_status);
    }
}

void NavBar::log_ready_status()
{
    const qreal dpr = windowHandle() ? windowHandle()->devicePixelRatio() : devicePixelRatioF();
    const auto yn = [](bool b) { return b ? QStringLiteral("yes") : QStringLiteral("no"); };
    const bool has_mgr = tracker_ && tracker_->is_ready();
    const bool has_seat = tracker_ && tracker_->has_seat();
    shell::log_line(
        QStringLiteral("PARDUSM-NAV ready: layer-shell=%1 window-mgmt=%2 seat=%3 scale=%4 bar=%5x%6")
            .arg(yn(layer_shell_), yn(has_mgr), yn(has_seat))
            .arg(dpr)
            .arg(width())
            .arg(height()));
}
