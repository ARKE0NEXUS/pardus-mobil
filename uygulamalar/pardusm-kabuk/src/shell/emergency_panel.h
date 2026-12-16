// Lock-screen Emergency (112) and Medical Info panel (K2.05, SY3.05).
// Displays user medical info (blood type, allergies, medications, ICE contacts) without
// unlocking, and guards 112 calling with a two-tap confirmation step.
#pragma once

#include <QFrame>

class QLabel;
class QPushButton;

class EmergencyPanel : public QFrame
{
    Q_OBJECT

public:
    explicit EmergencyPanel(QWidget *parent = nullptr);

    // Reloads ~/.config/pardusm/emergency-info.conf (with legacy fallback) and resets dial confirm.
    void refresh();

Q_SIGNALS:
    void close_requested();

private:
    void handle_112_press();

    QLabel *info_label_ = nullptr;
    QPushButton *dial_button_ = nullptr;
    bool awaiting_confirm_ = false;
};
