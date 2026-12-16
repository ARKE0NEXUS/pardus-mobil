// Centralized design tokens and reusable Qt Widgets stylesheets (K6.04 theme foundation).
#pragma once

#include <QColor>
#include <QLayout>
#include <QLayoutItem>
#include <QString>
#include <QWidget>

namespace shell::theme {

// --- Color tokens (petrol teal dark palette) ---
inline const QColor BACKGROUND{0x08, 0x12, 0x13};
inline const QColor SURFACE{0x10, 0x26, 0x29, 240};
inline const QColor SURFACE_CRITICAL{0x3B, 0x16, 0x18, 244};
inline const QColor TEXT_PRIMARY{0xED, 0xF5, 0xF7};
inline const QColor TEXT_SECONDARY{0xC3, 0xEA, 0xF1};
inline const QColor TEXT_MUTED{0x8F, 0xC8, 0xD0};
inline const QColor ACCENT{0x4D, 0xA6, 0xB2};
inline const QColor ACCENT_BORDER{0x4D, 0xA6, 0xB2, 160};
inline const QColor DANGER{0xE5, 0x6B, 0x5D};
inline const QColor DANGER_BORDER{0xE5, 0x6B, 0x5D, 230};
inline const QColor DANGER_TEXT{0xF2, 0x9C, 0x8F};
inline const QColor DRAWER_SCRIM{0x08, 0x12, 0x13, 232};
inline const QColor PANEL_SCRIM{0x08, 0x12, 0x13, 150};

// --- Reusable Qt Widgets QSS builders ---

inline QString quick_tile_style(bool active)
{
    if (active) {
        return QStringLiteral(
            "QPushButton { color: #081213; background: #4DA6B2; border: none; border-radius: 14px;"
            " font-size: 13px; font-weight: 600; padding: 6px; }");
    }
    return QStringLiteral(
        "QPushButton { color: #EDF5F7; background: rgba(195,234,241,24);"
        " border: 1px solid rgba(195,234,241,50); border-radius: 14px;"
        " font-size: 13px; font-weight: 500; padding: 6px; }"
        "QPushButton:disabled { color: rgba(237,245,247,80); }");
}

inline QString slider_style()
{
    return QStringLiteral(
        "QSlider::groove:horizontal { height: 8px; background: rgba(195,234,241,45); border-radius: 4px; }"
        "QSlider::sub-page:horizontal { background: #4DA6B2; border-radius: 4px; }"
        "QSlider::handle:horizontal { width: 22px; height: 22px; margin: -7px 0; border-radius: 11px;"
        " background: #EDF5F7; }");
}

inline QString round_close_style(int radius_px = 14)
{
    return QStringLiteral(
               "QPushButton { color: #EDF5F7; background: rgba(255,255,255,20); border: none;"
               " border-radius: %1px; font-size: 16px; }"
               "QPushButton:pressed { background: rgba(255,255,255,48); }")
        .arg(radius_px);
}

inline QString secondary_button_style(int font_px = 14)
{
    return QStringLiteral(
               "QPushButton { color: #EDF5F7; background: rgba(255,255,255,24); border: none;"
               " border-radius: 14px; padding: 6px 16px; font-size: %1px; }"
               "QPushButton:pressed { background: rgba(255,255,255,48); }")
        .arg(font_px);
}

inline QString primary_button_style(int font_px = 14)
{
    return QStringLiteral(
               "QPushButton { color: #081213; background: #4DA6B2; border: none;"
               " border-radius: 14px; padding: 8px 20px; font-size: %1px; font-weight: 600; }")
        .arg(font_px);
}

inline QString action_button_style(int font_px = 13)
{
    return QStringLiteral(
               "QPushButton { color: #EDF5F7; background: rgba(77,166,178,70);"
               " border: 1px solid rgba(77,166,178,150); border-radius: 10px;"
               " padding: 4px 12px; font-size: %1px; }")
        .arg(font_px);
}

inline QString danger_button_style()
{
    return QStringLiteral(
        "QPushButton { color: #EDF5F7; background: #B5473F; border: none; border-radius: 14px;"
        " font-size: 15px; font-weight: 600; padding: 6px 14px; }"
        "QPushButton:pressed { background: #963730; }");
}

inline QString danger_pill_style()
{
    return QStringLiteral(
        "QPushButton { color: #F29C8F; background: rgba(229,107,93,34);"
        " border: 1px solid rgba(229,107,93,110); border-radius: 14px;"
        " padding: 4px 14px; font-size: 13px; font-weight: 600; }");
}

inline QString notification_card_style(bool critical)
{
    if (critical) {
        return QStringLiteral(
            "QFrame { background: rgba(59,22,24,230); border: 1px solid rgba(229,107,93,180);"
            " border-radius: 16px; }");
    }
    return QStringLiteral(
        "QFrame { background: rgba(18,41,44,225); border: 1px solid rgba(77,166,178,100);"
        " border-radius: 16px; }");
}

inline QString emergency_box_style()
{
    return QStringLiteral(
        "QFrame { background: rgba(16,36,39,235); border: 1px solid rgba(229,107,93,160);"
        " border-radius: 18px; }");
}

inline QString password_field_style()
{
    return QStringLiteral(
        "QLineEdit { min-height: 46px; border-radius: 24px; padding: 0 18px;"
        " border: 1px solid rgba(77,166,178,210); background: rgba(8,18,19,170);"
        " color: #EDF5F7; font-size: 17px; }");
}

inline QString search_field_style()
{
    return QStringLiteral(
        "QLineEdit { min-height: 46px; border-radius: 24px; padding: 0 10px;"
        " border: 1px solid rgba(195,234,241,56); background: rgba(8,18,19,115);"
        " color: #C3EAF1; font-size: 15px; selection-background-color: #4DA6B2; }"
        "QLineEdit:focus { border: 1px solid rgba(77,166,178,210); background: rgba(8,18,19,170); }");
}

// Safely deletes all child widgets and layout items from `layout`.
inline void clear_layout(QLayout *layout)
{
    if (!layout)
        return;
    while (QLayoutItem *item = layout->takeAt(0)) {
        if (QWidget *widget = item->widget())
            widget->deleteLater();
        delete item;
    }
}

}  // namespace shell::theme
