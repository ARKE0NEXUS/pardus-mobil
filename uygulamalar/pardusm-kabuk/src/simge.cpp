#include "simge.h"

#include "cizim.h"
#include "duzen.h"

#include <QFileInfo>
#include <QFontMetricsF>
#include <QLinearGradient>
#include <QLocale>
#include <QPainter>

#include <algorithm>

namespace {

// Tema simgesi: "-symbolic" varsa tek renkli, yoksa renkli; mutlak yol da olabilir.
QIcon tema_simgesi(const QString &ad, bool &sembolik)
{
    sembolik = false;
    if (ad.isEmpty())
        return {};
    if (ad.startsWith(QLatin1Char('/')))
        return QFileInfo::exists(ad) ? QIcon(ad) : QIcon{};
    const QString tek = ad + QStringLiteral("-symbolic");
    if (QIcon::hasThemeIcon(tek)) {
        sembolik = true;
        return QIcon::fromTheme(tek);
    }
    if (QIcon::hasThemeIcon(ad))
        return QIcon::fromTheme(ad);
    return {};
}

}  // namespace

SimgeDugmesi::SimgeDugmesi(kabuk::masaustu::Uygulama u, QWidget *ebeveyn)
    : QAbstractButton(ebeveyn), u_(std::move(u))
{
    ad_ = QString::fromStdString(u_.ad);
    renk_ = QColor(QLatin1String(kabuk::duzen::RENKLER[kabuk::duzen::renk(u_.kimlik)]));
    setAccessibleName(ad_);
    setToolTip(ad_);
    setFocusPolicy(Qt::TabFocus);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);

    // Simge seçimi: Pardus Mobil çizimi > tek renkli tema simgesi > renkli simge > baş harf
    cizim_ = kabuk::duzen::cizim(u_.kimlik);
    bool sembolik = false;
    if (!cizim_.empty()) {
        tur_ = Tur::Cizim;
    } else if (simge_ = tema_simgesi(QString::fromStdString(u_.simge), sembolik); !simge_.isNull()) {
        tur_ = sembolik ? Tur::Sembolik : Tur::Renkli;
    } else {
        tur_ = Tur::Harf;
    }

    zaman_.setTimerType(Qt::PreciseTimer);
    zaman_.setInterval(16);
    connect(&zaman_, &QTimer::timeout, this, &SimgeDugmesi::adim);
    connect(this, &QAbstractButton::pressed, this, [this] {
        olcek_.hedef = 0.86;
        canlandir();
    });
    connect(this, &QAbstractButton::released, this, [this] {
        olcek_.hedef = 1.0;
        canlandir();
    });
}

QSize SimgeDugmesi::sizeHint() const
{
    return {qRound(86 * o_), qRound(104 * o_)};
}

QRectF SimgeDugmesi::kutu() const
{
    const double k = KUTU * o_;
    return {(width() - k) / 2.0, 8.0 * o_, k, k};
}

void SimgeDugmesi::giris(int gecikme_ms)
{
    olcek_ = kabuk::Deger(0.6, 0.6);
    gorunurluk_ = kabuk::Deger(0.0, 0.0);
    update();
    QTimer::singleShot(gecikme_ms, this, [this] {
        olcek_.hedef = isDown() ? 0.86 : 1.0;
        gorunurluk_.hedef = 1.0;
        canlandir();
    });
}

void SimgeDugmesi::canlandir()
{
    if (!zaman_.isActive()) {
        saat_.start();
        zaman_.start();
    }
}

void SimgeDugmesi::adim()
{
    const double dt = saat_.restart() / 1000.0;
    const bool o = yay_.ilerlet(olcek_, dt, 0.0008);
    const bool g = yumusak_.ilerlet(gorunurluk_, dt, 0.002);
    if (o && g)
        zaman_.stop();
    update();
}

void SimgeDugmesi::icerik(QPainter &p, const QRectF &k, qreal dpr) const
{
    switch (tur_) {
    case Tur::Cizim: {
        // Çizim kutunun %47'si (prototipte 60'lık kutuda 28)
        const double b = k.width() * 0.47;
        cizim::glif(p, cizim_, QRectF(k.center().x() - b / 2, k.center().y() - b / 2, b, b), Qt::white);
        break;
    }
    case Tur::Sembolik: {
        const int b = qRound(k.width() * 0.47);
        const QPixmap px = cizim::renkle(simge_.pixmap(QSize(b, b), dpr), Qt::white);
        if (!px.isNull()) {
            const QSizeF boy = px.deviceIndependentSize();
            p.drawPixmap(QPointF(k.center().x() - boy.width() / 2.0, k.center().y() - boy.height() / 2.0), px);
        }
        break;
    }
    case Tur::Renkli: {
        const int b = qRound(k.width() * 0.74);
        const QPixmap px = simge_.pixmap(QSize(b, b), dpr);
        if (!px.isNull()) {
            const QSizeF boy = px.deviceIndependentSize();
            p.drawPixmap(QPointF(k.center().x() - boy.width() / 2.0, k.center().y() - boy.height() / 2.0), px);
        }
        break;
    }
    case Tur::Harf: {
        QFont f = font();
        f.setPixelSize(qRound(k.width() * 0.42));
        f.setWeight(QFont::DemiBold);
        p.setFont(f);
        p.setPen(Qt::white);
        const QString harf = QLocale(QLocale::Turkish).toUpper(ad_.left(1));
        p.drawText(k, Qt::AlignCenter, harf);
        break;
    }
    }
}

QPixmap SimgeDugmesi::yuz(qreal dpr) const
{
    const double kenar = KUTU * o_;
    QPixmap px((QSizeF(kenar, kenar) * dpr).toSize());
    px.setDevicePixelRatio(dpr);
    px.fill(Qt::transparent);
    QPainter p(&px);
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform | QPainter::TextAntialiasing);
    const QRectF k(0, 0, kenar, kenar);
    QLinearGradient g(k.topLeft(), k.bottomLeft());
    if (tur_ == Tur::Renkli) {
        // Buzlu cam: kendi renkleri olan simgeler için nötr zemin
        g.setColorAt(0, QColor(237, 245, 247, 52));
        g.setColorAt(1, QColor(237, 245, 247, 22));
    } else {
        g.setColorAt(0, renk_.lighter(122));
        g.setColorAt(1, renk_.darker(106));
    }
    p.setPen(Qt::NoPen);
    p.setBrush(g);
    p.drawPath(cizim::superelips(k));
    // İç parlama: üstte ince açık kenar, altta koyulaşan
    QLinearGradient parlama(k.topLeft(), k.bottomLeft());
    parlama.setColorAt(0, QColor(255, 255, 255, 70));
    parlama.setColorAt(0.5, QColor(255, 255, 255, 12));
    parlama.setColorAt(1, QColor(0, 0, 0, 30));
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QBrush(parlama), 1.0));
    p.drawPath(cizim::superelips(k.adjusted(0.5, 0.5, -0.5, -0.5)));
    icerik(p, k, dpr);
    return px;
}

QPixmap SimgeDugmesi::onbellek(qreal dpr) const
{
    if (!onbellek_.isNull() && onbellek_dpr_ == dpr)
        return onbellek_;
    const double kenar = KUTU * o_, pay = PAY * o_;
    const double boy = kenar + 2 * pay;
    QPixmap px((QSizeF(boy, boy) * dpr).toSize());
    px.setDevicePixelRatio(dpr);
    px.fill(Qt::transparent);
    QPainter p(&px);
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    cizim::golge(p, QRectF(pay, pay, kenar, kenar), 4.0 * o_);
    p.drawPixmap(QPointF(pay, pay), yuz(dpr));
    onbellek_ = px;
    onbellek_dpr_ = dpr;
    return px;
}

void SimgeDugmesi::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform | QPainter::TextAntialiasing);
    p.setOpacity(std::clamp(gorunurluk_.konum, 0.0, 1.0));
    const qreal dpr = devicePixelRatioF();
    const QRectF k = kutu();
    const QPointF m = k.center();
    const double s = olcek_.konum;

    p.save();
    p.translate(m);
    p.scale(s, s);
    p.translate(-m);
    p.drawPixmap(QPointF(k.left() - PAY * o_, k.top() - PAY * o_), onbellek(dpr));
    if (isDown()) {  // basılıyken hafif aydınlanma
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(255, 255, 255, 34));
        p.drawPath(cizim::superelips(k));
    }
    if (hasFocus()) {  // klavyeyle gezinmede odak halkası
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(cizim::VURGU, 2.0));
        p.drawPath(cizim::superelips(k.adjusted(-4, -4, 4, 4)));
    }
    p.restore();

    // Ad: okunaklı olsun diye ince gölgeli
    QFont f = font();
    f.setPixelSize(qRound(13 * o_));
    f.setWeight(QFont::Medium);
    p.setFont(f);
    const QString ad = QFontMetricsF(f).elidedText(ad_, Qt::ElideRight, width() - 4);
    const QRectF yazi(0, k.bottom() + 9 * o_, width(), 20 * o_);
    p.setPen(QColor(0, 0, 0, 120));
    p.drawText(yazi.translated(0, 1), Qt::AlignHCenter | Qt::AlignTop, ad);
    p.setPen(cizim::YAZI);
    p.drawText(yazi, Qt::AlignHCenter | Qt::AlignTop, ad);
}

void SimgeDugmesi::olcekle(double o)
{
    if (qFuzzyCompare(o, o_))
        return;
    o_ = o;
    onbellek_ = QPixmap();  // yeni boyda yeniden çizilir
    setFixedSize(sizeHint());
    updateGeometry();
    update();
}
