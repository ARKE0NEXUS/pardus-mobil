// Home screen application icon button: squircle backdrop, vector/theme glyph, and label.
// Compresses with damped spring physics on press and staggers in on startup.
#pragma once

#include "core/desktop_entry.h"
#include "core/spring.h"

#include <QAbstractButton>
#include <QElapsedTimer>
#include <QIcon>
#include <QTimer>

class QPainter;

class AppIconButton : public QAbstractButton
{
    Q_OBJECT

public:
    static constexpr int TILE_SIZE = 62;     // Logical px at 1x phone scale
    static constexpr int SHADOW_PAD = 12;    // Shadow padding in cached pixmap

    explicit AppIconButton(shell::desktop::AppEntry app, QWidget *parent = nullptr);

    const shell::desktop::AppEntry &app() const { return app_; }
    QColor accent_color() const { return accent_; }
    QSize sizeHint() const override;
    QRectF tile_rect() const;
    // Borderless tile face rendered at `dpr` (used during app launch transition overlay).
    QPixmap render_face(qreal dpr) const;
    void animate_entrance(int delay_ms);
    void set_scale_factor(double factor);
    double scale_factor() const { return ui_scale_; }
    void set_show_label(bool show);
    bool show_label() const { return show_label_; }

protected:
    void paintEvent(QPaintEvent *) override;

private:
    QPixmap cached_tile(qreal dpr) const;
    void start_animation();
    void step_animation();

    shell::desktop::AppEntry app_;
    QString title_;
    QColor accent_;
    bool symbolic_theme_ = false;
    bool show_label_ = true;
    QIcon theme_icon_;
    mutable QPixmap cache_;
    mutable qreal cache_dpr_ = 0.0;
    double ui_scale_ = 1.0;

    shell::core::Spring spring_;
    shell::core::Spring fade_spring_{220.0, 1.0};
    shell::core::SpringValue anim_scale_{1.0, 1.0};
    shell::core::SpringValue anim_opacity_{1.0, 1.0};
    QTimer timer_;
    QElapsedTimer clock_;
};
