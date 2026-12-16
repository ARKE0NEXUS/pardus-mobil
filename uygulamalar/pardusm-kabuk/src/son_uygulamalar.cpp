#include "son_uygulamalar.h"

#include "cizim.h"
#include "duzen.h"
#include "gunluk.h"
#include "pencereler.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCall>
#include <QFrame>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLinearGradient>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>
#include <QScroller>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <string>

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

std::string masaustu_kimligi(const std::string &app_id)
{
    if (app_id.size() >= 8 && app_id.compare(app_id.size() - 8, 8, ".desktop") == 0)
        return app_id;
    return app_id + ".desktop";
}

void duzen_temizle(QLayout *duzen)
{
    while (QLayoutItem *oge = duzen->takeAt(0)) {
        if (QWidget *w = oge->widget())
            w->deleteLater();
        delete oge;
    }
}

}  // namespace

// ------------------------------------------------------------------ Kart

SonKart::SonKart(const kabuk::son::Kart &kart, QWidget *ebeveyn) : QWidget(ebeveyn), kart_(kart)
{
    const QString ad = kart_.baslik.empty()
                           ? (kart_.uygulama.empty() ? QStringLiteral("Uygulama")
                                                     : QString::fromStdString(kart_.uygulama))
                           : QString::fromStdString(kart_.baslik);
    setAccessibleName(QStringLiteral("Açık uygulama: %1").arg(ad));
    setFixedSize(228, 348);

    auto *kok = new QVBoxLayout(this);
    kok->setContentsMargins(14, 14, 14, 14);
    kok->setSpacing(10);

    // Üst satır: sabitle ve kapat düğmeleri
    auto *ust = new QHBoxLayout;
    ust->setSpacing(6);
    auto *sabitle = new QPushButton(kart_.sabitli ? QStringLiteral("Sabitli") : QStringLiteral("Sabitle"), this);
    sabitle->setAccessibleName(kart_.sabitli ? QStringLiteral("Sabitlemeyi kaldır")
                                             : QStringLiteral("Uygulamayı sabitle"));
    sabitle->setMinimumHeight(34);
    sabitle->setStyleSheet(kart_.sabitli
        ? QStringLiteral("QPushButton { color: #081213; background: #4DA6B2; border: none;"
                         " border-radius: 12px; padding: 4px 10px; font-size: 12px; font-weight: 600; }")
        : QStringLiteral("QPushButton { color: #C3EAF1; background: rgba(255,255,255,20); border: none;"
                         " border-radius: 12px; padding: 4px 10px; font-size: 12px; }"));
    connect(sabitle, &QPushButton::clicked, this, [this] { Q_EMIT sabitle_istendi(kart_.kimlik); });

    auto *kapat = new QPushButton(QStringLiteral("×"), this);
    kapat->setAccessibleName(QStringLiteral("Uygulamayı kapat"));
    kapat->setFixedSize(34, 34);
    kapat->setStyleSheet(QStringLiteral(
        "QPushButton { color: #EDF5F7; background: rgba(229,107,93,140); border: none; border-radius: 17px;"
        " font-size: 18px; font-weight: 600; }"));
    connect(kapat, &QPushButton::clicked, this, [this] { Q_EMIT kapat_istendi(kart_.kimlik); });

    ust->addWidget(sabitle);
    ust->addStretch(1);
    ust->addWidget(kapat);
    kok->addLayout(ust);

    // Orta önizleme alanı boşluğu (paintEvent simge + vurgu rengini çizer)
    kok->addStretch(1);

    // Alt başlık ve uygulama kimliği
    auto *bas = new QLabel(ad, this);
    bas->setWordWrap(true);
    bas->setMaximumHeight(44);
    bas->setStyleSheet(QStringLiteral("color: #EDF5F7; font-size: 15px; font-weight: 600;"));
    kok->addWidget(bas);

    if (!kart_.uygulama.empty()) {
        auto *alt = new QLabel(QString::fromStdString(kart_.uygulama), this);
        alt->setStyleSheet(QStringLiteral("color: #8FC8D0; font-size: 11px;"));
        kok->addWidget(alt);
    }

    auto *ipucu = new QLabel(QStringLiteral("Kapatmak için yukarı kaydır"), this);
    ipucu->setStyleSheet(QStringLiteral("color: rgba(195,234,241,120); font-size: 11px;"));
    kok->addWidget(ipucu);
}

void SonKart::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    const double oran = std::clamp(1.0 + kayma_y_ / 180.0, 0.25, 1.0);
    p.setOpacity(oran);
    p.translate(0.0, kayma_y_);

    const std::string mk = masaustu_kimligi(kart_.uygulama);
    const QColor vurgu(QString::fromLatin1(kabuk::duzen::RENKLER[kabuk::duzen::renk(mk)]));

    const QRectF dis = QRectF(rect()).adjusted(2.0, 2.0, -2.0, -2.0);
    p.setBrush(QColor(16, 36, 39, 240));
    p.setPen(QPen(kart_.etkin ? QColor(0x4D, 0xA6, 0xB2, 230) : QColor(195, 234, 241, 70),
                  kart_.etkin ? 2.0 : 1.2));
    p.drawRoundedRect(dis, 22.0, 22.0);

    // Orta önizleme penceresi (canlı kare / uygulama rengi + vektör simgesi)
    const QRectF oniz(18.0, 62.0, width() - 36.0, 160.0);
    QLinearGradient grad(oniz.topLeft(), oniz.bottomRight());
    grad.setColorAt(0.0, vurgu.lighter(115));
    grad.setColorAt(1.0, vurgu.darker(145));
    p.setPen(Qt::NoPen);
    p.setBrush(grad);
    p.drawRoundedRect(oniz, 16.0, 16.0);

    const std::string ciz = kabuk::duzen::cizim(mk);
    if (!ciz.empty()) {
        const double b = 60.0;
        cizim::glif(p, ciz, QRectF(oniz.center().x() - b / 2.0, oniz.center().y() - b / 2.0, b, b),
                    cizim::YAZI, 2.2);
    } else {
        const QString harf = kart_.baslik.empty()
                                 ? (kart_.uygulama.empty() ? QStringLiteral("P")
                                                           : QString::fromStdString(kart_.uygulama).left(1).toUpper())
                                 : QString::fromStdString(kart_.baslik).left(1).toUpper();
        QFont f = font();
        f.setPixelSize(44);
        f.setWeight(QFont::Bold);
        p.setFont(f);
        p.setPen(cizim::YAZI);
        p.drawText(oniz, Qt::AlignCenter, harf);
    }
}

void SonKart::mousePressEvent(QMouseEvent *olay)
{
    if (olay->button() == Qt::LeftButton) {
        surukleniyor_ = true;
        baslangic_ = olay->position();
        kayma_y_ = 0.0;
        sure_.start();
    }
    QWidget::mousePressEvent(olay);
}

void SonKart::mouseMoveEvent(QMouseEvent *olay)
{
    if (surukleniyor_) {
        const double dy = olay->position().y() - baslangic_.y();
        kayma_y_ = std::min(0.0, dy);
        update();
    }
    QWidget::mouseMoveEvent(olay);
}

void SonKart::mouseReleaseEvent(QMouseEvent *olay)
{
    if (olay->button() == Qt::LeftButton && surukleniyor_) {
        surukleniyor_ = false;
        const QPointF fark = olay->position() - baslangic_;
        const double dt = std::max(1.0, static_cast<double>(sure_.elapsed()));
        const double vy = fark.y() / dt;
        kayma_y_ = 0.0;
        update();
        if (kabuk::son::yukari_kapatma_mi(fark.y(), vy)) {
            Q_EMIT kapat_istendi(kart_.kimlik);
            return;
        }
        if (std::abs(fark.x()) < 16.0 && std::abs(fark.y()) < 16.0) {
            Q_EMIT secildi(kart_.kimlik);
            return;
        }
    }
    QWidget::mouseReleaseEvent(olay);
}

// ------------------------------------------------------------------ Ekran

SonUygulamalar::SonUygulamalar(Pencereler *pencereler, bool dbus_bagla, QWidget *ebeveyn)
    : QWidget(ebeveyn), pencereler_(pencereler)
{
    setWindowTitle(QStringLiteral("Pardus Mobil son uygulamalar"));
    setAccessibleName(QStringLiteral("Son uygulamalar ekranı"));
    setAttribute(Qt::WA_TranslucentBackground);
    resize(390, 844);

    auto *kok = new QVBoxLayout(this);
    kok->setContentsMargins(18, 42, 18, 32);
    kok->setSpacing(16);

    auto *ust = new QHBoxLayout;
    baslik_ = new QLabel(QStringLiteral("Son Uygulamalar"), this);
    baslik_->setStyleSheet(QStringLiteral("color: #EDF5F7; font-size: 20px; font-weight: 600;"));
    tumunu_kapat_ = new QPushButton(QStringLiteral("Tümünü kapat"), this);
    tumunu_kapat_->setAccessibleName(QStringLiteral("Tüm uygulamaları kapat"));
    tumunu_kapat_->setMinimumHeight(40);
    tumunu_kapat_->setStyleSheet(QStringLiteral(
        "QPushButton { color: #EDF5F7; background: rgba(229,107,93,140); border: none; border-radius: 14px;"
        " padding: 6px 14px; font-size: 13px; font-weight: 600; }"));
    connect(tumunu_kapat_, &QPushButton::clicked, this, [this] {
        if (pencereler_)
            tumunu_kapat(pencereler_->liste());
    });

    auto *kapat = new QPushButton(QStringLiteral("Kapat"), this);
    kapat->setAccessibleName(QStringLiteral("Son uygulamaları kapat"));
    kapat->setMinimumHeight(40);
    kapat->setStyleSheet(QStringLiteral(
        "QPushButton { color: #EDF5F7; background: rgba(255,255,255,24); border: none; border-radius: 14px;"
        " padding: 6px 14px; font-size: 13px; }"));
    connect(kapat, &QPushButton::clicked, this, &SonUygulamalar::Kapat);

    ust->addWidget(baslik_, 1);
    ust->addWidget(tumunu_kapat_);
    ust->addWidget(kapat);
    kok->addLayout(ust);

    kaydirma_ = new QScrollArea(this);
    kaydirma_->setFrameShape(QFrame::NoFrame);
    kaydirma_->setWidgetResizable(true);
    kaydirma_->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    kaydirma_->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    kaydirma_->setAutoFillBackground(false);
    kaydirma_->viewport()->setAutoFillBackground(false);
    QScroller::grabGesture(kaydirma_->viewport(), QScroller::TouchGesture);

    serit_ = new QWidget(kaydirma_);
    serit_->setAutoFillBackground(false);
    serit_duzen_ = new QHBoxLayout(serit_);
    serit_duzen_->setContentsMargins(8, 12, 8, 12);
    serit_duzen_->setSpacing(16);
    kaydirma_->setWidget(serit_);
    kok->addWidget(kaydirma_, 1);

    if (pencereler_) {
        connect(pencereler_, &Pencereler::degisti, this, &SonUygulamalar::pencerelerden_yenile);
        pencerelerden_yenile();
    } else {
        kabuk::PencereListesi bos;
        listeyi_yenile(bos);
    }

    if (dbus_bagla) {
        QDBusConnection bus = QDBusConnection::sessionBus();
        if (bus.isConnected()) {
            dbus_hazir_ = bus.registerService(QStringLiteral("tr.org.pardus.mobil.Son"))
                          && bus.registerObject(QStringLiteral("/tr/org/pardus/mobil/Son"), this,
                                                QDBusConnection::ExportScriptableSlots);
        }
    }
}

void SonUygulamalar::katmanli(bool k)
{
    katmanli_ = k;
    gunluk(QStringLiteral("PARDUSM-SON hazır: layer-shell=%1 dbus=%2 pencere-yönetimi=%3")
               .arg(katmanli_ ? QStringLiteral("evet") : QStringLiteral("hayır"),
                    dbus_hazir_ ? QStringLiteral("evet") : QStringLiteral("hayır"),
                    (pencereler_ && pencereler_->hazir()) ? QStringLiteral("evet") : QStringLiteral("hayır")));
}

void SonUygulamalar::pencerelerden_yenile()
{
    if (!pencereler_)
        return;
    listeyi_yenile(pencereler_->liste());
}

void SonUygulamalar::listeyi_yenile(const kabuk::PencereListesi &liste)
{
    model_.kapananlari_temizle(liste);
    const auto kartlar = model_.kartlar(liste);
    kart_sayisi_ = static_cast<int>(kartlar.size());

    baslik_->setText(kartlar.empty() ? QStringLiteral("Son Uygulamalar")
                                     : QStringLiteral("Son Uygulamalar (%1)").arg(kartlar.size()));
    tumunu_kapat_->setVisible(!model_.kapatilacak_tumu(liste).empty());

    duzen_temizle(serit_duzen_);
    if (kartlar.empty()) {
        auto *kutu = new QWidget(serit_);
        auto *d = new QVBoxLayout(kutu);
        d->setAlignment(Qt::AlignCenter);
        d->setSpacing(14);
        auto *bos = new QLabel(QStringLiteral("Açık uygulama yok"), kutu);
        bos->setAlignment(Qt::AlignCenter);
        bos->setStyleSheet(QStringLiteral("color: rgba(195,234,241,170); font-size: 16px;"));
        auto *don = new QPushButton(QStringLiteral("Ana ekrana dön"), kutu);
        don->setAccessibleName(QStringLiteral("Ana ekrana dön"));
        don->setMinimumHeight(44);
        don->setStyleSheet(QStringLiteral(
            "QPushButton { color: #081213; background: #4DA6B2; border: none; border-radius: 14px;"
            " padding: 8px 20px; font-size: 14px; font-weight: 600; }"));
        connect(don, &QPushButton::clicked, this, &SonUygulamalar::ana_ekrana_don);
        d->addWidget(bos);
        d->addWidget(don, 0, Qt::AlignCenter);
        serit_duzen_->addWidget(kutu, 1);
        return;
    }

    serit_duzen_->addStretch(1);
    for (const auto &k : kartlar) {
        auto *kart = new SonKart(k, serit_);
        connect(kart, &SonKart::secildi, this, &SonUygulamalar::kart_secildi);
        connect(kart, &SonKart::kapat_istendi, this, &SonUygulamalar::kart_kapat);
        connect(kart, &SonKart::sabitle_istendi, this, &SonUygulamalar::kart_sabitle);
        serit_duzen_->addWidget(kart, 0, Qt::AlignVCenter);
    }
    serit_duzen_->addStretch(1);
}

void SonUygulamalar::tumunu_kapat(const kabuk::PencereListesi &liste)
{
    const auto hedefler = model_.kapatilacak_tumu(liste);
    if (pencereler_) {
        for (std::uint32_t id : hedefler)
            pencereler_->kapat(id);
    }
    gunluk(QStringLiteral("PARDUSM-SON tümünü kapat: %1 pencere").arg(hedefler.size()));
    if (model_.sabitli_sayisi() == 0)
        ana_ekrana_don();
}

void SonUygulamalar::kart_secildi(std::uint32_t kimlik)
{
    kabuga_bildir(QStringLiteral("UygulamayaDon"));
    if (pencereler_)
        pencereler_->one_getir(kimlik);
    Kapat();
}

void SonUygulamalar::kart_kapat(std::uint32_t kimlik)
{
    model_.sabitle(kimlik, false);
    if (pencereler_)
        pencereler_->kapat(kimlik);
}

void SonUygulamalar::kart_sabitle(std::uint32_t kimlik)
{
    model_.sabitle_degistir(kimlik);
    pencerelerden_yenile();
}

void SonUygulamalar::ana_ekrana_don()
{
    if (pencereler_)
        pencereler_->kucult_hepsi();
    kabuga_bildir(QStringLiteral("AnaEkranaDon"));
    Kapat();
}

void SonUygulamalar::Ac()
{
    pencerelerden_yenile();
    show();
    raise();
    activateWindow();
    gunluk(QStringLiteral("PARDUSM-SON ekran: açık (kart=%1)").arg(kart_sayisi_));
}

void SonUygulamalar::Kapat()
{
    if (!isVisible())
        return;
    hide();
    gunluk(QStringLiteral("PARDUSM-SON ekran: kapalı"));
}

void SonUygulamalar::Degistir()
{
    if (isVisible())
        Kapat();
    else
        Ac();
}

int SonUygulamalar::AcikSayisi() const
{
    return kart_sayisi_;
}

void SonUygulamalar::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.fillRect(rect(), QColor(8, 18, 19, 230));
}

void SonUygulamalar::keyPressEvent(QKeyEvent *olay)
{
    if (olay->key() == Qt::Key_Escape) {
        Kapat();
        return;
    }
    QWidget::keyPressEvent(olay);
}
