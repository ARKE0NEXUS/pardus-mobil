#include "gezinme.h"

#include "cizim.h"
#include "gunluk.h"
#include "pencereler.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCall>
#include <QEventPoint>
#include <QMouseEvent>
#include <QPainter>
#include <QTouchEvent>
#include <QWindow>

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {

void kabuga_bildir(const QString &yontem)
{
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected())
        return;
    QDBusMessage msg = QDBusMessage::createMethodCall(
        QStringLiteral("tr.org.pardus.mobil.Kabuk"),
        QStringLiteral("/tr/org/pardus/mobil/Kabuk"),
        QStringLiteral("tr.org.pardus.mobil.Kabuk"),
        yontem);
    bus.asyncCall(msg);
}

void son_uygulamalara_bildir(const QString &yontem)
{
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected())
        return;
    QDBusMessage msg = QDBusMessage::createMethodCall(
        QStringLiteral("tr.org.pardus.mobil.Son"),
        QStringLiteral("/tr/org/pardus/mobil/Son"),
        QStringLiteral("tr.org.pardus.mobil.Son"),
        yontem);
    bus.asyncCall(msg);
}

}  // namespace

GezinmeCubugu::GezinmeCubugu(Pencereler *pencereler, QWidget *ebeveyn) : QWidget(ebeveyn), pencereler_(pencereler)
{
    setWindowTitle(QStringLiteral("Pardus Mobil gezinme"));
    setAttribute(Qt::WA_OpaquePaintEvent);
    setAttribute(Qt::WA_AcceptTouchEvents);
    resize(390, YUKSEKLIK);
    zaman_.setTimerType(Qt::PreciseTimer);
    zaman_.setInterval(16);
    connect(&zaman_, &QTimer::timeout, this, &GezinmeCubugu::adim);
}

void GezinmeCubugu::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(), cizim::ZEMIN);
    // Tutamaç (prototipte 134 × 5); sürüklerken parmakla kayar ve uzar
    const double gen = 134.0 + uzama_.konum;
    const double yuk = 5.0;
    const QRectF t(width() / 2.0 - gen / 2.0 + x_.konum, (height() - yuk) / 2.0 + y_.konum, gen, yuk);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(237, 245, 247, iz_ ? 235 : 190));
    p.drawRoundedRect(t, yuk / 2.0, yuk / 2.0);
}

void GezinmeCubugu::izle(const QPointF &yol)
{
    // Parmağa bağlı ama sınırlı: şerit ince, tutamaç dışarı taşmasın
    x_.konum = std::clamp(yol.x() * 0.5, -70.0, 70.0);
    y_.konum = std::clamp(yol.y() * 0.2, -(height() - 5.0) / 2.0, 0.0);
    uzama_.konum = std::clamp(-yol.y() * 0.15, 0.0, 46.0);
    x_.hiz = y_.hiz = uzama_.hiz = 0.0;
    update();
}

void GezinmeCubugu::baslat(const QPointF &nokta, double zaman_ms)
{
    zaman_.stop();
    hareket_saati_.start();
    const double t = zaman_ms > 0.0 ? zaman_ms : 0.0;
    iz_.emplace(nokta.x(), nokta.y(), t);
    gunluk(QStringLiteral("PARDUSM-GEZINME basıldı: x=%1 y=%2").arg(nokta.x()).arg(nokta.y()));
    update();
}

void GezinmeCubugu::tasi(const QPointF &nokta, double zaman_ms)
{
    if (!iz_)
        return;
    const double t = zaman_ms > 0.0 ? zaman_ms : static_cast<double>(hareket_saati_.elapsed());
    iz_->ekle(nokta.x(), nokta.y(), t);
    const auto [dx, dy] = iz_->yol();
    izle(QPointF(dx, dy));
}

void GezinmeCubugu::bitir(const QPointF &nokta, double zaman_ms)
{
    if (!iz_)
        return;
    const double t = zaman_ms > 0.0 ? zaman_ms : static_cast<double>(hareket_saati_.elapsed());
    iz_->ekle(nokta.x(), nokta.y(), t);
    birak();
    iz_.reset();
    sifirla_tutamac();
}

void GezinmeCubugu::sifirla_tutamac()
{
    // Tutamaç yayla yerine döner
    x_.hedef = y_.hedef = uzama_.hedef = 0.0;
    saat_.start();
    zaman_.start();
    update();
}

void GezinmeCubugu::ana_ekrana_don()
{
    son_uygulamalara_bildir(QStringLiteral("Kapat"));
    const int kucultulen = pencereler_->kucult_hepsi();
    kabuga_bildir(QStringLiteral("AnaEkranaDon"));
    gunluk(QStringLiteral("PARDUSM-GEZINME ana ekran: %1 pencere küçültüldü").arg(kucultulen));
}

bool GezinmeCubugu::event(QEvent *olay)
{
    switch (olay->type()) {
    case QEvent::TouchBegin:
    case QEvent::TouchUpdate:
    case QEvent::TouchEnd:
    case QEvent::TouchCancel: {
        // Gerçek dokunmatik ekranda (wl_touch) Wayland tutuşu parmak çubuğun dışına
        // çıksa da sürdürür; doğrudan QTouchEvent ile tam yol ve hız alınır.
        if (olay->type() == QEvent::TouchCancel) {
            iz_.reset();
            dokunus_id_ = -1;
            sifirla_tutamac();
            olay->accept();
            return true;
        }
        const auto *te = static_cast<const QTouchEvent *>(olay);
        const auto &noktalar = te->points();
        if (noktalar.isEmpty()) {
            olay->accept();
            return true;
        }
        if (olay->type() == QEvent::TouchBegin) {
            const QEventPoint &ilk = noktalar.first();
            dokunus_id_ = ilk.id();
            baslat(ilk.position(), static_cast<double>(te->timestamp()));
        } else {
            const QEventPoint *secilen = nullptr;
            for (const QEventPoint &nokta : noktalar) {
                if (nokta.id() == dokunus_id_) {
                    secilen = &nokta;
                    break;
                }
            }
            if (!secilen) {
                iz_.reset();
                dokunus_id_ = -1;
                sifirla_tutamac();
            } else if (olay->type() == QEvent::TouchEnd || secilen->state() == QEventPoint::State::Released) {
                bitir(secilen->position(), static_cast<double>(te->timestamp()));
                dokunus_id_ = -1;
            } else {
                tasi(secilen->position(), static_cast<double>(te->timestamp()));
            }
        }
        olay->accept();
        return true;
    }
    default:
        return QWidget::event(olay);
    }
}

void GezinmeCubugu::mousePressEvent(QMouseEvent *olay)
{
    if (olay->button() != Qt::LeftButton || dokunus_id_ >= 0)
        return;
    baslat(olay->position(), static_cast<double>(olay->timestamp()));
}

void GezinmeCubugu::mouseMoveEvent(QMouseEvent *olay)
{
    if (dokunus_id_ >= 0)
        return;
    tasi(olay->position(), static_cast<double>(olay->timestamp()));
}

void GezinmeCubugu::mouseReleaseEvent(QMouseEvent *olay)
{
    if (olay->button() != Qt::LeftButton || dokunus_id_ >= 0)
        return;
    bitir(olay->position(), static_cast<double>(olay->timestamp()));
}

void GezinmeCubugu::leaveEvent(QEvent *olay)
{
    QWidget::leaveEvent(olay);
    // Fare / QEMU virtio-tablet: phoc, layer-shell şeridinden yukarı çıkılınca
    // wl_pointer.leave gönderir ve bırakma olayını üstteki uygulamaya iletir.
    // Alt şerit tam genişlikte olduğundan aktif sürüklemede çıkış üst kenardandır.
    if (!iz_ || dokunus_id_ >= 0)
        return;
    const auto [dx, dy] = iz_->yol();
    if (std::abs(dx) > 30.0 && std::abs(dx) > std::max(0.0, -dy) * 1.2) {
        birak();
    } else if (dy <= 0.0) {
        gunluk(QStringLiteral("PARDUSM-GEZINME bırakıldı: niyet=ana-ekran (üst-kenar) "
                              "dx=%1 dy=%2 pencere=%3")
                   .arg(dx, 0, 'f', 0)
                   .arg(dy, 0, 'f', 0)
                   .arg(pencereler_->liste().gorunenler().size()));
        ana_ekrana_don();
    }
    iz_.reset();
    sifirla_tutamac();
}

void GezinmeCubugu::birak()
{
    using kabuk::hareket::Niyet;
    if (!iz_)
        return;
    const auto &liste = pencereler_->liste();
    int istenen = 0;
    const Niyet niyet = iz_->birak(width(), [&](int yon) {
        istenen = yon;
        return liste.komsu(yon).has_value();
    });
    const auto [dx, dy] = iz_->yol();
    const auto [vx, vy] = iz_->hiz();
    static const char *const ADLAR[] = {"ana-ekran", "son-uygulamalar", "değiştir", "iptal"};
    gunluk(QStringLiteral("PARDUSM-GEZINME bırakıldı: niyet=%1 dx=%2 dy=%3 vx=%4 vy=%5 pencere=%6")
               .arg(QString::fromUtf8(ADLAR[static_cast<int>(niyet)]))
               .arg(dx, 0, 'f', 0)
               .arg(dy, 0, 'f', 0)
               .arg(vx, 0, 'f', 2)
               .arg(vy, 0, 'f', 2)
               .arg(liste.gorunenler().size()));
    switch (niyet) {
    case Niyet::AnaEkran:
        ana_ekrana_don();
        break;
    case Niyet::SonUygulamalar:
        son_uygulamalara_bildir(QStringLiteral("Ac"));
        gunluk(QStringLiteral("PARDUSM-GEZINME son uygulamalar istendi"));
        break;
    case Niyet::Degistir:
        if (const auto k = liste.komsu(istenen)) {
            kabuga_bildir(QStringLiteral("UygulamayaDon"));
            pencereler_->one_getir(*k);
            gunluk(QStringLiteral("PARDUSM-GEZINME uygulama değişti (yön %1)").arg(istenen));
        }
        break;
    case Niyet::Iptal:
        break;
    }
}

void GezinmeCubugu::adim()
{
    const double dt = saat_.restart() / 1000.0;
    const bool a = yay_.ilerlet(x_, dt, 0.4);
    const bool b = yay_.ilerlet(y_, dt, 0.4);
    const bool c = yay_.ilerlet(uzama_, dt, 0.4);
    if (a && b && c)
        zaman_.stop();
    update();
}

void GezinmeCubugu::showEvent(QShowEvent *olay)
{
    QWidget::showEvent(olay);
    if (ilk_) {
        ilk_ = false;
        QTimer::singleShot(1000, this, &GezinmeCubugu::durum_satiri);
    }
}

void GezinmeCubugu::durum_satiri()
{
    const qreal olcek = windowHandle() ? windowHandle()->devicePixelRatio() : devicePixelRatioF();
    const auto evet = [](bool b) { return b ? QStringLiteral("evet") : QStringLiteral("hayır"); };
    gunluk(QStringLiteral("PARDUSM-GEZINME hazır: layer-shell=%1 pencere-yönetimi=%2 koltuk=%3 ölçek=%4 "
                          "çubuk=%5x%6")
               .arg(evet(katmanli_), evet(pencereler_->hazir()), evet(pencereler_->koltuk_var()))
               .arg(olcek)
               .arg(width())
               .arg(height()));
}
