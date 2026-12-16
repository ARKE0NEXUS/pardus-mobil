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
#include <QMouseEvent>
#include <QPainter>
#include <QWindow>

#include <algorithm>

namespace {

const QString NM = QStringLiteral("org.freedesktop.NetworkManager");
const QString NM_YOL = QStringLiteral("/org/freedesktop/NetworkManager");
const QString UP = QStringLiteral("org.freedesktop.UPower");
const QString UP_YOL = QStringLiteral("/org/freedesktop/UPower/devices/DisplayDevice");
const QString UP_AYGIT = QStringLiteral("org.freedesktop.UPower.Device");
const QString BILDIRIM = QStringLiteral("tr.org.pardus.mobil.Bildirim");
const QString BILDIRIM_YOL = QStringLiteral("/tr/org/pardus/mobil/Bildirim");

}  // namespace

Panel::Panel(QWidget *ebeveyn) : QWidget(ebeveyn)
{
    setWindowTitle(QStringLiteral("Pardus Mobil durum çubuğu"));
    setAccessibleName(QStringLiteral("Durum çubuğu"));
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_AcceptTouchEvents);
    resize(390, YUKSEKLIK);
    zaman_.setInterval(5000);
    connect(&zaman_, &QTimer::timeout, this, &Panel::yenile);
    zaman_.start();
    bildirim_bagla();
    yenile();
}

void Panel::bildirim_bagla()
{
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected())
        return;
    bus.connect(BILDIRIM, BILDIRIM_YOL, BILDIRIM, QStringLiteral("DurumDegisti"), this,
                SLOT(bildirim_durumu(int, bool)));
    QDBusMessage ms = QDBusMessage::createMethodCall(BILDIRIM, BILDIRIM_YOL, BILDIRIM, QStringLiteral("BildirimSayisi"));
    auto *w1 = new QDBusPendingCallWatcher(bus.asyncCall(ms, 2000), this);
    bekleyenler_.push_back(w1);
    connect(w1, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *w) {
        bekleyenler_.erase(std::remove(bekleyenler_.begin(), bekleyenler_.end(), w), bekleyenler_.end());
        const QDBusPendingReply<int> r = *w;
        if (r.isValid()) {
            bildirim_sayisi_ = std::max(0, r.value());
            update();
        }
        w->deleteLater();
    });
    QDBusMessage mr = QDBusMessage::createMethodCall(BILDIRIM, BILDIRIM_YOL, BILDIRIM, QStringLiteral("RahatsizEtme"));
    auto *w2 = new QDBusPendingCallWatcher(bus.asyncCall(mr, 2000), this);
    bekleyenler_.push_back(w2);
    connect(w2, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *w) {
        bekleyenler_.erase(std::remove(bekleyenler_.begin(), bekleyenler_.end(), w), bekleyenler_.end());
        const QDBusPendingReply<bool> r = *w;
        if (r.isValid()) {
            rahatsiz_etme_ = r.value();
            update();
        }
        w->deleteLater();
    });
}

void Panel::bildirim_durumu(int sayi, bool sessiz)
{
    bildirim_sayisi_ = std::max(0, sayi);
    rahatsiz_etme_ = sessiz;
    update();
}

void Panel::cekmece_degistir()
{
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected())
        return;
    QDBusMessage m = QDBusMessage::createMethodCall(BILDIRIM, BILDIRIM_YOL, BILDIRIM,
                                                    QStringLiteral("CekmeceDegistir"));
    bus.asyncCall(m);
}

void Panel::ozellik_iste(const QString &servis, const QString &yol, const QString &arayuz, const QString &ad,
                         void (Panel::*isle)(const QVariant &))
{
    QDBusConnection bus = QDBusConnection::systemBus();
    if (!bus.isConnected())
        return;
    QDBusMessage m = QDBusMessage::createMethodCall(servis, yol, QStringLiteral("org.freedesktop.DBus.Properties"),
                                                    QStringLiteral("Get"));
    m << arayuz << ad;
    auto *bekleyen = new QDBusPendingCallWatcher(bus.asyncCall(m, 3000), this);
    bekleyenler_.push_back(bekleyen);
    connect(bekleyen, &QDBusPendingCallWatcher::finished, this, [this, isle](QDBusPendingCallWatcher *c) {
        bekleyenler_.erase(std::remove(bekleyenler_.begin(), bekleyenler_.end(), c), bekleyenler_.end());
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
    p.drawText(QRectF(kenar, 0, 56, h), Qt::AlignVCenter | Qt::AlignLeft, saat_);

    // Saatin yanında bildirim sayısı ve rahatsız etme göstergesi (GL2.04)
    double sol = kenar + 54.0;
    if (bildirim_sayisi_ > 0) {
        const QString rozet = bildirim_sayisi_ > 99 ? QStringLiteral("99+") : QString::number(bildirim_sayisi_);
        const double rg = std::max(20.0, 10.0 + static_cast<double>(rozet.size()) * 7.5);
        const QRectF rr(sol, (h - 18.0) / 2.0, rg, 18.0);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0x4D, 0xA6, 0xB2));
        p.drawRoundedRect(rr, 9.0, 9.0);
        QFont fr = font();
        fr.setPixelSize(11);
        fr.setWeight(QFont::Bold);
        p.setFont(fr);
        p.setPen(cizim::ZEMIN);
        p.drawText(rr, Qt::AlignCenter, rozet);
        sol = rr.right() + 6.0;
    }
    if (rahatsiz_etme_) {
        const QRectF dr(sol, (h - 18.0) / 2.0, 48.0, 18.0);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0xE5, 0x6B, 0x5D, 190));
        p.drawRoundedRect(dr, 9.0, 9.0);
        QFont fd = font();
        fd.setPixelSize(11);
        fd.setWeight(QFont::DemiBold);
        p.setFont(fd);
        p.setPen(cizim::YAZI);
        p.drawText(dr, Qt::AlignCenter, QStringLiteral("Sessiz"));
    }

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

bool Panel::event(QEvent *olay)
{
    if (olay->type() == QEvent::TouchBegin) {
        basili_ = true;
        olay->accept();
        return true;
    }
    if (olay->type() == QEvent::TouchEnd) {
        if (basili_) {
            basili_ = false;
            cekmece_degistir();
        }
        olay->accept();
        return true;
    }
    if (olay->type() == QEvent::TouchCancel) {
        basili_ = false;
        olay->accept();
        return true;
    }
    return QWidget::event(olay);
}

void Panel::mousePressEvent(QMouseEvent *olay)
{
    if (olay->button() == Qt::LeftButton)
        basili_ = true;
    QWidget::mousePressEvent(olay);
}

void Panel::mouseReleaseEvent(QMouseEvent *olay)
{
    if (olay->button() == Qt::LeftButton && basili_) {
        basili_ = false;
        cekmece_degistir();
    }
    QWidget::mouseReleaseEvent(olay);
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
