#include "shell/camera_panel.h"

#include "common/painter_utils.h"
#include "common/theme.h"
#include "core/layout_catalog.h"
#include "core/qr_payload.h"

#include <QDir>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QProcess>
#include <QPushButton>
#include <QVBoxLayout>

namespace {

class ViewfinderCanvas : public QWidget
{
public:
    explicit ViewfinderCanvas(QWidget *parent = nullptr) : QWidget(parent)
    {
        setFixedHeight(210);
    }

    void set_state(bool has_cam, int mode, const QString &hint)
    {
        has_cam_ = has_cam;
        mode_ = mode;
        hint_ = hint;
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
        const QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);

        QLinearGradient bg(r.topLeft(), r.bottomRight());
        bg.setColorAt(0.0, QColor(0x13, 0x1E, 0x26));
        bg.setColorAt(1.0, QColor(0x0B, 0x13, 0x18));
        p.setPen(QPen(QColor(255, 255, 255, 28), 1.0));
        p.setBrush(bg);
        p.drawRoundedRect(r, 22.0, 22.0);

        // Subtle sensor reticle
        const double cx = r.center().x();
        const double cy = r.center().y() - 6.0;
        const double box = (mode_ == 2) ? 92.0 : 54.0;
        const QRectF frame(cx - box / 2.0, cy - box / 2.0, box, box);
        const double arm = 16.0;
        const QColor reticle = (mode_ == 2) ? QColor(0x38, 0x98, 0xFF) : QColor(255, 255, 255, 195);
        p.setPen(QPen(reticle, 2.4, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(frame.topLeft(), frame.topLeft() + QPointF(arm, 0));
        p.drawLine(frame.topLeft(), frame.topLeft() + QPointF(0, arm));
        p.drawLine(frame.topRight(), frame.topRight() + QPointF(-arm, 0));
        p.drawLine(frame.topRight(), frame.topRight() + QPointF(0, arm));
        p.drawLine(frame.bottomLeft(), frame.bottomLeft() + QPointF(arm, 0));
        p.drawLine(frame.bottomLeft(), frame.bottomLeft() + QPointF(0, -arm));
        p.drawLine(frame.bottomRight(), frame.bottomRight() + QPointF(-arm, 0));
        p.drawLine(frame.bottomRight(), frame.bottomRight() + QPointF(0, -arm));

        shell::gfx::draw_glyph(p, mode_ == 2 ? shell::layout::QR_SCAN_GLYPH : shell::layout::CAMERA_GLYPH,
                               QRectF(cx - 18.0, cy - 18.0, 36.0, 36.0),
                               has_cam_ ? Qt::white : QColor(255, 255, 255, 145), 1.9);

        QFont f = font();
        f.setPixelSize(12);
        f.setWeight(QFont::Medium);
        p.setFont(f);
        p.setPen(QColor(255, 255, 255, 185));
        p.drawText(QRectF(r.left() + 16.0, r.bottom() - 34.0, r.width() - 32.0, 24.0), Qt::AlignCenter, hint_);
    }

private:
    bool has_cam_ = false;
    int mode_ = 0;
    QString hint_;
};

}  // namespace

CameraPanel::CameraPanel(bool locked_mode, QWidget *parent) : QWidget(parent), locked_mode_(locked_mode)
{
    setAccessibleName(tr("Camera and QR scanner"));
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(10);

    auto *nav = new QHBoxLayout;
    auto *back_btn = new QPushButton(tr("‹ Back"), this);
    back_btn->setAccessibleName(tr("Close camera"));
    back_btn->setCursor(Qt::PointingHandCursor);
    back_btn->setStyleSheet(QStringLiteral(
        "QPushButton { color: #007AFF; background: transparent; border: none;"
        " padding: 4px 2px; font-size: 14px; font-weight: 600; }"));
    connect(back_btn, &QPushButton::clicked, this, &CameraPanel::back_requested);
    nav->addWidget(back_btn);
    nav->addStretch(1);
    root->addLayout(nav);

    auto *title = new QLabel(tr("Camera & QR"), this);
    title->setStyleSheet(QStringLiteral("color: #0F172A; font-size: 26px; font-weight: 700;"));
    root->addWidget(title);

    pipeline_lbl_ = new QLabel(this);
    pipeline_lbl_->setWordWrap(true);
    pipeline_lbl_->setStyleSheet(QStringLiteral("color: #475569; font-size: 12.5px;"));
    root->addWidget(pipeline_lbl_);

    auto *canvas = new ViewfinderCanvas(this);
    viewfinder_ = canvas;
    root->addWidget(viewfinder_);

    // Mode Pills: Photo / Video / QR Scan
    auto *mode_row = new QHBoxLayout;
    mode_row->setSpacing(8);
    photo_mode_btn_ = new QPushButton(tr("Photo"), this);
    photo_mode_btn_->setAccessibleName(tr("Photo capture mode"));
    video_mode_btn_ = new QPushButton(tr("Video"), this);
    video_mode_btn_->setAccessibleName(tr("Video recording mode"));
    qr_mode_btn_ = new QPushButton(tr("QR Scan"), this);
    qr_mode_btn_->setAccessibleName(tr("QR and barcode scanner mode"));
    const auto update_modes = [this, canvas](int mode) {
        capture_mode_ = mode;
        photo_mode_btn_->setStyleSheet(shell::theme::quick_tile_style(mode == 0));
        video_mode_btn_->setStyleSheet(shell::theme::quick_tile_style(mode == 1));
        qr_mode_btn_->setStyleSheet(shell::theme::quick_tile_style(mode == 2));
        const QString hint = !has_camera_ ? tr("libcamera + SoftISP → PipeWire (no V4L2 camera sensor attached)")
                             : (mode == 2 ? tr("Align QR or barcode inside reticle")
                                          : (mode == 1 ? tr("PipeWire SoftISP video ready")
                                                       : tr("SoftISP photo pipeline ready")));
        canvas->set_state(has_camera_, capture_mode_, hint);
    };
    connect(photo_mode_btn_, &QPushButton::clicked, this, [update_modes] { update_modes(0); });
    connect(video_mode_btn_, &QPushButton::clicked, this, [update_modes] { update_modes(1); });
    connect(qr_mode_btn_, &QPushButton::clicked, this, [update_modes] { update_modes(2); });
    mode_row->addWidget(photo_mode_btn_, 1);
    mode_row->addWidget(video_mode_btn_, 1);
    mode_row->addWidget(qr_mode_btn_, 1);
    root->addLayout(mode_row);

    // Shutter & Native Camera launch buttons
    auto *act_row = new QHBoxLayout;
    act_row->setSpacing(10);
    capture_btn_ = new QPushButton(tr("Scan QR / Capture"), this);
    capture_btn_->setAccessibleName(tr("Capture photo or scan QR"));
    capture_btn_->setMinimumHeight(44);
    capture_btn_->setStyleSheet(shell::theme::primary_button_style(13));
    connect(capture_btn_, &QPushButton::clicked, this, &CameraPanel::run_qr_capture);

    megapixels_btn_ = new QPushButton(tr("Open Megapixels"), this);
    megapixels_btn_->setAccessibleName(tr("Open camera application"));
    megapixels_btn_->setMinimumHeight(44);
    megapixels_btn_->setStyleSheet(shell::theme::secondary_button_style(13));
    connect(megapixels_btn_, &QPushButton::clicked, this, [] {
        QProcess::startDetached(QStringLiteral("megapixels"), {});
    });
    act_row->addWidget(capture_btn_, 1);
    act_row->addWidget(megapixels_btn_);
    root->addLayout(act_row);

    // Smart QR / Barcode Decoder card (supports WIFI:, e-Devlet, TOTP, URLs)
    auto *qr_card = new QFrame(this);
    qr_card->setObjectName(QStringLiteral("qrCard"));
    qr_card->setStyleSheet(QStringLiteral(
        "QFrame#qrCard { background: #FFFFFF; border: 1px solid rgba(19,34,43,12); border-radius: 20px; }"));
    auto *qr_box = new QVBoxLayout(qr_card);
    qr_box->setContentsMargins(14, 12, 14, 12);
    qr_box->setSpacing(6);

    auto *qr_hdr = new QLabel(tr("QR & barcode decoder"), qr_card);
    qr_hdr->setStyleSheet(QStringLiteral("color: #0F172A; font-size: 14px; font-weight: 600; border: none;"));
    qr_box->addWidget(qr_hdr);

    qr_input_ = new QLineEdit(qr_card);
    qr_input_->setAccessibleName(tr("QR code payload input"));
    qr_input_->setPlaceholderText(tr("Decode WIFI:, turkiye.gov.tr, or otpauth:// QR…"));
    qr_input_->setStyleSheet(shell::theme::search_field_style());
    connect(qr_input_, &QLineEdit::textChanged, this, &CameraPanel::evaluate_qr_text);
    qr_box->addWidget(qr_input_);

    qr_result_title_ = new QLabel(qr_card);
    qr_result_title_->setStyleSheet(QStringLiteral("color: #007AFF; font-size: 14px; font-weight: 700; border: none;"));
    qr_result_sub_ = new QLabel(qr_card);
    qr_result_sub_->setWordWrap(true);
    qr_result_sub_->setStyleSheet(QStringLiteral("color: #475569; font-size: 12px; border: none;"));
    qr_action_btn_ = new QPushButton(tr("Open"), qr_card);
    qr_action_btn_->setAccessibleName(tr("Execute QR code action"));
    qr_action_btn_->setMinimumHeight(36);
    qr_action_btn_->setStyleSheet(shell::theme::action_button_style(12));
    qr_action_btn_->hide();
    connect(qr_action_btn_, &QPushButton::clicked, this, [this] {
        if (locked_mode_)
            return;
        if (pending_qr_kind_ == static_cast<int>(shell::qr::QrKind::Wifi))
            Q_EMIT wifi_qr_connect_requested(pending_wifi_);
        else if (pending_qr_kind_ == static_cast<int>(shell::qr::QrKind::EDevlet)
                 || pending_qr_kind_ == static_cast<int>(shell::qr::QrKind::WebUrl))
            QProcess::startDetached(QStringLiteral("xdg-open"), {last_qr_raw_});
    });

    qr_box->addWidget(qr_result_title_);
    qr_box->addWidget(qr_result_sub_);
    qr_box->addWidget(qr_action_btn_);
    root->addWidget(qr_card);
    root->addStretch(1);

    update_modes(2);
    probe_pipeline();
}

CameraPanel::~CameraPanel()
{
    if (zbar_proc_ && zbar_proc_->state() != QProcess::NotRunning) {
        zbar_proc_->kill();
        zbar_proc_->waitForFinished(100);
    }
}

void CameraPanel::set_locked_mode(bool locked)
{
    locked_mode_ = locked;
    qr_action_btn_->setEnabled(!locked_mode_);
    megapixels_btn_->setEnabled(!locked_mode_);
}

void CameraPanel::probe_pipeline()
{
    const QDir v4l_dir(QStringLiteral("/dev"));
    const QStringList videos = v4l_dir.entryList({QStringLiteral("video*")}, QDir::System | QDir::Readable);
    has_camera_ = !videos.isEmpty();
    pipewire_video_ = QFile::exists(QStringLiteral("/usr/bin/pipewire"));

    pipeline_lbl_->setText(
        has_camera_
            ? tr("libcamera + SoftISP → PipeWire pipeline active (%1 sensor node)").arg(videos.first())
            : tr("libcamera + SoftISP → PipeWire ready (no physical /dev/video* sensor detected)"));
    static_cast<ViewfinderCanvas *>(viewfinder_)
        ->set_state(has_camera_, capture_mode_,
                    has_camera_ ? tr("PipeWire camera sensor ready") : tr("libcamera SoftISP standby"));
}

void CameraPanel::evaluate_qr_text(const QString &raw)
{
    if (!qr_input_->hasFocus())
        qr_input_->setCursorPosition(0);
    last_qr_raw_ = raw.trimmed();
    const shell::qr::ParsedQr parsed = shell::qr::parse_qr_payload(last_qr_raw_.toStdString());
    pending_qr_kind_ = static_cast<int>(parsed.kind);
    if (last_qr_raw_.isEmpty()) {
        qr_result_title_->clear();
        qr_result_sub_->clear();
        qr_action_btn_->hide();
        return;
    }

    qr_result_title_->setText(QString::fromStdString(parsed.title));
    if (parsed.kind == shell::qr::QrKind::Wifi) {
        pending_wifi_ = parsed.wifi;
        qr_result_sub_->setText(tr("Wi-Fi network · %1").arg(QString::fromStdString(parsed.subtitle)));
        qr_action_btn_->setText(tr("Connect Wi-Fi"));
        qr_action_btn_->setVisible(!locked_mode_);
    } else if (parsed.kind == shell::qr::QrKind::EDevlet) {
        qr_result_sub_->setText(tr("e-Devlet Kapısı verification link"));
        qr_action_btn_->setText(tr("Open e-Devlet"));
        qr_action_btn_->setVisible(!locked_mode_);
    } else if (parsed.kind == shell::qr::QrKind::Totp) {
        qr_result_sub_->setText(tr("Two-factor TOTP authenticator account"));
        qr_action_btn_->hide();
    } else if (parsed.kind == shell::qr::QrKind::WebUrl) {
        qr_result_sub_->setText(QString::fromStdString(parsed.subtitle));
        qr_action_btn_->setText(tr("Open link"));
        qr_action_btn_->setVisible(!locked_mode_ && parsed.open_safe);
    } else {
        qr_result_sub_->setText(last_qr_raw_);
        qr_action_btn_->hide();
    }
}

void CameraPanel::run_qr_capture()
{
    if (!has_camera_) {
        probe_pipeline();
        return;
    }
    if (zbar_proc_ && zbar_proc_->state() != QProcess::NotRunning)
        return;
    if (!zbar_proc_) {
        zbar_proc_ = new QProcess(this);
        connect(zbar_proc_, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this,
                [this](int code, QProcess::ExitStatus st) {
                    if (st == QProcess::NormalExit && code == 0) {
                        const QString decoded = QString::fromUtf8(zbar_proc_->readAllStandardOutput()).trimmed();
                        if (!decoded.isEmpty())
                            qr_input_->setText(decoded.section(QLatin1Char('\n'), 0, 0));
                    }
                });
    }
    zbar_proc_->start(QStringLiteral("zbarcam"),
                      {QStringLiteral("--raw"), QStringLiteral("--oneshot"), QStringLiteral("--nodisplay")});
}

void CameraPanel::showEvent(QShowEvent *ev)
{
    probe_pipeline();
    QWidget::showEvent(ev);
}
