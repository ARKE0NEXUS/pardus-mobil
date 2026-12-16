// Floating top-of-screen notification toast banner (NotificationPopup).
#pragma once

#include "core/notification_store.h"

#include <QTimer>
#include <QWidget>

#include <cstdint>

class QHBoxLayout;
class QLabel;
class QMouseEvent;

class NotificationPopup : public QWidget
{
    Q_OBJECT

public:
    explicit NotificationPopup(QWidget *parent = nullptr);

    void present(const shell::notify::Notification &item, int timeout_ms, bool redact_private = false);
    void dismiss();
    std::uint32_t active_id() const { return active_id_; }
    QString visible_summary() const;

Q_SIGNALS:
    void closed(std::uint32_t id, std::uint32_t reason);
    void action_invoked(std::uint32_t id, const QString &action_key);
    void drawer_requested();

protected:
    void paintEvent(QPaintEvent *) override;
    void mouseReleaseEvent(QMouseEvent *ev) override;

private:
    std::uint32_t active_id_ = 0;
    bool critical_ = false;
    QLabel *app_label_ = nullptr;
    QLabel *summary_label_ = nullptr;
    QLabel *body_label_ = nullptr;
    QHBoxLayout *actions_layout_ = nullptr;
    QTimer dismiss_timer_;
};
