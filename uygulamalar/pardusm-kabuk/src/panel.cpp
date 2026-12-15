#include "panel.h"

#include "cizim.h"
#include "duzen.h"
#include "gunluk.h"
#include "metin.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusVariant>
#include <QDateTime>
#include <QPainter>
#include <QWindow>

#include <algorithm>

namespace {

const QString NM = QStringLiteral("org.freedesktop.NetworkManager");
const QString NM_YOL = QStringLiteral("/org/freedesktop/NetworkManager");
const QString UP = QStringLiteral("org.freedesktop.UPower");
const QString UP_YOL = QStringLiteral("/org/freedesktop/UPower/devices/DisplayDevice");
const QString UP_AYGIT = QStringLiteral("org.freedesktop.UPower.Device");

}  // namespace

Panel::Panel(QWidget *ebeveyn) : QWidget(ebeveyn)
{
    setWindowTitle(QStringLiteral("Pardus Mobil durum çubuğu"));
    setAttribute(Qt::WA_TranslucentBackground);
    resize(390, YUKSEKLIK);
    zaman_.setInterval(5000);
    connect(&zaman_, &QTimer::timeout, this, &Panel::yenile);
    zaman_.start();
    yenile();
}

void Panel::ozellik_iste(const QString &servis, const QString &yol, const QString &arayuz, const QString &ad,
                         void (Panel::*isle)(const QVariant &))
{
    QDBusMessage m = QDBusMessage::createMethodCall(servis, yol, QStringLiteral("org.freedesktop.DBus.Properties"),
                                                    QStringLiteral("Get"));
    m << arayuz << ad;
    auto *bekleyen = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(m, 3000), this);
    connect(bekleyen, &QDBusPendingCallWatcher::finished, this, [this, isle](QDBusPendingCallWatcher *c) {
        const QDBusPendingReply<QDBusVariant> yanit = *c;
        if (!yanit.isError())
            (this->*isle)(yanit.value().variant());
        c->deleteLater();
        update();
    });
}

void Panel::yenile()
{
    const QTime s = QTime::currentTime();
    saat_ = QString::fromStdString(kabuk::metin::saat(s.hour(), s.minute()));
    ozellik_iste(NM, NM_YOL, NM, QStringLiteral("PrimaryConnectionType"), &Panel::ag_turu);
    ozellik_iste(NM, NM_YOL, NM, QStringLiteral("Connectivity"), &Panel::ag_erisimi);
    ozellik_iste(UP, UP_YOL, UP_AYGIT, QStringLiteral("IsPresent"), &Panel::pil_var);
    ozellik_iste(UP, UP_YOL, UP_AYGIT, QStringLiteral("Percentage"), &Panel::pil_yuzde);
    ozellik_iste(UP, UP_YOL, UP_AYGIT, QStringLiteral("State"), &Panel::pil_durumu);
    update();
}

void Panel::ag_turu(const QVariant &v)
{
    const QString t = v.toString();
    if (t.isEmpty())
        ag_ = Ag::Yok;
    else if (t == QLatin1String("802-11-wireless"))
        ag_ = Ag::Kablosuz;
    else if (t == QLatin1String("gsm") || t == QLatin1String("cdma") || t == QLatin1String("bluetooth"))
        ag_ = Ag::Mobil;
    else if (t != QLatin1String("vpn") && t != QLatin1String("loopback"))
        ag_ = Ag::Kablolu;
}

void Panel::ag_erisimi(const QVariant &v)
{
    // NMConnectivityState: 0 bilinmiyor, 1 yok, 2 giriş sayfası, 3 sınırlı, 4 tam
    const uint d = v.toUInt();
    tam_erisim_ = d == 0 || d == 4;
}

void Panel::pil_var(const QVariant &v)
{
    pil_var_ = v.toBool();
}

void Panel::pil_yuzde(const QVariant &v)
{
    pil_yuzde_ = std::clamp(v.toDouble(), 0.0, 100.0);
}

void Panel::pil_durumu(const QVariant &v)
{
    // UpDeviceState: 1 şarj oluyor, 4 dolu (fişte)
    const uint d = v.toUInt();
    sarj_ = d == 1 || d == 4;
}

void Panel::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    // Altındaki ana ekran ya da uygulama görünsün diye yarı saydam
    p.fillRect(rect(), QColor(8, 18, 19, 150));
    const double h = height();
    const double kenar = std::max(16.0, width() * 0.06);

    QFont f = font();
    f.setPixelSize(15);
    f.setWeight(QFont::DemiBold);
    p.setFont(f);
    p.setPen(cizim::YAZI);
    p.drawText(QRectF(kenar, 0, 120, h), Qt::AlignVCenter | Qt::AlignLeft, saat_);

    // Sağdan sola: pil, ağ
    double x = width() - kenar;
    if (pil_var_) {
        const double pg = 24, py = 12;
        const QRectF govde(x - pg - 3, (h - py) / 2, pg, py);
        p.setPen(QPen(cizim::YAZI, 1.2));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(govde, 3, 3);
        p.setPen(Qt::NoPen);
        p.setBrush(cizim::YAZI);
        p.drawRoundedRect(QRectF(govde.right() + 1, h / 2 - 2.5, 2, 5), 1, 1);
        const QColor dolgu = pil_yuzde_ <= 15 && !sarj_ ? QColor(0xE5, 0x6B, 0x5D) : cizim::YAZI;
        p.setBrush(dolgu);
        p.drawRoundedRect(QRectF(govde.left() + 2, govde.top() + 2, (pg - 4) * pil_yuzde_ / 100.0, py - 4), 1.5, 1.5);
        if (sarj_)
            cizim::glif(p, kabuk::duzen::SARJ_CIZIMI, QRectF(govde.center().x() - 7, h / 2 - 7, 14, 14),
                        cizim::ZEMIN, 2.4);
        QFont fy = font();
        fy.setPixelSize(13);
        fy.setWeight(QFont::Medium);
        p.setFont(fy);
        p.setPen(cizim::YAZI);
        const QString yuzde = QStringLiteral("%1%").arg(qRound(pil_yuzde_));
        const QRectF yr(govde.left() - 46, 0, 40, h);
        p.drawText(yr, Qt::AlignVCenter | Qt::AlignRight, yuzde);
        x = yr.left() - 8;
    }
    const char *ag = nullptr;
    switch (ag_) {
    case Ag::Kablosuz: ag = kabuk::duzen::KABLOSUZ_CIZIMI; break;
    case Ag::Kablolu: ag = kabuk::duzen::KABLOLU_CIZIMI; break;
    case Ag::Yok: ag = kabuk::duzen::AG_YOK_CIZIMI; break;
    case Ag::Mobil:
    case Ag::Bilinmiyor: break;
    }
    const double b = 18;
    if (ag) {
        const QColor renk = tam_erisim_ ? cizim::YAZI : QColor(237, 245, 247, 120);
        cizim::glif(p, ag, QRectF(x - b, (h - b) / 2, b, b), renk, 2.0);
    } else if (ag_ == Ag::Mobil) {
        // Mobil veri: dört çubuk
        p.setPen(Qt::NoPen);
        p.setBrush(cizim::YAZI);
        for (int i = 0; i < 4; ++i) {
            const double cy = 4.0 + 3.0 * i;
            p.drawRoundedRect(QRectF(x - b + i * 4.6, (h + b) / 2 - cy - 1, 3.2, cy), 1, 1);
        }
    }
}

void Panel::showEvent(QShowEvent *olay)
{
    QWidget::showEvent(olay);
    if (ilk_) {
        ilk_ = false;
        QTimer::singleShot(2500, this, &Panel::durum_satiri);
    }
}

void Panel::durum_satiri()
{
    const auto ag = [this] {
        switch (ag_) {
        case Ag::Kablosuz: return QStringLiteral("kablosuz");
        case Ag::Kablolu: return QStringLiteral("kablolu");
        case Ag::Mobil: return QStringLiteral("mobil");
        case Ag::Yok: return QStringLiteral("yok");
        case Ag::Bilinmiyor: break;
        }
        return QStringLiteral("bilinmiyor");
    };
    gunluk(QStringLiteral("PARDUSM-PANEL hazır: layer-shell=%1 ağ=%2 pil=%3 çubuk=%4x%5")
               .arg(katmanli_ ? QStringLiteral("evet") : QStringLiteral("hayır"), ag(),
                    pil_var_ ? QStringLiteral("%%1").arg(qRound(pil_yuzde_)) : QStringLiteral("yok"))
               .arg(width())
               .arg(height()));
}
