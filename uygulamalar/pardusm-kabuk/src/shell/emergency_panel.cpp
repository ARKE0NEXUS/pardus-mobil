#include "shell/emergency_panel.h"

#include "common/log.h"
#include "common/theme.h"
#include "core/emergency_info.h"

#include <QLabel>
#include <QProcess>
#include <QPushButton>
#include <QStringList>
#include <QVBoxLayout>

EmergencyPanel::EmergencyPanel(QWidget *parent) : QFrame(parent)
{
    setMaximumWidth(380);
    setStyleSheet(shell::theme::emergency_box_style());

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(18, 16, 18, 16);
    layout->setSpacing(10);

    auto *title = new QLabel(tr("Emergency & Medical Info"), this);
    title->setAlignment(Qt::AlignHCenter);
    title->setStyleSheet(QStringLiteral("color: #F29C8F; font-size: 16px; font-weight: 600; border: none;"));
    layout->addWidget(title);

    info_label_ = new QLabel(this);
    info_label_->setWordWrap(true);
    info_label_->setStyleSheet(QStringLiteral("color: #EDF5F7; font-size: 13px; border: none;"));
    layout->addWidget(info_label_);

    dial_button_ = new QPushButton(tr("Call 112 Emergency"), this);
    dial_button_->setAccessibleName(tr("Call 112 Emergency"));
    dial_button_->setFocusPolicy(Qt::NoFocus);
    dial_button_->setMinimumHeight(48);
    dial_button_->setStyleSheet(shell::theme::danger_button_style());
    connect(dial_button_, &QPushButton::clicked, this, &EmergencyPanel::handle_112_press);
    layout->addWidget(dial_button_);

    auto *back_button = new QPushButton(tr("Back to lock screen"), this);
    back_button->setAccessibleName(tr("Back to lock screen"));
    back_button->setFocusPolicy(Qt::NoFocus);
    back_button->setMinimumHeight(48);
    back_button->setStyleSheet(shell::theme::secondary_button_style());
    connect(back_button, &QPushButton::clicked, this, &EmergencyPanel::close_requested);
    layout->addWidget(back_button);
}

void EmergencyPanel::refresh()
{
    awaiting_confirm_ = false;
    dial_button_->setText(tr("Call 112 Emergency"));

    const shell::emergency::EmergencyInfo info =
        shell::emergency::read_from_file(shell::emergency::default_config_path());
    if (info.is_empty()) {
        info_label_->setText(
            tr("No medical info configured.\n"
               "After unlocking, you can add blood type, allergies, medications, and emergency contacts in "
               "~/.config/pardusm/emergency-info.conf."));
        return;
    }

    QStringList lines;
    if (!info.full_name.empty())
        lines << tr("Name: %1").arg(QString::fromStdString(info.full_name));
    if (!info.blood_type.empty())
        lines << tr("Blood type: %1").arg(QString::fromStdString(info.blood_type));
    if (!info.allergies.empty())
        lines << tr("Allergies: %1").arg(QString::fromStdString(info.allergies));
    if (!info.medications.empty())
        lines << tr("Medications: %1").arg(QString::fromStdString(info.medications));
    if (!info.notes.empty())
        lines << tr("Notes: %1").arg(QString::fromStdString(info.notes));
    for (const auto &[cname, phone] : info.contacts) {
        lines << tr("Emergency contact: %1 (%2)").arg(QString::fromStdString(cname), QString::fromStdString(phone));
    }
    info_label_->setText(lines.join(QStringLiteral("\n")));
}

void EmergencyPanel::handle_112_press()
{
    if (!awaiting_confirm_) {
        awaiting_confirm_ = true;
        dial_button_->setText(tr("Confirm: dial 112 now"));
        return;
    }
    awaiting_confirm_ = false;
    dial_button_->setText(tr("Call 112 Emergency"));
    if (shell::emergency::is_emergency_number("112")) {
        shell::log_line(QStringLiteral("PARDUSM-LOCK emergency call requested: 112"));
        QProcess::startDetached(QStringLiteral("gnome-calls"), {QStringLiteral("--dial"), QStringLiteral("112")});
    }
}
