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
#include <QGridLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QProcess>
#include <QRadialGradient>
#include <QScreen>
#include <QScrollArea>
#include <QScrollBar>
#include <QScroller>
#include <QScrollerProperties>
#include <QVBoxLayout>
#include <QWindow>

#include <algorithm>
#include <cctype>

namespace {

QRectF interpolate_rect(const QRectF &a, const QRectF &b, double t)
{
    return {a.x() + (b.x() - a.x()) * t, a.y() + (b.y() - a.y()) * t,
            a.width() + (b.width() - a.width()) * t, a.height() + (b.height() - a.height()) * t};
}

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
    root_layout_->setContentsMargins(0, 110, 0, 0);
    root_layout_->setSpacing(0);

    clock_label_ = new QLabel(this);
    clock_label_->setAlignment(Qt::AlignHCenter);
    QFont clock_font = font();
    clock_font.setPixelSize(76);
    clock_font.setWeight(QFont::Light);
    clock_font.setLetterSpacing(QFont::AbsoluteSpacing, -2);
    clock_label_->setFont(clock_font);

    date_label_ = new QLabel(this);
    date_label_->setAlignment(Qt::AlignHCenter);
    QFont date_font = font();
    date_font.setPixelSize(17);
    date_label_->setFont(date_font);
    QPalette date_pal = date_label_->palette();
    date_pal.setColor(QPalette::WindowText, shell::theme::TEXT_SECONDARY);
    date_label_->setPalette(date_pal);
    clock_label_->installEventFilter(this);
    date_label_->installEventFilter(this);

    root_layout_->addWidget(clock_label_);
    root_layout_->addSpacing(10);
    root_layout_->addWidget(date_label_);
    root_layout_->addSpacing(40);

    search_input_ = new QLineEdit(this);
    search_input_->setFocusPolicy(Qt::ClickFocus);
    search_input_->setPlaceholderText(tr("Search applications"));
    search_input_->setAccessibleName(tr("Search applications"));
    search_input_->setStyleSheet(shell::theme::search_field_style());
    QPalette search_pal = search_input_->palette();
    search_pal.setColor(QPalette::PlaceholderText, QColor(195, 234, 241, 160));
    search_input_->setPalette(search_pal);
    search_input_->addAction(shell::gfx::glyph_icon(shell::layout::SEARCH_GLYPH, 18, shell::theme::TEXT_SECONDARY),
                             QLineEdit::LeadingPosition);
    clear_action_ = search_input_->addAction(
        shell::gfx::glyph_icon(shell::layout::CLEAR_GLYPH, 16, shell::theme::TEXT_SECONDARY), QLineEdit::TrailingPosition);
    clear_action_->setVisible(false);
    connect(clear_action_, &QAction::triggered, search_input_, &QLineEdit::clear);
    connect(search_input_, &QLineEdit::textChanged, this, [this](const QString &text) {
        clear_action_->setVisible(!text.isEmpty());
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
    search_row->setContentsMargins(24, 0, 24, 0);
    search_row->addStretch(1);
    search_row->addWidget(search_input_, 12);
    search_row->addStretch(1);
    root_layout_->addLayout(search_row);
    root_layout_->addSpacing(18);

    scroll_area_ = new QScrollArea(this);
    scroll_area_->setFrameShape(QFrame::NoFrame);
    scroll_area_->setWidgetResizable(true);
    scroll_area_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll_area_->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll_area_->setAutoFillBackground(false);
    scroll_area_->viewport()->setAutoFillBackground(false);

    grid_container_ = new QWidget(scroll_area_);
    grid_container_->setAutoFillBackground(false);
    grid_layout_ = new QGridLayout(grid_container_);
    grid_layout_->setContentsMargins(14, 4, 14, 48);
    grid_layout_->setHorizontalSpacing(0);
    grid_layout_->setVerticalSpacing(10);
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
    empty_label_->setPalette(date_pal);
    QFont empty_font = font();
    empty_font.setPixelSize(15);
    empty_label_->setFont(empty_font);
    empty_label_->hide();
    root_layout_->addWidget(empty_label_, 1);

    toast_label_ = new QLabel(this);
    toast_label_->setAlignment(Qt::AlignCenter);
    toast_label_->setStyleSheet(QStringLiteral(
        "QLabel { background: rgba(8,18,19,225); color: #EDF5F7;"
        " border: 1px solid rgba(195,234,241,50); border-radius: 18px;"
        " padding: 9px 18px; font-size: 14px; }"));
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
    clock_timer_.setInterval(2000);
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
    while (QLayoutItem *item = grid_layout_->takeAt(0))
        delete item;
    const std::string query = search_input_->text().toStdString();
    int visible_count = 0;
    for (AppIconButton *btn : icons_) {
        if (shell::text::matches(query, btn->app().search_fields())) {
            grid_layout_->addWidget(btn, visible_count / columns_, visible_count % columns_,
                                    Qt::AlignHCenter | Qt::AlignTop);
            btn->show();
            ++visible_count;
        } else {
            btn->hide();
        }
    }
    empty_label_->setText(icons_.empty()
                              ? tr("No installed applications found")
                              : tr("No applications match “%1”").arg(search_input_->text().trimmed()));
    empty_label_->setVisible(visible_count == 0);
    scroll_area_->setVisible(visible_count > 0);
}

void HomeScreen::update_clock()
{
    const QDateTime now = QDateTime::currentDateTime();
    const QString time_str = QString::fromStdString(shell::text::format_time(now.time().hour(), now.time().minute()));
    if (clock_label_->text() != time_str)
        clock_label_->setText(time_str);
    const QDate date = now.date();
    const QString date_str = QString::fromStdString(
        shell::text::format_date(date.dayOfWeek(), date.day(), date.month(), shell::i18n::is_turkish_locale()));
    if (date_label_->text() != date_str)
        date_label_->setText(date_str);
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
    toast_label_->move((width() - toast_label_->width()) / 2, height() - toast_label_->height() - 72);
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
        const double w = width();
        const double h = height();
        bg.fillRect(rect(), shell::theme::BACKGROUND);

        QRadialGradient glow1(QPointF(0, 0), 1.0);
        glow1.setColorAt(0.0, QColor(0x32, 0x6D, 0x75));
        glow1.setColorAt(0.48, QColor(0x12, 0x29, 0x2C));
        glow1.setColorAt(1.0, shell::theme::BACKGROUND);
        QBrush brush1(glow1);
        QTransform xf1 = QTransform::fromTranslate(0.15 * w, 0);
        xf1.scale(1.2 * w, 0.7 * h);
        brush1.setTransform(xf1);
        bg.fillRect(rect(), brush1);

        QRadialGradient glow2(QPointF(0, 0), 1.0);
        glow2.setColorAt(0.0, QColor(0x1E, 0x4A, 0x50, 110));
        glow2.setColorAt(1.0, QColor(0x1E, 0x4A, 0x50, 0));
        QBrush brush2(glow2);
        QTransform xf2 = QTransform::fromTranslate(0.95 * w, 1.02 * h);
        xf2.scale(0.9 * w, 0.45 * h);
        brush2.setTransform(xf2);
        bg.fillRect(rect(), brush2);
    }
    QPainter painter(this);
    painter.drawPixmap(0, 0, background_cache_);
}

void HomeScreen::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    root_layout_->setContentsMargins(0, std::max(48, height() * 13 / 100), 0, 0);
    adapt_layout();
    if (launch_overlay_->isVisible())
        launch_overlay_->setGeometry(rect());
    if (toast_label_->isVisible())
        toast_label_->move((width() - toast_label_->width()) / 2, height() - toast_label_->height() - 72);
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
    if (event->type() == QEvent::MouseButtonRelease) {
        if (obj == clock_label_) {
            launch_by_id_fragment("org.gnome.clocks");
            return true;
        }
        if (obj == date_label_) {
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
    const int content_width = std::min(width() - 28, static_cast<int>(1100 * scale));
    const int cols = std::clamp(static_cast<int>(content_width / (96 * scale)), 4, 10);
    const int side_margin = std::max(14, (width() - content_width) / 2);

    grid_layout_->setContentsMargins(side_margin, 4, side_margin, static_cast<int>(48 * scale));
    search_input_->setMaximumWidth(static_cast<int>(560 * scale));

    QFont clock_font = clock_label_->font();
    clock_font.setPixelSize(qRound(76 * scale));
    clock_label_->setFont(clock_font);

    QFont date_font = date_label_->font();
    date_font.setPixelSize(qRound(17 * scale));
    date_label_->setFont(date_font);

    if (qFuzzyCompare(scale, ui_scale_) && cols == columns_)
        return;
    ui_scale_ = scale;
    columns_ = cols;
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
