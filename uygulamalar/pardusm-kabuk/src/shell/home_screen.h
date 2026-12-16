// Home screen surface: clock, date, application search, adaptive grid, and D-Bus layer controller.
#pragma once

#include "core/spring.h"

#include <QElapsedTimer>
#include <QFileSystemWatcher>
#include <QPixmap>
#include <QTimer>
#include <QWidget>

#include <cstdint>
#include <vector>

class AppIconButton;
class QAction;
class QFrame;
class QGridLayout;
class QHBoxLayout;
class QLabel;
class QLineEdit;
class QScrollArea;
class QVBoxLayout;
class ToplevelTracker;

// Full-screen zoom transition expanding from a tapped app icon.
class LaunchOverlay : public QWidget
{
public:
    explicit LaunchOverlay(QWidget *parent);
    void start(const QRectF &origin, const QColor &accent, const QPixmap &face);

protected:
    void paintEvent(QPaintEvent *) override;

private:
    void step_animation();

    QRectF origin_;
    QColor accent_;
    QPixmap face_;
    shell::core::Spring spring_{300.0, 0.9};
    shell::core::Spring fade_spring_{120.0, 1.0};
    shell::core::SpringValue progress_;
    shell::core::SpringValue opacity_;
    bool fading_out_ = false;
    QTimer anim_timer_;
    QTimer hold_timer_;
    QElapsedTimer clock_;
};

class HomeScreen : public QWidget
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "tr.org.pardus.mobil.Kabuk")

public:
    explicit HomeScreen(ToplevelTracker *tracker, QWidget *parent = nullptr);
    void set_layer_shell(bool enabled) { layer_shell_ = enabled; }

public Q_SLOTS:
    // D-Bus slots preserved under external compatibility names for navigation bar / scripts.
    Q_SCRIPTABLE void AnaEkranaDon();
    Q_SCRIPTABLE void UygulamayaDon();

protected:
    void paintEvent(QPaintEvent *) override;
    void resizeEvent(QResizeEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    bool eventFilter(QObject *obj, QEvent *event) override;

private:
    void reload_apps(bool animate);
    void relayout_grid();
    void update_clock();
    void launch_app(AppIconButton *btn);
    void launch_by_id_fragment(const char *fragment);
    void show_toast(const QString &text);
    void log_ready_status();
    void adapt_layout();
    void sync_layer_from_windows();

    ToplevelTracker *tracker_ = nullptr;
    QVBoxLayout *root_layout_ = nullptr;
    QWidget *widgets_strip_ = nullptr;
    QFrame *calendar_widget_ = nullptr;
    QFrame *watch_widget_ = nullptr;
    QLabel *weekday_label_ = nullptr;
    QLabel *day_num_label_ = nullptr;
    QLabel *month_label_ = nullptr;
    QLineEdit *search_input_ = nullptr;
    QAction *clear_action_ = nullptr;
    QScrollArea *scroll_area_ = nullptr;
    QWidget *grid_container_ = nullptr;
    QGridLayout *grid_layout_ = nullptr;
    QWidget *page_dots_ = nullptr;
    QFrame *dock_frame_ = nullptr;
    QHBoxLayout *dock_layout_ = nullptr;
    QLabel *empty_label_ = nullptr;
    QLabel *toast_label_ = nullptr;
    LaunchOverlay *launch_overlay_ = nullptr;
    std::vector<AppIconButton *> icons_;
    std::vector<std::uint32_t> known_windows_;
    QPixmap background_cache_;
    QFileSystemWatcher dir_watcher_;
    QTimer reload_debounce_;
    QTimer clock_timer_;
    QTimer toast_timer_;
    bool layer_shell_ = false;
    bool raised_above_ = false;
    bool first_show_ = true;
    double ui_scale_ = 1.0;
    int columns_ = 4;
    int rows_per_page_ = 3;
    int page_index_ = 0;
    double swipe_start_x_ = -1.0;
    double swipe_start_y_ = -1.0;
};
