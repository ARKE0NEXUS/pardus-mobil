// MS1.07 Camera service & QR / barcode scanner panel (libcamera + SoftISP -> PipeWire).
// Safe on both unlocked desktop and lock screen quick launch (GL1.03, E21).
#pragma once

#include "core/wifi_model.h"

#include <QWidget>

class QLabel;
class QLineEdit;
class QProcess;
class QPushButton;

class CameraPanel : public QWidget
{
    Q_OBJECT

public:
    explicit CameraPanel(bool locked_mode = false, QWidget *parent = nullptr);
    ~CameraPanel() override;

    void set_locked_mode(bool locked);
    void probe_pipeline();

Q_SIGNALS:
    void back_requested();
    void wifi_qr_connect_requested(const shell::wifi::WifiConnectSpec &spec);

protected:
    void showEvent(QShowEvent *ev) override;

private:
    void evaluate_qr_text(const QString &raw);
    void run_qr_capture();

    bool locked_mode_ = false;
    bool has_camera_ = false;
    bool pipewire_video_ = false;
    int capture_mode_ = 0;  // 0 Photo, 1 Video, 2 QR Scan

    QLabel *pipeline_lbl_ = nullptr;
    QWidget *viewfinder_ = nullptr;
    QPushButton *photo_mode_btn_ = nullptr;
    QPushButton *video_mode_btn_ = nullptr;
    QPushButton *qr_mode_btn_ = nullptr;
    QPushButton *capture_btn_ = nullptr;
    QPushButton *megapixels_btn_ = nullptr;
    QLineEdit *qr_input_ = nullptr;
    QLabel *qr_result_title_ = nullptr;
    QLabel *qr_result_sub_ = nullptr;
    QPushButton *qr_action_btn_ = nullptr;
    QProcess *zbar_proc_ = nullptr;
    QString last_qr_raw_;
    shell::wifi::WifiConnectSpec pending_wifi_;
    int pending_qr_kind_ = 4;  // Text
};
