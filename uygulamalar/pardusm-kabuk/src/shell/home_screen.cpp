#include "shell/home_screen.h"

#include "common/dbus_contract.h"
#include "common/log.h"
#include "common/painter_utils.h"
#include "common/theme.h"
#include "common/translator.h"
#include "core/desktop_entry.h"
#include "core/layout_catalog.h"
#include "core/text_util.h"
#include "platform/layer_shell.h"
#include "platform/toplevel_tracker.h"
#include "shell/app_icon_button.h"
#include "shell/status_bar.h"

#include <QAction>
#include <QDBusConnection>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QLinearGradient>
#include <QLocale>
#include <QMouseEvent>
#include <QPainter>
#include <QProcess>
#include <QScreen>
#include <QScrollArea>
#include <QScrollBar>
#include <QScroller>
#include <QScrollerProperties>
#include <QVBoxLayout>
#include <QWindow>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <functional>

namespace {

constexpr double PI = 3.14159265358979323846;

QRectF interpolate_rect(const QRectF &a, const QRectF &b, double t)
{
    return {a.x() + (b.x() - a.x()) * t, a.y() + (b.y() - a.y()) * t,
            a.width() + (b.width() - a.width()) * t, a.height() + (b.height() - a.height()) * t};
}

class AnalogWatchWidget : public QFrame
{
public:
    explicit AnalogWatchWidget(QWidget *parent) : QFrame(parent)
    {
        setCursor(Qt::PointingHandCursor);
        setFixedSize(82, 82);
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
        const QPointF c = QRectF(rect()).center();
        const double r = std::min(width(), height()) / 2.0 - 3.0;

        // Open floating circular Chronograph Medallion (no paired iOS boxes)
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(15, 23, 42, 26));
        p.drawEllipse(QPointF(c.x(), c.y() + 1.5), r, r);

        QLinearGradient dial_grad(c.x(), c.y() - r, c.x(), c.y() + r);
        dial_grad.setColorAt(0.0, QColor(0x27, 0x35, 0x49));
        dial_grad.setColorAt(1.0, QColor(0x0F, 0x17, 0x2A));
        p.setPen(QPen(QColor(255, 255, 255, 240), 2.0));
        p.setBrush(dial_grad);
        p.drawEllipse(c, r, r);

        for (int i = 0; i < 12; ++i) {
            const double ang = (i * 30.0 - 90.0) * PI / 180.0;
            const bool q = (i % 3 == 0);
            const double r1 = r * (q ? 0.66 : 0.77);
            const double r2 = r * 0.88;
            p.setPen(QPen(QColor(255, 255, 255, q ? 248 : 135), q ? 2.2 : 1.1, Qt::SolidLine, Qt::RoundCap));
            p.drawLine(QPointF(c.x() + r1 * std::cos(ang), c.y() + r1 * std::sin(ang)),
                       QPointF(c.x() + r2 * std::cos(ang), c.y() + r2 * std::sin(ang)));
        }

        const QTime now = QTime::currentTime();
        const double min_ang = (now.minute() * 6.0 + now.second() * 0.1 - 90.0) * PI / 180.0;
        const double hr_ang = ((now.hour() % 12) * 30.0 + now.minute() * 0.5 - 90.0) * PI / 180.0;
        const double sec_ang = (now.second() * 6.0 - 90.0) * PI / 180.0;

        p.setPen(QPen(Qt::white, 3.2, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(c, QPointF(c.x() + r * 0.46 * std::cos(hr_ang), c.y() + r * 0.46 * std::sin(hr_ang)));
        p.setPen(QPen(QColor(0xE8, 0xF5, 0xF7), 2.3, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(c, QPointF(c.x() + r * 0.69 * std::cos(min_ang), c.y() + r * 0.69 * std::sin(min_ang)));
        p.setPen(QPen(QColor(0xEF, 0x44, 0x44), 1.5, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(c.x() - r * 0.14 * std::cos(sec_ang), c.y() - r * 0.14 * std::sin(sec_ang)),
                   QPointF(c.x() + r * 0.74 * std::cos(sec_ang), c.y() + r * 0.74 * std::sin(sec_ang)));
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0xEF, 0x44, 0x44));
        p.drawEllipse(c, 3.0, 3.0);
    }
};

class CalendarSunEmblem : public QWidget
{
public:
    explicit CalendarSunEmblem(QWidget *parent) : QWidget(parent) { setFixedSize(48, 48); }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        QRadialGradient glow(QPointF(30, 18), 20);
        glow.setColorAt(0.0, QColor(0xFE, 0xF0, 0x8A, 235));
        glow.setColorAt(0.7, QColor(0xF5, 0x9E, 0x0B, 95));
        glow.setColorAt(1.0, QColor(0xF5, 0x9E, 0x0B, 0));
        p.setPen(Qt::NoPen);
        p.setBrush(glow);
        p.drawEllipse(QPointF(30, 18), 20, 20);
        p.setBrush(QColor(0xFB, 0xBF, 0x24));
        p.drawEllipse(QPointF(30, 18), 9.5, 9.5);

        QPainterPath cloud;
        cloud.setFillRule(Qt::WindingFill);
        cloud.addEllipse(QPointF(21, 29), 10.5, 10.0);
        cloud.addEllipse(QPointF(34, 31), 8.0, 7.5);
        cloud.addRoundedRect(QRectF(10, 28, 32, 13), 6.5, 6.5);
        p.setBrush(QColor(0x00, 0x7A, 0xFF, 45));
        p.drawPath(cloud.translated(0, 2.0));
        p.setBrush(Qt::white);
        p.drawPath(cloud);
    }
};

class PageDotsWidget : public QWidget
{
public:
    PageDotsWidget(std::function<void(int)> on_pick, QWidget *parent)
        : QWidget(parent), on_pick_(std::move(on_pick))
    {
        setFixedSize(96, 22);
        setCursor(Qt::PointingHandCursor);
    }

    void set_pages(int current, int total)
    {
        current_ = current;
        total_ = total;
        setVisible(total_ > 1);
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        if (total_ <= 1)
            return;
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const double bar_active = 20.0;
        const double bar_idle = 7.0;
        const double bar_h = 4.5;
        const double gap = 6.0;
        const double total_w = bar_active + std::max(0, total_ - 1) * (bar_idle + gap);
        double x = (width() - total_w) / 2.0;
        const double y = (height() - bar_h) / 2.0;
        p.setPen(Qt::NoPen);
        for (int i = 0; i < total_; ++i) {
            const double w = (i == current_) ? bar_active : bar_idle;
            p.setBrush(i == current_ ? shell::theme::ACCENT : QColor(0x0F, 0x17, 0x2A, 55));
            p.drawRoundedRect(QRectF(x, y, w, bar_h), bar_h / 2.0, bar_h / 2.0);
            x += w + gap;
        }
    }

    void mouseReleaseEvent(QMouseEvent *ev) override
    {
        if (total_ > 1 && on_pick_) {
            const int target = (ev->position().x() >= width() / 2.0) ? std::min(total_ - 1, current_ + 1)
                                                                     : std::max(0, current_ - 1);
            if (target != current_)
                on_pick_(target);
        }
        QWidget::mouseReleaseEvent(ev);
    }

private:
    std::function<void(int)> on_pick_;
    int current_ = 0;
    int total_ = 1;
};

}  // namespace

LaunchOverlay::LaunchOverlay(QWidget *parent) : QWidget(parent)
{
    hide();
    setAttribute(Qt::WA_TransparentForMouseEvents);
    anim_timer_.setTimerType(Qt::PreciseTimer);
    anim_timer_.setInterval(16);
    connect(&anim_timer_, &QTimer::timeout, this, &LaunchOverlay::step_animation);
    hold_timer_.setSingleShot(true);
    hold_timer_.setInterval(900);
    connect(&hold_timer_, &QTimer::timeout, this, [this] {
        fading_out_ = true;
        opacity_.target = 0.0;
        clock_.restart();
        anim_timer_.start();
    });
}

void LaunchOverlay::start(const QRectF &origin, const QColor &accent, const QPixmap &face)
{
    origin_ = origin;
    accent_ = accent;
    face_ = face;
    progress_ = shell::core::SpringValue(0.0, 1.0);
    opacity_ = shell::core::SpringValue(1.0, 1.0);
    fading_out_ = false;
    hold_timer_.stop();
    setGeometry(parentWidget()->rect());
    raise();
    show();
    clock_.start();
    anim_timer_.start();
}

void LaunchOverlay::step_animation()
{
    const double dt = static_cast<double>(clock_.restart()) / 1000.0;
    const bool settled = spring_.advance(progress_, dt, 0.0008);
    const bool faded = fade_spring_.advance(opacity_, dt, 0.002);
    if (fading_out_ && faded) {
        anim_timer_.stop();
        hide();
        return;
    }
    if (!fading_out_ && settled) {
        anim_timer_.stop();
        hold_timer_.start();
    }
    update();
}

void LaunchOverlay::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    painter.setOpacity(std::clamp(opacity_.value, 0.0, 1.0));
    const double t = progress_.value;
    const QRectF r = interpolate_rect(origin_, QRectF(rect()), t);
    const double radius = std::max(0.0, 18.0 * (1.0 - t));

    QLinearGradient fill(r.topLeft(), r.bottomLeft());
    fill.setColorAt(0, accent_.lighter(122));
    fill.setColorAt(1, accent_.darker(106));
    painter.setPen(Qt::NoPen);
    painter.setBrush(fill);
    painter.drawRoundedRect(r, radius, radius);

    const double base_size = face_.isNull() ? AppIconButton::TILE_SIZE : face_.width() / face_.devicePixelRatio();
    const double size = base_size * (1.0 + 0.6 * std::clamp(t, 0.0, 1.2));
    painter.setOpacity(painter.opacity() * std::clamp(1.0 - 0.5 * t, 0.0, 1.0));
    painter.drawPixmap(QRectF(r.center().x() - size / 2.0, r.center().y() - size / 2.0, size, size), face_,
                       QRectF(face_.rect()));
}

HomeScreen::HomeScreen(ToplevelTracker *tracker, QWidget *parent) : QWidget(parent), tracker_(tracker)
{
    setWindowTitle(tr("Pardus Mobile"));
    setAttribute(Qt::WA_OpaquePaintEvent);
    resize(390, 844);

    QPalette pal = palette();
    pal.setColor(QPalette::Window, shell::theme::BACKGROUND);
    pal.setColor(QPalette::WindowText, shell::theme::TEXT_PRIMARY);
    setPalette(pal);

    root_layout_ = new QVBoxLayout(this);
    root_layout_->setContentsMargins(0, 8, 0, 8);
    root_layout_->setSpacing(0);

    // Original Open "Pardus Bakış" Glance Horizon (no twin iOS rectangular cards)
    widgets_strip_ = new QWidget(this);
    auto *strip_outer = new QHBoxLayout(widgets_strip_);
    strip_outer->setContentsMargins(16, 2, 16, 0);
    strip_outer->addStretch(1);

    auto *widget_row = new QWidget(widgets_strip_);
    widget_row->setMaximumWidth(460);
    auto *w_hbox = new QHBoxLayout(widget_row);
    w_hbox->setContentsMargins(0, 0, 0, 0);
    w_hbox->setSpacing(10);

    calendar_widget_ = new QFrame(widget_row);
    calendar_widget_->setObjectName(QStringLiteral("calGlance"));
    calendar_widget_->setFixedHeight(84);
    calendar_widget_->setCursor(Qt::PointingHandCursor);
    calendar_widget_->setStyleSheet(QStringLiteral(
        "QFrame#calGlance { background: transparent; border: none; }"));
    auto *cal_hbox = new QHBoxLayout(calendar_widget_);
    cal_hbox->setContentsMargins(4, 4, 4, 4);
    cal_hbox->setSpacing(10);

    auto *cal_vbox = new QVBoxLayout;
    cal_vbox->setSpacing(2);

    weekday_label_ = new QLabel(calendar_widget_);
    weekday_label_->setStyleSheet(QStringLiteral(
        "color: #0284C7; font-size: 11px; font-weight: 700; letter-spacing: 0.9px; border: none; background: transparent;"));

    day_num_label_ = new QLabel(calendar_widget_);
    day_num_label_->setStyleSheet(QStringLiteral(
        "color: #0F172A; font-size: 32px; font-weight: 800; border: none; background: transparent;"));
    month_label_ = new QLabel(calendar_widget_);
    month_label_->setStyleSheet(QStringLiteral(
        "color: #334155; font-size: 13px; font-weight: 600; border: none; background: transparent;"));

    cal_vbox->addWidget(weekday_label_);
    cal_vbox->addWidget(day_num_label_);
    cal_vbox->addWidget(month_label_);
    cal_vbox->addStretch(1);

    cal_hbox->addLayout(cal_vbox, 1);
    cal_hbox->addWidget(new CalendarSunEmblem(calendar_widget_), 0, Qt::AlignVCenter);

    watch_widget_ = new AnalogWatchWidget(widget_row);

    calendar_widget_->installEventFilter(this);
    watch_widget_->installEventFilter(this);

    w_hbox->addWidget(calendar_widget_, 1);
    w_hbox->addWidget(watch_widget_, 0, Qt::AlignVCenter);
    strip_outer->addWidget(widget_row, 14);
    strip_outer->addStretch(1);

    root_layout_->addWidget(widgets_strip_);
    root_layout_->addSpacing(8);

    scroll_area_ = new QScrollArea(this);
    scroll_area_->setFrameShape(QFrame::NoFrame);
    scroll_area_->setWidgetResizable(true);
    scroll_area_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll_area_->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll_area_->setAutoFillBackground(false);
    scroll_area_->viewport()->setAutoFillBackground(false);
    scroll_area_->setStyleSheet(QStringLiteral("QScrollArea { background: transparent; border: none; }"));
    scroll_area_->viewport()->setStyleSheet(QStringLiteral("background: transparent;"));
    scroll_area_->viewport()->installEventFilter(this);

    grid_container_ = new QWidget(scroll_area_);
    grid_container_->setAutoFillBackground(false);
    grid_container_->setStyleSheet(QStringLiteral("background: transparent;"));
    grid_layout_ = new QGridLayout(grid_container_);
    grid_layout_->setContentsMargins(10, 4, 10, 4);
    grid_layout_->setHorizontalSpacing(0);
    grid_layout_->setVerticalSpacing(8);
    grid_layout_->setAlignment(Qt::AlignTop);
    for (int col = 0; col < 10; ++col)
        grid_layout_->setColumnStretch(col, col < 4 ? 1 : 0);
    scroll_area_->setWidget(grid_container_);

    QScroller::grabGesture(scroll_area_->viewport(), QScroller::TouchGesture);
    QScrollerProperties props = QScroller::scroller(scroll_area_->viewport())->scrollerProperties();
    props.setScrollMetric(QScrollerProperties::VerticalOvershootPolicy,
                          QVariant::fromValue(QScrollerProperties::OvershootAlwaysOn));
    props.setScrollMetric(QScrollerProperties::HorizontalOvershootPolicy,
                          QVariant::fromValue(QScrollerProperties::OvershootAlwaysOff));
    QScroller::scroller(scroll_area_->viewport())->setScrollerProperties(props);
    root_layout_->addWidget(scroll_area_, 1);

    empty_label_ = new QLabel(this);
    empty_label_->setAlignment(Qt::AlignHCenter | Qt::AlignTop);
    empty_label_->setWordWrap(true);
    QPalette empty_pal = empty_label_->palette();
    empty_pal.setColor(QPalette::WindowText, shell::theme::TEXT_SECONDARY);
    empty_label_->setPalette(empty_pal);
    QFont empty_font = font();
    empty_font.setPixelSize(15);
    empty_label_->setFont(empty_font);
    empty_label_->hide();
    root_layout_->addWidget(empty_label_, 1);

    page_dots_ = new PageDotsWidget(
        [this](int target) {
            page_index_ = target;
            relayout_grid();
        },
        this);
    root_layout_->addWidget(page_dots_, 0, Qt::AlignHCenter);
    root_layout_->addSpacing(6);

    // Sleek full-width translucent Search bar above architectural Horizon Dock
    search_input_ = new QLineEdit(this);
    search_input_->setFocusPolicy(Qt::ClickFocus);
    search_input_->setPlaceholderText(tr("Search"));
    search_input_->setAccessibleName(tr("Search applications"));
    search_input_->setFixedSize(268, 36);
    search_input_->setStyleSheet(QStringLiteral(
        "QLineEdit { color: #0F172A; background: rgba(255,255,255,215);"
        " border: 1px solid rgba(15,23,42,16); border-radius: 12px;"
        " padding: 4px 12px; font-size: 13px; font-weight: 500; }"
        "QLineEdit:focus { background: #FFFFFF; border: 1.5px solid #0284C7; }"));
    QPalette search_pal = search_input_->palette();
    search_pal.setColor(QPalette::PlaceholderText, QColor(0x33, 0x41, 0x55));
    search_input_->setPalette(search_pal);
    search_input_->installEventFilter(this);
    search_input_->addAction(shell::gfx::glyph_icon(shell::layout::SEARCH_GLYPH, 14, QColor(0x33, 0x41, 0x55)),
                             QLineEdit::LeadingPosition);
    clear_action_ = search_input_->addAction(
        shell::gfx::glyph_icon(shell::layout::CLEAR_GLYPH, 14, shell::theme::TEXT_SECONDARY), QLineEdit::TrailingPosition);
    clear_action_->setVisible(false);
    connect(clear_action_, &QAction::triggered, search_input_, &QLineEdit::clear);
    connect(search_input_, &QLineEdit::textChanged, this, [this](const QString &text) {
        clear_action_->setVisible(!text.isEmpty());
        const bool expanded = search_input_->hasFocus() || !text.isEmpty();
        search_input_->setFixedWidth(expanded ? std::clamp(width() - 44, 240, qRound(350 * ui_scale_))
                                              : qRound(268 * ui_scale_));
        page_index_ = 0;
        relayout_grid();
        scroll_area_->verticalScrollBar()->setValue(0);
    });
    connect(search_input_, &QLineEdit::returnPressed, this, [this] {
        for (AppIconButton *btn : icons_) {
            if (btn->isVisible()) {
                launch_app(btn);
                return;
            }
        }
    });

    auto *search_row = new QHBoxLayout;
    search_row->setContentsMargins(16, 0, 16, 0);
    search_row->addStretch(1);
    search_row->addWidget(search_input_);
    search_row->addStretch(1);
    root_layout_->addLayout(search_row);

    // Translucent Architectural Floating Horizon Dock Bar (distinct from open iOS dock)
    dock_frame_ = new QFrame(this);
    dock_frame_->setObjectName(QStringLiteral("homeDock"));
    dock_frame_->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
    dock_frame_->setStyleSheet(QStringLiteral(
        "QFrame#homeDock { background: rgba(255,255,255,168);"
        " border: 1px solid rgba(255,255,255,240); border-radius: 20px; }"));
    dock_layout_ = new QHBoxLayout(dock_frame_);
    dock_layout_->setContentsMargins(12, 4, 12, 4);
    dock_layout_->setSpacing(10);
    dock_frame_->hide();

    root_layout_->addSpacing(10);
    auto *dock_row = new QHBoxLayout;
    dock_row->setContentsMargins(14, 0, 14, 0);
    dock_row->addStretch(1);
    dock_row->addWidget(dock_frame_);
    dock_row->addStretch(1);
    root_layout_->addLayout(dock_row);

    toast_label_ = new QLabel(this);
    toast_label_->setAlignment(Qt::AlignCenter);
    toast_label_->setStyleSheet(QStringLiteral(
        "QLabel { background: rgba(255,255,255,242); color: #13222B;"
        " border: 1px solid rgba(19,34,43,32); border-radius: 18px;"
        " padding: 9px 18px; font-size: 14px; font-weight: 500; }"));
    toast_label_->hide();
    toast_timer_.setSingleShot(true);
    toast_timer_.setInterval(2600);
    connect(&toast_timer_, &QTimer::timeout, toast_label_, &QWidget::hide);

    launch_overlay_ = new LaunchOverlay(this);

    for (const auto &dir : shell::desktop::application_dirs()) {
        if (QFileInfo(QString::fromStdString(dir)).isDir())
            dir_watcher_.addPath(QString::fromStdString(dir));
    }
    reload_debounce_.setSingleShot(true);
    reload_debounce_.setInterval(700);
    connect(&dir_watcher_, &QFileSystemWatcher::directoryChanged, &reload_debounce_, qOverload<>(&QTimer::start));
    connect(&reload_debounce_, &QTimer::timeout, this, [this] { reload_apps(false); });

    update_clock();
    clock_timer_.setInterval(1000);
    connect(&clock_timer_, &QTimer::timeout, this, &HomeScreen::update_clock);
    clock_timer_.start();

    if (tracker_) {
        for (const auto &win : tracker_->windows().all())
            known_windows_.push_back(win.id);
        connect(tracker_, &ToplevelTracker::changed, this, &HomeScreen::sync_layer_from_windows);
    }

    QDBusConnection bus = QDBusConnection::sessionBus();
    if (bus.isConnected()) {
        bus.registerService(shell::dbus::SHELL_SERVICE);
        bus.registerObject(shell::dbus::SHELL_PATH, this, QDBusConnection::ExportScriptableSlots);
    }

    reload_apps(false);
}

void HomeScreen::reload_apps(bool animate)
{
    auto entries = shell::desktop::scan(shell::desktop::application_dirs(), shell::desktop::from_environment());
    std::stable_sort(entries.begin(), entries.end(), [](const auto &a, const auto &b) {
        return shell::layout::sort_rank(a.id, a.name) < shell::layout::sort_rank(b.id, b.name);
    });

    while (QLayoutItem *item = dock_layout_->takeAt(0))
        delete item;
    while (QLayoutItem *item = grid_layout_->takeAt(0))
        delete item;
    for (AppIconButton *btn : icons_) {
        btn->hide();
        btn->deleteLater();
    }
    icons_.clear();

    for (auto &entry : entries) {
        auto *btn = new AppIconButton(std::move(entry), grid_container_);
        btn->set_scale_factor(ui_scale_);
        connect(btn, &QAbstractButton::clicked, this, [this, btn] { launch_app(btn); });
        icons_.push_back(btn);
    }
    page_index_ = 0;
    relayout_grid();

    if (animate) {
        int idx = 0;
        for (AppIconButton *btn : icons_) {
            if (btn->isVisibleTo(this))
                btn->animate_entrance(140 + 22 * std::min(idx++, 24));
        }
    }
}

void HomeScreen::relayout_grid()
{
    while (QLayoutItem *item = dock_layout_->takeAt(0))
        delete item;
    while (QLayoutItem *item = grid_layout_->takeAt(0))
        delete item;
    const std::string query = search_input_->text().toStdString();
    const bool searching = !query.empty();

    widgets_strip_->setVisible(!searching);

    std::vector<AppIconButton *> grid_items;
    int dock_count = 0;

    for (AppIconButton *btn : icons_) {
        if (!shell::text::matches(query, btn->app().search_fields())) {
            btn->hide();
            continue;
        }
        const bool in_dock = !searching && shell::layout::sort_rank(btn->app().id, btn->app().name).first < 4
                             && dock_count < 4;
        if (in_dock) {
            btn->set_show_label(false);
            dock_layout_->addWidget(btn);
            btn->show();
            ++dock_count;
        } else {
            btn->set_show_label(true);
            grid_items.push_back(btn);
        }
    }

    const int per_page = std::max(4, columns_ * rows_per_page_);
    const int total_pages = searching || grid_items.empty()
                                ? 1
                                : static_cast<int>((grid_items.size() + per_page - 1) / per_page);
    page_index_ = std::clamp(page_index_, 0, total_pages - 1);

    const std::size_t start_idx = searching ? 0 : static_cast<std::size_t>(page_index_) * per_page;
    const std::size_t end_idx = searching ? grid_items.size()
                                          : std::min(grid_items.size(), start_idx + static_cast<std::size_t>(per_page));
    int placed = 0;
    for (std::size_t i = 0; i < grid_items.size(); ++i) {
        AppIconButton *btn = grid_items[i];
        if (i >= start_idx && i < end_idx) {
            grid_layout_->addWidget(btn, placed / columns_, placed % columns_, Qt::AlignHCenter | Qt::AlignTop);
            btn->show();
            ++placed;
        } else {
            btn->hide();
        }
    }

    static_cast<PageDotsWidget *>(page_dots_)->set_pages(page_index_, searching ? 1 : total_pages);
    dock_frame_->setVisible(!searching && dock_count > 0);
    const int visible_count = placed + dock_count;
    empty_label_->setText(icons_.empty()
                              ? tr("No installed applications found")
                              : tr("No applications match “%1”").arg(search_input_->text().trimmed()));
    empty_label_->setVisible(visible_count == 0);
    scroll_area_->setVisible(placed > 0 || searching);
}

void HomeScreen::update_clock()
{
    const QDate date = QDate::currentDate();
    const QLocale loc = shell::i18n::is_turkish_locale() ? QLocale(QLocale::Turkish) : QLocale::c();
    const QString weekday = loc.toUpper(loc.standaloneDayName(date.dayOfWeek(), QLocale::LongFormat));
    const QString month = loc.standaloneMonthName(date.month(), QLocale::LongFormat);
    if (weekday_label_->text() != weekday)
        weekday_label_->setText(weekday);
    const QString day_str = QString::number(date.day());
    if (day_num_label_->text() != day_str)
        day_num_label_->setText(day_str);
    if (month_label_->text() != month)
        month_label_->setText(month);
    watch_widget_->update();
}

void HomeScreen::launch_app(AppIconButton *btn)
{
    const auto &app = btn->app();
    const QRectF tile = btn->tile_rect();
    const QRectF origin(btn->mapTo(this, tile.topLeft()), tile.size());

    if (tracker_ && tracker_->is_ready()) {
        if (const auto win_id = tracker_->windows().find_by_desktop(app.id, app.wm_class)) {
            UygulamayaDon();
            launch_overlay_->start(origin, btn->accent_color(), btn->render_face(devicePixelRatioF()));
            tracker_->activate_window(*win_id);
            shell::log_line(QStringLiteral("PARDUSM-SHELL raising: %1").arg(QString::fromStdString(app.id)));
            search_input_->clear();
            search_input_->clearFocus();
            return;
        }
    }

    std::vector<std::string> cmd = shell::desktop::build_command(app);
    if (cmd.empty()) {
        shell::log_line(
            QStringLiteral("PARDUSM-SHELL ERROR: failed to parse Exec for %1").arg(QString::fromStdString(app.id)));
        show_toast(tr("Failed to launch %1").arg(QString::fromStdString(app.name)));
        return;
    }
    if (app.terminal)
        cmd.insert(cmd.begin(), {"x-terminal-emulator", "-e"});

    QStringList args;
    for (std::size_t i = 1; i < cmd.size(); ++i)
        args << QString::fromStdString(cmd[i]);
    const QString work_dir = app.working_dir.empty() ? QDir::homePath() : QString::fromStdString(app.working_dir);

    qint64 pid = 0;
    const bool launched = QProcess::startDetached(QString::fromStdString(cmd[0]), args, work_dir, &pid);
    if (launched) {
        UygulamayaDon();
        launch_overlay_->start(origin, btn->accent_color(), btn->render_face(devicePixelRatioF()));
        shell::log_line(
            QStringLiteral("PARDUSM-SHELL launching: %1 (pid %2)").arg(QString::fromStdString(app.id)).arg(pid));
    } else {
        shell::log_line(QStringLiteral("PARDUSM-SHELL ERROR: could not start %1 (%2)")
                            .arg(QString::fromStdString(app.id), QString::fromStdString(cmd[0])));
        show_toast(tr("Failed to launch %1").arg(QString::fromStdString(app.name)));
    }
    search_input_->clear();
    search_input_->clearFocus();
}

void HomeScreen::launch_by_id_fragment(const char *fragment)
{
    for (AppIconButton *btn : icons_) {
        std::string lower = btn->app().id;
        std::transform(lower.begin(), lower.end(), lower.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (lower.find(fragment) != std::string::npos) {
            launch_app(btn);
            return;
        }
    }
}

void HomeScreen::show_toast(const QString &text)
{
    toast_label_->setText(text);
    toast_label_->adjustSize();
    toast_label_->move((width() - toast_label_->width()) / 2, height() - toast_label_->height() - 104);
    toast_label_->raise();
    toast_label_->show();
    toast_timer_.start();
}

void HomeScreen::log_ready_status()
{
    AppIconButton *first_visible = nullptr;
    int visible_count = 0;
    for (AppIconButton *btn : icons_) {
        if (btn->isVisible()) {
            ++visible_count;
            if (!first_visible)
                first_visible = btn;
        }
    }
    QString first_geom = QStringLiteral("-");
    QString first_id = QStringLiteral("-");
    if (first_visible) {
        const QPoint top_left = first_visible->mapTo(window(), QPoint(0, 0));
        const int top_offset = layer_shell_ ? StatusBar::HEIGHT : 0;
        first_geom = QStringLiteral("%1,%2,%3,%4")
                         .arg(top_left.x())
                         .arg(top_left.y() + top_offset)
                         .arg(first_visible->width())
                         .arg(first_visible->height());
        first_id = QString::fromStdString(first_visible->app().id);
    }
    const qreal dpr = windowHandle() ? windowHandle()->devicePixelRatio() : devicePixelRatioF();
    shell::log_line(
        QStringLiteral("PARDUSM-SHELL ready: apps=%1 layer-shell=%2 scale=%3 window=%4x%5 first-icon=%6 first=%7")
            .arg(visible_count)
            .arg(layer_shell_ ? QStringLiteral("yes") : QStringLiteral("no"))
            .arg(dpr)
            .arg(width())
            .arg(height())
            .arg(first_geom, first_id));
    const QString form = ui_scale_ >= 1.5  ? QStringLiteral("smart-board")
                         : ui_scale_ > 1.0 ? QStringLiteral("tablet")
                                           : QStringLiteral("phone");
    shell::log_line(QStringLiteral("PARDUSM-SHELL layout: %1 columns=%2 icon-scale=%3")
                        .arg(form)
                        .arg(columns_)
                        .arg(ui_scale_));
}

void HomeScreen::paintEvent(QPaintEvent *)
{
    if (size().isEmpty())
        return;
    const qreal dpr = devicePixelRatioF();
    if (background_cache_.isNull() || background_cache_.size() != size() * dpr
        || !qFuzzyCompare(background_cache_.devicePixelRatio(), dpr)) {
        background_cache_ = QPixmap(size() * dpr);
        background_cache_.setDevicePixelRatio(dpr);
        QPainter bg(&background_cache_);
        const QScreen *scr = layer_shell_ ? (screen() ? screen() : QGuiApplication::primaryScreen()) : nullptr;
        const QSizeF virt = shell::gfx::virtual_wallpaper_size(width(), scr ? QSizeF(scr->size()) : QSizeF());
        const double y_off = layer_shell_ ? StatusBar::HEIGHT : std::max(0.0, (virt.height() - height()) * 0.5);
        shell::gfx::paint_wallpaper_slice(bg, virt, QRectF(0.0, y_off, width(), height()), false);
    }
    QPainter painter(this);
    painter.drawPixmap(0, 0, background_cache_);
}

void HomeScreen::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    root_layout_->setContentsMargins(0, std::max(12, height() * 2 / 100), 0, 10);
    adapt_layout();
    if (launch_overlay_->isVisible())
        launch_overlay_->setGeometry(rect());
    if (toast_label_->isVisible())
        toast_label_->move((width() - toast_label_->width()) / 2, height() - toast_label_->height() - 104);
}

void HomeScreen::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    if (!first_show_)
        return;
    first_show_ = false;
    int idx = 0;
    for (AppIconButton *btn : icons_) {
        if (btn->isVisibleTo(this))
            btn->animate_entrance(140 + 22 * std::min(idx++, 24));
    }
    QTimer::singleShot(1500, this, &HomeScreen::log_ready_status);
}

void HomeScreen::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Escape) {
        search_input_->clear();
        search_input_->clearFocus();
        return;
    }
    const QString text = event->text();
    if (!text.isEmpty() && text.at(0).isPrint() && !search_input_->hasFocus()) {
        search_input_->setFocus();
        search_input_->insert(text);
        return;
    }
    QWidget::keyPressEvent(event);
}

bool HomeScreen::eventFilter(QObject *obj, QEvent *event)
{
    if (obj == search_input_) {
        if (event->type() == QEvent::FocusIn) {
            search_input_->setFixedWidth(std::clamp(width() - 44, 240, qRound(350 * ui_scale_)));
        } else if (event->type() == QEvent::FocusOut && search_input_->text().isEmpty()) {
            search_input_->setFixedWidth(qRound(268 * ui_scale_));
        }
    }
    if (obj == scroll_area_->viewport()) {
        if (event->type() == QEvent::MouseButtonPress) {
            const auto *me = static_cast<const QMouseEvent *>(event);
            swipe_start_x_ = me->position().x();
            swipe_start_y_ = me->position().y();
        } else if (event->type() == QEvent::MouseButtonRelease && swipe_start_x_ >= 0.0) {
            const auto *me = static_cast<const QMouseEvent *>(event);
            const double dx = me->position().x() - swipe_start_x_;
            const double dy = me->position().y() - swipe_start_y_;
            swipe_start_x_ = swipe_start_y_ = -1.0;
            if (std::abs(dx) > 48.0 && std::abs(dx) > std::abs(dy) * 1.4 && search_input_->text().isEmpty()) {
                page_index_ += (dx < 0.0) ? 1 : -1;
                relayout_grid();
                return true;
            }
        }
    }
    if (event->type() == QEvent::MouseButtonRelease) {
        if (obj == watch_widget_) {
            launch_by_id_fragment("org.gnome.clocks");
            return true;
        }
        if (obj == calendar_widget_) {
            launch_by_id_fragment("org.gnome.calendar");
            return true;
        }
    }
    return QWidget::eventFilter(obj, event);
}

void HomeScreen::adapt_layout()
{
    const QScreen *scr = layer_shell_ ? (screen() ? screen() : QGuiApplication::primaryScreen()) : nullptr;
    const QSize sz = scr ? scr->size() : size();
    const int short_side = std::min(sz.width(), sz.height());
    const double scale = short_side >= 900 ? 1.5 : (short_side >= 600 ? 1.25 : 1.0);
    const int content_width = std::min(width() - 20, static_cast<int>(1100 * scale));
    const int cols = std::clamp(static_cast<int>(content_width / (88 * scale)), 4, 10);
    const int side_margin = std::max(10, (width() - content_width) / 2);

    const int fixed_chrome = qRound((90 + 10 + 22 + 34 + 10 + 76 + 34) * scale);
    const int row_h = qRound(112 * scale);
    const int rows = std::clamp((height() - fixed_chrome) / std::max(1, row_h), 2, 4);

    grid_layout_->setContentsMargins(side_margin, 4, side_margin, static_cast<int>(6 * scale));
    const bool search_expanded = search_input_->hasFocus() || !search_input_->text().isEmpty();
    search_input_->setFixedWidth(search_expanded ? std::clamp(width() - 44, 240, qRound(350 * scale))
                                                 : qRound(268 * scale));
    dock_layout_->setContentsMargins(qRound(12 * scale), qRound(4 * scale), qRound(12 * scale), qRound(4 * scale));
    dock_layout_->setSpacing(qRound(10 * scale));
    dock_frame_->updateGeometry();

    if (qFuzzyCompare(scale, ui_scale_) && cols == columns_ && rows == rows_per_page_)
        return;
    ui_scale_ = scale;
    columns_ = cols;
    rows_per_page_ = rows;
    for (int col = 0; col < 10; ++col)
        grid_layout_->setColumnStretch(col, col < columns_ ? 1 : 0);
    for (AppIconButton *btn : icons_)
        btn->set_scale_factor(ui_scale_);
    relayout_grid();
}

void HomeScreen::AnaEkranaDon()
{
    search_input_->clear();
    search_input_->clearFocus();
    if (!layer_shell_ || raised_above_)
        return;
    raised_above_ = true;
    shell::layer::set_above_windows(this, true);
    shell::log_line(QStringLiteral("PARDUSM-SHELL layer: top"));
}

void HomeScreen::UygulamayaDon()
{
    if (!layer_shell_ || !raised_above_)
        return;
    raised_above_ = false;
    shell::layer::set_above_windows(this, false);
    shell::log_line(QStringLiteral("PARDUSM-SHELL layer: bottom"));
}

void HomeScreen::sync_layer_from_windows()
{
    if (!layer_shell_ || !tracker_)
        return;
    const auto &win_list = tracker_->windows();
    std::vector<std::uint32_t> current_ids;
    current_ids.reserve(win_list.all().size());
    bool newly_shown = false;
    for (const auto &win : win_list.all()) {
        current_ids.push_back(win.id);
        if (!win.minimized
            && std::find(known_windows_.begin(), known_windows_.end(), win.id) == known_windows_.end()) {
            newly_shown = true;
        }
    }
    known_windows_ = std::move(current_ids);

    if (win_list.all().empty() || newly_shown) {
        UygulamayaDon();
    } else if (win_list.visible_ids().empty()) {
        AnaEkranaDon();
    }
}
