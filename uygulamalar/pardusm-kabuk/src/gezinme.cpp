#include "gezinme.h"

#include "cizim.h"
#include "gunluk.h"
#include "pencereler.h"

#include <QMouseEvent>
#include <QPainter>
#include <QWindow>

#include <algorithm>
#include <cstdio>

GezinmeCubugu::GezinmeCubugu(Pencereler *pencereler, QWidget *ebeveyn) : QWidget(ebeveyn), pencereler_(pencereler)
{
    setWindowTitle(QStringLiteral("Pardus Mobil gezinme"));
    setAttribute(Qt::WA_OpaquePaintEvent);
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

void GezinmeCubugu::mousePressEvent(QMouseEvent *olay)
{
    zaman_.stop();
    const QPointF n = olay->position();
    iz_.emplace(n.x(), n.y(), static_cast<double>(olay->timestamp()));
    gunluk(QStringLiteral("PARDUSM-GEZINME basıldı: x=%1 y=%2").arg(n.x()).arg(n.y()));
    update();
}

void GezinmeCubugu::mouseMoveEvent(QMouseEvent *olay)
{
    if (!iz_)
        return;
    const QPointF n = olay->position();
    iz_->ekle(n.x(), n.y(), static_cast<double>(olay->timestamp()));
    const auto [dx, dy] = iz_->yol();
    izle(QPointF(dx, dy));
}

void GezinmeCubugu::mouseReleaseEvent(QMouseEvent *olay)
{
    if (!iz_)
        return;
    const QPointF n = olay->position();
    iz_->ekle(n.x(), n.y(), static_cast<double>(olay->timestamp()));
    birak();
    iz_.reset();
    // Tutamaç yayla yerine döner
    x_.hedef = y_.hedef = uzama_.hedef = 0.0;
    saat_.start();
    zaman_.start();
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
    case Niyet::SonUygulamalar: {
        // Son uygulamalar ekranı gelene dek (G2) ikisi de ana ekrana döner
        const int n = pencereler_->kucult_hepsi();
        gunluk(QStringLiteral("PARDUSM-GEZINME ana ekran: %1 pencere küçültüldü").arg(n));
        break;
    }
    case Niyet::Degistir:
        if (const auto k = liste.komsu(istenen)) {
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
