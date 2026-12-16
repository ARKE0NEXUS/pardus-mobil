#include "shell/notification_popup.h"

#include "common/theme.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QVBoxLayout>

NotificationPopup::NotificationPopup(QWidget *parent) : QWidget(parent)
{
    setWindowTitle(tr("Pardus Mobile notification"));
    setAccessibleName(tr("Notification banner"));
    setAttribute(Qt::WA_TranslucentBackground);
    setMinimumHeight(76);
    setMaximumHeight(200);
    resize(340, 96);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(16, 12, 14, 12);
    root->setSpacing(4);

    auto *top_row = new QHBoxLayout;
    app_label_ = new QLabel(this);
    app_label_->setStyleSheet(QStringLiteral("color: #8FC8D0; font-size: 12px; font-weight: 600;"));
    auto *close_btn = new QPushButton(QStringLiteral("×"), this);
    close_btn->setAccessibleName(tr("Dismiss notification"));
    close_btn->setFixedSize(28, 28);
    close_btn->setStyleSheet(shell::theme::round_close_style(14));
    connect(close_btn, &QPushButton::clicked, this, [this] {
        const std::uint32_t id = active_id_;
        dismiss();
        if (id != 0)
            Q_EMIT closed(id, 2);
    });
    top_row->addWidget(app_label_, 1);
    top_row->addWidget(close_btn);
    root->addLayout(top_row);

    summary_label_ = new QLabel(this);
    summary_label_->setWordWrap(true);
    summary_label_->setStyleSheet(QStringLiteral("color: #EDF5F7; font-size: 15px; font-weight: 600;"));
    root->addWidget(summary_label_);

    body_label_ = new QLabel(this);
    body_label_->setWordWrap(true);
    body_label_->setStyleSheet(QStringLiteral("color: #C3EAF1; font-size: 13px;"));
    root->addWidget(body_label_);

    actions_layout_ = new QHBoxLayout;
    actions_layout_->setSpacing(8);
    root->addLayout(actions_layout_);

    dismiss_timer_.setSingleShot(true);
    connect(&dismiss_timer_, &QTimer::timeout, this, [this] {
        const std::uint32_t id = active_id_;
        dismiss();
        if (id != 0)
            Q_EMIT closed(id, 1);
    });
}

void NotificationPopup::present(const shell::notify::Notification &item, int timeout_ms, bool redact_private)
{
    active_id_ = item.id;
    critical_ = (item.urgency == shell::notify::Urgency::Critical);
    const bool redact = redact_private && !critical_;

    app_label_->setText(QString::fromStdString(item.app_name));
    summary_label_->setText(redact ? tr("New notification") : QString::fromStdString(item.summary));
    const QString body_text = redact ? QString() : QString::fromStdString(item.body);
    body_label_->setText(body_text);
    body_label_->setVisible(!body_text.isEmpty());

    shell::theme::clear_layout(actions_layout_);
    if (!redact) {
        for (const auto &action : item.actions) {
            const QString label = QString::fromStdString(action.label);
            auto *btn = new QPushButton(label, this);
            btn->setAccessibleName(label);
            btn->setMinimumHeight(34);
            btn->setStyleSheet(shell::theme::action_button_style(13));
            const QString key = QString::fromStdString(action.key);
            const std::uint32_t id = item.id;
            connect(btn, &QPushButton::clicked, this, [this, id, key] {
                dismiss();
                Q_EMIT action_invoked(id, key);
            });
            actions_layout_->addWidget(btn);
        }
        if (!item.actions.empty())
            actions_layout_->addStretch(1);
    }

    adjustSize();
    show();
    update();

    dismiss_timer_.stop();
    if (timeout_ms > 0)
        dismiss_timer_.start(timeout_ms);
}

QString NotificationPopup::visible_summary() const
{
    return summary_label_ ? summary_label_->text() : QString();
}

void NotificationPopup::dismiss()
{
    dismiss_timer_.stop();
    active_id_ = 0;
    hide();
}

void NotificationPopup::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const QRectF bounds = QRectF(rect()).adjusted(1.0, 1.0, -1.0, -1.0);
    painter.setBrush(critical_ ? shell::theme::SURFACE_CRITICAL : shell::theme::SURFACE);
    painter.setPen(QPen(critical_ ? shell::theme::DANGER_BORDER : shell::theme::ACCENT_BORDER, 1.4));
    painter.drawRoundedRect(bounds, 18.0, 18.0);
}

void NotificationPopup::mouseReleaseEvent(QMouseEvent *ev)
{
    QWidget::mouseReleaseEvent(ev);
    if (ev->button() == Qt::LeftButton)
        Q_EMIT drawer_requested();
}
