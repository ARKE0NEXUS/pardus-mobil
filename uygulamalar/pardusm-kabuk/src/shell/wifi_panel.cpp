#include "shell/wifi_panel.h"

#include "common/theme.h"
#include "core/wifi_model.h"
#include "platform/wifi_manager.h"

#include <QCheckBox>
#include <QComboBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

#include <algorithm>

namespace {

class QrCodeCanvas : public QWidget
{
public:
    explicit QrCodeCanvas(QWidget *parent = nullptr) : QWidget(parent)
    {
        setFixedSize(164, 164);
    }

    void set_payload(const std::string &payload)
    {
        matrix_ = shell::wifi::encode_qr_code(payload);
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(QPen(QColor(19, 34, 43, 18), 1.0));
        p.setBrush(Qt::white);
        p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 16.0, 16.0);

        if (matrix_.size <= 0)
            return;
        const double pad = 14.0;
        const double side = std::min(width(), height()) - 2.0 * pad;
        const double cell = side / static_cast<double>(matrix_.size);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0x0F, 0x17, 0x2A));
        for (int y = 0; y < matrix_.size; ++y) {
            for (int x = 0; x < matrix_.size; ++x) {
                if (matrix_.at(x, y))
                    p.drawRect(QRectF(pad + x * cell, pad + y * cell, cell + 0.15, cell + 0.15));
            }
        }
    }

private:
    shell::wifi::QrMatrix matrix_;
};

QFrame *make_card(QWidget *parent)
{
    auto *card = new QFrame(parent);
    card->setObjectName(QStringLiteral("wifiCard"));
    card->setStyleSheet(QStringLiteral(
        "QFrame#wifiCard { background: #FFFFFF; border: 1px solid rgba(19,34,43,12); border-radius: 20px; }"));
    return card;
}

const char *INPUT_STYLE =
    "QLineEdit { color: #0F172A; background: #F1F4F7; border: 1px solid rgba(19,34,43,16);"
    " border-radius: 12px; padding: 6px 10px; font-size: 13px; }"
    "QLineEdit:focus { border: 1.5px solid #007AFF; background: #FFFFFF; }";

}  // namespace

WifiPanel::WifiPanel(WifiManager *manager, QWidget *parent) : QWidget(parent), manager_(manager)
{
    setAccessibleName(tr("Wi-Fi and Hotspot settings"));
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(10);

    auto *nav = new QHBoxLayout;
    auto *back_btn = new QPushButton(tr("‹ Back"), this);
    back_btn->setAccessibleName(tr("Back to quick settings"));
    back_btn->setCursor(Qt::PointingHandCursor);
    back_btn->setStyleSheet(QStringLiteral(
        "QPushButton { color: #007AFF; background: transparent; border: none;"
        " padding: 4px 2px; font-size: 14px; font-weight: 600; }"));
    connect(back_btn, &QPushButton::clicked, this, &WifiPanel::back_requested);
    nav->addWidget(back_btn);
    nav->addStretch(1);
    root->addLayout(nav);

    auto *hdr = new QHBoxLayout;
    auto *title = new QLabel(tr("Wi-Fi"), this);
    title->setStyleSheet(QStringLiteral("color: #0F172A; font-size: 26px; font-weight: 700;"));
    power_btn_ = new QPushButton(this);
    power_btn_->setMinimumHeight(34);
    power_btn_->setMinimumWidth(82);
    power_btn_->setAccessibleName(tr("Toggle Wi-Fi"));
    connect(power_btn_, &QPushButton::clicked, this, [this] { manager_->set_enabled(!manager_->enabled()); });
    hdr->addWidget(title, 1);
    hdr->addWidget(power_btn_);
    root->addLayout(hdr);

    auto *scroll = new QScrollArea(this);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setAutoFillBackground(false);
    scroll->viewport()->setAutoFillBackground(false);
    scroll->setStyleSheet(QStringLiteral("QScrollArea { background: transparent; border: none; }"));
    scroll->viewport()->setStyleSheet(QStringLiteral("background: transparent;"));

    auto *body = new QWidget(scroll);
    auto *col = new QVBoxLayout(body);
    col->setContentsMargins(0, 2, 0, 14);
    col->setSpacing(12);

    // 1. Nearby Networks Card
    auto *net_card = make_card(body);
    auto *net_box = new QVBoxLayout(net_card);
    net_box->setContentsMargins(14, 12, 14, 12);
    net_box->setSpacing(8);

    auto *net_hdr = new QHBoxLayout;
    status_lbl_ = new QLabel(net_card);
    status_lbl_->setStyleSheet(QStringLiteral("color: #475569; font-size: 13px; font-weight: 600; border: none;"));
    rescan_btn_ = new QPushButton(tr("Scan"), net_card);
    rescan_btn_->setAccessibleName(tr("Scan Wi-Fi networks"));
    rescan_btn_->setMinimumHeight(30);
    rescan_btn_->setStyleSheet(shell::theme::action_button_style(12));
    connect(rescan_btn_, &QPushButton::clicked, this, [this] {
        error_msg_.clear();
        manager_->refresh();
    });
    net_hdr->addWidget(status_lbl_, 1);
    net_hdr->addWidget(rescan_btn_);
    net_box->addLayout(net_hdr);

    net_layout_ = new QVBoxLayout;
    net_layout_->setSpacing(6);
    net_box->addLayout(net_layout_);
    col->addWidget(net_card);

    // 2. Hidden SSID, WPA3-SAE & Enterprise (eduroam / MEB PEAP / EAP-TLS) Card
    auto *adv_card = make_card(body);
    auto *adv_box = new QVBoxLayout(adv_card);
    adv_box->setContentsMargins(14, 12, 14, 12);
    adv_box->setSpacing(8);
    auto *adv_hdr = new QLabel(tr("Hidden network & Enterprise (eduroam)"), adv_card);
    adv_hdr->setStyleSheet(QStringLiteral("color: #0F172A; font-size: 14.5px; font-weight: 600; border: none;"));
    adv_box->addWidget(adv_hdr);

    ssid_edit_ = new QLineEdit(adv_card);
    ssid_edit_->setPlaceholderText(tr("Network SSID (e.g. eduroam)"));
    ssid_edit_->setAccessibleName(tr("Network SSID"));
    ssid_edit_->setStyleSheet(QString::fromLatin1(INPUT_STYLE));
    adv_box->addWidget(ssid_edit_);

    auto *sec_row = new QHBoxLayout;
    sec_combo_ = new QComboBox(adv_card);
    sec_combo_->setAccessibleName(tr("Wi-Fi security type"));
    sec_combo_->setMinimumHeight(34);
    sec_combo_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    sec_combo_->setMinimumContentsLength(10);
    sec_combo_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    sec_combo_->setStyleSheet(QStringLiteral(
        "QComboBox { color: #0F172A; background: #F1F4F7; border: 1px solid rgba(15,23,42,16);"
        " border-radius: 12px; padding: 4px 12px; font-size: 13px; font-weight: 500; }"
        "QComboBox::drop-down { border: none; width: 22px; }"
        "QComboBox QAbstractItemView { color: #0F172A; background: #FFFFFF; border: 1px solid rgba(15,23,42,20);"
        " selection-background-color: #E5F1FF; selection-color: #007AFF; }"));
    sec_combo_->addItem(QStringLiteral("WPA2-PSK"), static_cast<int>(shell::wifi::WifiSecurity::WpaPsk));
    sec_combo_->addItem(QStringLiteral("WPA3-SAE"), static_cast<int>(shell::wifi::WifiSecurity::Wpa3Sae));
    sec_combo_->addItem(tr("Enterprise · PEAP (eduroam)"), static_cast<int>(shell::wifi::WifiSecurity::EnterprisePeap));
    sec_combo_->addItem(tr("Enterprise · EAP-TLS"), static_cast<int>(shell::wifi::WifiSecurity::EnterpriseTls));
    sec_combo_->addItem(tr("Open"), static_cast<int>(shell::wifi::WifiSecurity::Open));
    hidden_check_ = new QCheckBox(tr("Hidden SSID"), adv_card);
    hidden_check_->setAccessibleName(tr("Hidden SSID"));
    hidden_check_->setStyleSheet(QStringLiteral(
        "QCheckBox { color: #0F172A; font-size: 13px; font-weight: 500; spacing: 6px; border: none; }"
        "QCheckBox::indicator { width: 18px; height: 18px; border-radius: 5px;"
        " border: 1.5px solid rgba(15,23,42,60); background: #FFFFFF; }"
        "QCheckBox::indicator:checked { background: #007AFF; border-color: #007AFF; }"));
    sec_row->addWidget(sec_combo_, 1);
    sec_row->addWidget(hidden_check_);
    adv_box->addLayout(sec_row);

    identity_edit_ = new QLineEdit(adv_card);
    identity_edit_->setPlaceholderText(tr("Identity (user@university.edu.tr)"));
    identity_edit_->setAccessibleName(tr("Enterprise identity"));
    identity_edit_->setStyleSheet(QString::fromLatin1(INPUT_STYLE));
    anon_edit_ = new QLineEdit(adv_card);
    anon_edit_->setPlaceholderText(tr("Anonymous identity (optional)"));
    anon_edit_->setAccessibleName(tr("Anonymous identity"));
    anon_edit_->setStyleSheet(QString::fromLatin1(INPUT_STYLE));
    pass_edit_ = new QLineEdit(adv_card);
    pass_edit_->setEchoMode(QLineEdit::Password);
    pass_edit_->setPlaceholderText(tr("Passphrase / password"));
    pass_edit_->setAccessibleName(tr("Wi-Fi password"));
    pass_edit_->setStyleSheet(QString::fromLatin1(INPUT_STYLE));
    ca_edit_ = new QLineEdit(adv_card);
    ca_edit_->setPlaceholderText(tr("CA certificate path (optional)"));
    ca_edit_->setAccessibleName(tr("CA certificate path"));
    ca_edit_->setStyleSheet(QString::fromLatin1(INPUT_STYLE));
    cert_edit_ = new QLineEdit(adv_card);
    cert_edit_->setPlaceholderText(tr("Client cert & key path (EAP-TLS)"));
    cert_edit_->setAccessibleName(tr("Client certificate path"));
    cert_edit_->setStyleSheet(QString::fromLatin1(INPUT_STYLE));

    adv_box->addWidget(identity_edit_);
    adv_box->addWidget(anon_edit_);
    adv_box->addWidget(pass_edit_);
    adv_box->addWidget(ca_edit_);
    adv_box->addWidget(cert_edit_);

    const auto sync_sec_fields = [this] {
        const auto sec = static_cast<shell::wifi::WifiSecurity>(sec_combo_->currentData().toInt());
        const bool eap = (sec == shell::wifi::WifiSecurity::EnterprisePeap
                          || sec == shell::wifi::WifiSecurity::EnterpriseTls);
        const bool tls = (sec == shell::wifi::WifiSecurity::EnterpriseTls);
        identity_edit_->setVisible(eap);
        anon_edit_->setVisible(sec == shell::wifi::WifiSecurity::EnterprisePeap);
        ca_edit_->setVisible(eap);
        cert_edit_->setVisible(tls);
        pass_edit_->setVisible(sec != shell::wifi::WifiSecurity::Open);
    };
    connect(sec_combo_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, sync_sec_fields);
    sync_sec_fields();

    connect_custom_btn_ = new QPushButton(tr("Connect network"), adv_card);
    connect_custom_btn_->setAccessibleName(tr("Connect configured Wi-Fi network"));
    connect_custom_btn_->setMinimumHeight(40);
    connect_custom_btn_->setStyleSheet(shell::theme::primary_button_style(13));
    connect(connect_custom_btn_, &QPushButton::clicked, this, &WifiPanel::submit_custom_connection);
    adv_box->addWidget(connect_custom_btn_);
    col->addWidget(adv_card);

    // 3. Personal Hotspot & Scannable QR Code Card
    auto *ap_card = make_card(body);
    auto *ap_box = new QVBoxLayout(ap_card);
    ap_box->setContentsMargins(14, 12, 14, 14);
    ap_box->setSpacing(8);

    auto *ap_hdr = new QHBoxLayout;
    auto *ap_lbl = new QLabel(tr("Personal hotspot & QR join"), ap_card);
    ap_lbl->setStyleSheet(QStringLiteral("color: #0F172A; font-size: 14.5px; font-weight: 600; border: none;"));
    ap_toggle_btn_ = new QPushButton(tr("Turn on"), ap_card);
    ap_toggle_btn_->setAccessibleName(tr("Toggle personal hotspot"));
    ap_toggle_btn_->setMinimumHeight(34);
    ap_toggle_btn_->setStyleSheet(shell::theme::quick_tile_style(false));
    ap_hdr->addWidget(ap_lbl, 1);
    ap_hdr->addWidget(ap_toggle_btn_);
    ap_box->addLayout(ap_hdr);

    ap_ssid_edit_ = new QLineEdit(manager_->hotspot_ssid(), ap_card);
    ap_ssid_edit_->setAccessibleName(tr("Hotspot name"));
    ap_ssid_edit_->setStyleSheet(QString::fromLatin1(INPUT_STYLE));
    ap_pass_edit_ = new QLineEdit(manager_->hotspot_password(), ap_card);
    ap_pass_edit_->setAccessibleName(tr("Hotspot passphrase"));
    ap_pass_edit_->setStyleSheet(QString::fromLatin1(INPUT_STYLE));
    ap_box->addWidget(ap_ssid_edit_);
    ap_box->addWidget(ap_pass_edit_);

    auto *qr_canvas = new QrCodeCanvas(ap_card);
    qr_widget_ = qr_canvas;
    qr_caption_ = new QLabel(ap_card);
    qr_caption_->setAlignment(Qt::AlignHCenter);
    qr_caption_->setWordWrap(true);
    qr_caption_->setStyleSheet(QStringLiteral("color: #64748B; font-size: 12px; border: none;"));

    const auto refresh_qr = [this, qr_canvas] {
        const std::string payload = shell::wifi::build_hotspot_qr_payload(
            ap_ssid_edit_->text().trimmed().toStdString(), ap_pass_edit_->text().toStdString(), false);
        qr_canvas->set_payload(payload);
        qr_caption_->setText(tr("Scan camera QR to join \"%1\"").arg(ap_ssid_edit_->text().trimmed()));
    };
    connect(ap_ssid_edit_, &QLineEdit::textChanged, this, refresh_qr);
    connect(ap_pass_edit_, &QLineEdit::textChanged, this, refresh_qr);
    connect(ap_toggle_btn_, &QPushButton::clicked, this, [this] {
        if (manager_->hotspot_active())
            manager_->stop_hotspot();
        else
            manager_->start_hotspot(ap_ssid_edit_->text(), ap_pass_edit_->text());
    });
    refresh_qr();

    ap_box->addWidget(qr_widget_, 0, Qt::AlignHCenter);
    ap_box->addWidget(qr_caption_);
    col->addWidget(ap_card);
    col->addStretch(1);

    scroll->setWidget(body);
    root->addWidget(scroll, 1);

    connect(manager_, &WifiManager::state_changed, this, &WifiPanel::rebuild_networks);
    connect(manager_, &WifiManager::operation_failed, this, [this](const QString &err) {
        error_msg_ = err;
        rebuild_networks();
    });
    rebuild_networks();
}

void WifiPanel::focus_hotspot()
{
    ap_ssid_edit_->setFocus();
}

void WifiPanel::submit_custom_connection()
{
    shell::wifi::WifiConnectSpec spec;
    spec.ssid = ssid_edit_->text().trimmed().toStdString();
    spec.security = static_cast<shell::wifi::WifiSecurity>(sec_combo_->currentData().toInt());
    spec.hidden = hidden_check_->isChecked();
    spec.psk = pass_edit_->text().toStdString();
    spec.identity = identity_edit_->text().trimmed().toStdString();
    spec.anonymous_identity = anon_edit_->text().trimmed().toStdString();
    spec.ca_cert_path = ca_edit_->text().trimmed().toStdString();
    spec.client_cert_path = cert_edit_->text().trimmed().toStdString();
    spec.private_key_path = cert_edit_->text().trimmed().toStdString();
    error_msg_.clear();
    manager_->connect_network(spec);
}

void WifiPanel::rebuild_networks()
{
    const bool enabled = manager_->enabled();
    const bool locked = manager_->locked();
    power_btn_->setEnabled(!locked);
    power_btn_->setText(enabled ? tr("On") : tr("Off"));
    power_btn_->setStyleSheet(shell::theme::quick_tile_style(enabled));
    rescan_btn_->setEnabled(enabled && !locked && !manager_->scanning());
    connect_custom_btn_->setEnabled(!locked);
    ap_toggle_btn_->setEnabled(!locked);
    ap_toggle_btn_->setText(manager_->hotspot_active() ? tr("Turn off") : tr("Turn on"));
    ap_toggle_btn_->setStyleSheet(shell::theme::quick_tile_style(manager_->hotspot_active()));

    QString status = !enabled
                         ? tr("Wi-Fi is turned off.")
                         : (!manager_->active_ssid().isEmpty()
                                ? tr("Connected: %1").arg(manager_->active_ssid())
                                : (manager_->scanning() ? tr("Scanning for Wi-Fi networks…")
                                                        : tr("Tap a network or configure enterprise login below.")));
    if (!error_msg_.isEmpty())
        status = error_msg_ + QStringLiteral("\n") + status;
    status_lbl_->setText(status);

    shell::theme::clear_layout(net_layout_);
    const auto &nets = manager_->networks();
    if (!enabled || nets.empty()) {
        auto *empty = new QLabel(manager_->has_hardware()
                                     ? tr("No nearby Wi-Fi networks detected yet.")
                                     : tr("No hardware Wi-Fi adapter present; Hotspot & profiles remain ready."),
                                 this);
        empty->setWordWrap(true);
        empty->setStyleSheet(QStringLiteral("color: #64748B; font-size: 12.5px; border: none;"));
        net_layout_->addWidget(empty);
        return;
    }

    for (const auto &net : nets) {
        auto *row = new QHBoxLayout;
        row->setSpacing(8);
        auto *info = new QVBoxLayout;
        info->setSpacing(1);
        const QString qssid = QString::fromStdString(net.ssid);
        auto *name = new QLabel(net.active ? tr("✓ %1").arg(qssid) : qssid, this);
        name->setStyleSheet(net.active
                                ? QStringLiteral("color: #007AFF; font-size: 14px; font-weight: 700; border: none;")
                                : QStringLiteral("color: #0F172A; font-size: 14px; font-weight: 500; border: none;"));
        const QString band = net.frequency_mhz >= 5000 ? QStringLiteral("5 GHz") : QStringLiteral("2.4 GHz");
        auto *sub = new QLabel(QStringLiteral("%1% · %2 · %3")
                                   .arg(net.signal)
                                   .arg(QString::fromStdString(shell::wifi::security_badge(net.security)), band),
                               this);
        sub->setStyleSheet(QStringLiteral("color: #64748B; font-size: 11.5px; border: none;"));
        info->addWidget(name);
        info->addWidget(sub);
        row->addLayout(info, 1);

        auto *act = new QPushButton(net.active ? tr("Disconnect") : tr("Connect"), this);
        act->setAccessibleName(net.active ? tr("Disconnect %1").arg(qssid) : tr("Select %1").arg(qssid));
        act->setMinimumHeight(32);
        act->setStyleSheet(shell::theme::action_button_style(12));
        connect(act, &QPushButton::clicked, this, [this, net, qssid] {
            if (net.active) {
                manager_->disconnect_active();
                return;
            }
            ssid_edit_->setText(qssid);
            const int idx = sec_combo_->findData(static_cast<int>(net.security));
            if (idx >= 0)
                sec_combo_->setCurrentIndex(idx);
            hidden_check_->setChecked(false);
            if (net.security == shell::wifi::WifiSecurity::Open) {
                shell::wifi::WifiConnectSpec open_spec;
                open_spec.ssid = net.ssid;
                open_spec.security = shell::wifi::WifiSecurity::Open;
                manager_->connect_network(open_spec);
            } else {
                pass_edit_->setFocus();
            }
        });
        row->addWidget(act);
        net_layout_->addLayout(row);
    }
}

void WifiPanel::showEvent(QShowEvent *ev)
{
    manager_->refresh();
    QWidget::showEvent(ev);
}
