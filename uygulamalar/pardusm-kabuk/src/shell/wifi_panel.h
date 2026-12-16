// MS1.05 Wi-Fi sheet: scanned AP list (WPA2/WPA3-SAE/Open), Hidden SSID, Enterprise
// eduroam (PEAP / EAP-TLS), and Personal Hotspot with live scannable vector QR code.
#pragma once

#include <QWidget>

class WifiManager;
class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QVBoxLayout;

class WifiPanel : public QWidget
{
    Q_OBJECT

public:
    explicit WifiPanel(WifiManager *manager, QWidget *parent = nullptr);
    void focus_hotspot();

Q_SIGNALS:
    void back_requested();

protected:
    void showEvent(QShowEvent *ev) override;

private:
    void rebuild_networks();
    void submit_custom_connection();

    WifiManager *manager_ = nullptr;
    QLabel *status_lbl_ = nullptr;
    QPushButton *power_btn_ = nullptr;
    QPushButton *rescan_btn_ = nullptr;
    QVBoxLayout *net_layout_ = nullptr;

    // Hidden & Enterprise (eduroam PEAP / EAP-TLS) form
    QLineEdit *ssid_edit_ = nullptr;
    QComboBox *sec_combo_ = nullptr;
    QCheckBox *hidden_check_ = nullptr;
    QLineEdit *identity_edit_ = nullptr;
    QLineEdit *anon_edit_ = nullptr;
    QLineEdit *pass_edit_ = nullptr;
    QLineEdit *ca_edit_ = nullptr;
    QLineEdit *cert_edit_ = nullptr;
    QPushButton *connect_custom_btn_ = nullptr;

    // Personal Hotspot & QR Code widget
    QLineEdit *ap_ssid_edit_ = nullptr;
    QLineEdit *ap_pass_edit_ = nullptr;
    QPushButton *ap_toggle_btn_ = nullptr;
    QWidget *qr_widget_ = nullptr;
    QLabel *qr_caption_ = nullptr;
    QString error_msg_;
};
