#include "kilit.h"

#include "cizim.h"
#include "dogrulama.h"
#include "duzen.h"
#include "guc.h"
#include "gunluk.h"
#include "metin.h"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusReply>
#include <QDateTime>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPointer>
#include <QRadialGradient>
#include <QVBoxLayout>

#include <algorithm>
#include <thread>

namespace {

const QString LOGIN = QStringLiteral("org.freedesktop.login1");
const QString YONETICI_YOL = QStringLiteral("/org/freedesktop/login1");
const QString YONETICI = QStringLiteral("org.freedesktop.login1.Manager");
const QString OTURUM = QStringLiteral("org.freedesktop.login1.Session");
constexpr qint64 KAPATMA_SURESI_MS = 2000;

// Girilen PIN'in noktaları; yanlışta yayla sallanır
class Noktalar : public QWidget
{
public:
    explicit Noktalar(QWidget *ebeveyn) : QWidget(ebeveyn) { setFixedHeight(28); }
    void ayarla(int sayi, double kayma)
    {
        sayi_ = sayi;
        kayma_ = kayma;
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const int goster = std::max(sayi_, 4);
        const double cap = 12, ara = 14;
        const double gen = goster * cap + (goster - 1) * ara;
        double x = (width() - gen) / 2.0 + kayma_;
        for (int i = 0; i < goster; ++i) {
            const QRectF r(x, (height() - cap) / 2.0, cap, cap);
            if (i < sayi_) {
                p.setPen(Qt::NoPen);
                p.setBrush(cizim::YAZI);
            } else {
                p.setPen(QPen(QColor(195, 234, 241, 110), 1.5));
                p.setBrush(Qt::NoBrush);
            }
            p.drawEllipse(r);
            x += cap + ara;
        }
    }

private:
    int sayi_ = 0;
    double kayma_ = 0;
};

}  // namespace

// ------------------------------------------------------------------ tuş

TusDugmesi::TusDugmesi(const QString &metin, const char *cizim, int cap, QWidget *ebeveyn)
    : QAbstractButton(ebeveyn), cizim_(cizim), cap_(cap)
{
    setText(metin);
    setAccessibleName(metin.isEmpty() ? QStringLiteral("tuş") : metin);
    setFocusPolicy(Qt::NoFocus);
    setFixedSize(cap, cap);
    zaman_.setTimerType(Qt::PreciseTimer);
    zaman_.setInterval(16);
    connect(&zaman_, &QTimer::timeout, this, [this] {
        if (yay_.ilerlet(olcek_, saat_.restart() / 1000.0, 0.0008))
            zaman_.stop();
        update();
    });
    const auto hedefle = [this](double h) {
        olcek_.hedef = h;
        if (!zaman_.isActive()) {
            saat_.start();
            zaman_.start();
        }
    };
    connect(this, &QAbstractButton::pressed, this, [hedefle] { hedefle(0.88); });
    connect(this, &QAbstractButton::released, this, [hedefle] { hedefle(1.0); });
}

void TusDugmesi::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    const QPointF m(width() / 2.0, height() / 2.0);
    p.translate(m);
    p.scale(olcek_.konum, olcek_.konum);
    p.translate(-m);
    const QRectF r = QRectF(rect()).adjusted(1, 1, -1, -1);
    p.setPen(QPen(QColor(195, 234, 241, isEnabled() ? 46 : 20), 1.0));
    p.setBrush(QColor(237, 245, 247, isDown() ? 70 : 20));
    p.drawEllipse(r);
    const QColor renk = isEnabled() ? cizim::YAZI : QColor(237, 245, 247, 90);
    if (cizim_) {
        const double b = cap_ * 0.36;
        cizim::glif(p, cizim_, QRectF(m.x() - b / 2, m.y() - b / 2, b, b), renk, 2.0);
    } else {
        QFont f = font();
        f.setPixelSize(qRound(cap_ * 0.4));
        f.setWeight(QFont::Light);
        p.setFont(f);
        p.setPen(renk);
        p.drawText(r, Qt::AlignCenter, text());
    }
}

// ------------------------------------------------------------------ kilit ekranı

KilitEkrani::KilitEkrani(QWidget *ebeveyn) : QWidget(ebeveyn)
{
    setWindowTitle(QStringLiteral("Pardus Mobil kilit ekranı"));
    setAttribute(Qt::WA_OpaquePaintEvent);
    resize(390, 844);
    QPalette pal = palette();
    pal.setColor(QPalette::WindowText, cizim::YAZI);
    setPalette(pal);

    auto *dikey = new QVBoxLayout(this);
    dikey->setContentsMargins(24, 90, 24, 36);
    dikey->setSpacing(0);

    saat_ = new QLabel(this);
    saat_->setAlignment(Qt::AlignHCenter);
    QFont fs = font();
    fs.setPixelSize(76);
    fs.setWeight(QFont::Light);
    fs.setLetterSpacing(QFont::AbsoluteSpacing, -2);
    saat_->setFont(fs);
    tarih_ = new QLabel(this);
    tarih_->setAlignment(Qt::AlignHCenter);
    QFont ft = font();
    ft.setPixelSize(17);
    tarih_->setFont(ft);
    QPalette pt = tarih_->palette();
    pt.setColor(QPalette::WindowText, cizim::IKINCIL);
    tarih_->setPalette(pt);
    dikey->addWidget(saat_);
    dikey->addSpacing(8);
    dikey->addWidget(tarih_);
    dikey->addStretch(1);

    mesaj_ = new QLabel(this);
    mesaj_->setAlignment(Qt::AlignHCenter);
    QFont fm = font();
    fm.setPixelSize(15);
    mesaj_->setFont(fm);
    dikey->addWidget(mesaj_);
    dikey->addSpacing(14);

    noktalar_ = new Noktalar(this);
    dikey->addWidget(noktalar_);
    parola_ = new QLineEdit(this);
    parola_->setEchoMode(QLineEdit::Password);
    parola_->setAlignment(Qt::AlignCenter);
    parola_->setPlaceholderText(QStringLiteral("Parola"));
    parola_->setStyleSheet(QStringLiteral(
        "QLineEdit { min-height: 46px; border-radius: 24px; padding: 0 18px;"
        " border: 1px solid rgba(77,166,178,210); background: rgba(8,18,19,170);"
        " color: #EDF5F7; font-size: 17px; }"));
    parola_->hide();
    connect(parola_, &QLineEdit::returnPressed, this, [this] {
        pin_ = parola_->text();
        onayla();
    });
    dikey->addWidget(parola_);
    dikey->addSpacing(24);

    // Tuş takımı: 1-9, sil, 0, onay
    tus_takimi_ = new QWidget(this);
    auto *izgara = new QGridLayout(tus_takimi_);
    izgara->setContentsMargins(0, 0, 0, 0);
    izgara->setHorizontalSpacing(22);
    izgara->setVerticalSpacing(16);
    constexpr int CAP = 76;
    for (int i = 1; i <= 9; ++i) {
        auto *t = new TusDugmesi(QString::number(i), nullptr, CAP, tus_takimi_);
        connect(t, &QAbstractButton::clicked, this, [this, i] { tus(QChar(u'0' + i)); });
        izgara->addWidget(t, (i - 1) / 3, (i - 1) % 3);
    }
    auto *sil_t = new TusDugmesi(QStringLiteral("Sil"), kabuk::duzen::SIL_CIZIMI, CAP, tus_takimi_);
    connect(sil_t, &QAbstractButton::clicked, this, &KilitEkrani::sil);
    auto *sifir = new TusDugmesi(QStringLiteral("0"), nullptr, CAP, tus_takimi_);
    connect(sifir, &QAbstractButton::clicked, this, [this] { tus(QChar(u'0')); });
    auto *onay = new TusDugmesi(QStringLiteral("Kilidi aç"), kabuk::duzen::ONAY_CIZIMI, CAP, tus_takimi_);
    connect(onay, &QAbstractButton::clicked, this, &KilitEkrani::onayla);
    izgara->addWidget(sil_t, 3, 0);
    izgara->addWidget(sifir, 3, 1);
    izgara->addWidget(onay, 3, 2);
    auto *orta = new QHBoxLayout;
    orta->addStretch(1);
    orta->addWidget(tus_takimi_);
    orta->addStretch(1);
    dikey->addLayout(orta);
    dikey->addSpacing(18);

    // Harfli parola kipi (ekran klavyesiyle)
    auto *harf = new QLabel(QStringLiteral("<a href='#' style='color:#C3EAF1; text-decoration:none'>"
                                           "Harfli parola</a>"),
                            this);
    harf->setAlignment(Qt::AlignHCenter);
    harf->setFont(fm);
    connect(harf, &QLabel::linkActivated, this, [this, harf] {
        harf_kipi(!harf_);
        harf->setText(QStringLiteral("<a href='#' style='color:#C3EAF1; text-decoration:none'>%1</a>")
                          .arg(harf_ ? QStringLiteral("PIN tuşları") : QStringLiteral("Harfli parola")));
    });
    dikey->addWidget(harf);

    saati_yaz();
    saat_zamani_.setInterval(2000);
    connect(&saat_zamani_, &QTimer::timeout, this, &KilitEkrani::saati_yaz);
    saat_zamani_.start();
    ceza_zamani_.setInterval(1000);
    connect(&ceza_zamani_, &QTimer::timeout, this, &KilitEkrani::ceza_adim);
    salla_zamani_.setTimerType(Qt::PreciseTimer);
    salla_zamani_.setInterval(16);
    connect(&salla_zamani_, &QTimer::timeout, this, [this] {
        if (sallanma_.ilerlet(kayma_, salla_saati_.restart() / 1000.0, 0.4))
            salla_zamani_.stop();
        static_cast<Noktalar *>(noktalar_)->ayarla(pin_.size(), kayma_.konum);
    });

    // Güç düğmesi: kısa = kilitle, uzun = kapat
    guc_ = new GucDugmesi(this);
    connect(guc_, &GucDugmesi::birakildi, this, [this](qint64 ms) {
        if (ms >= KAPATMA_SURESI_MS) {
            gunluk(QStringLiteral("PARDUSM-KILIT güç düğmesi uzun basıldı: kapatılıyor"));
            QDBusMessage m = QDBusMessage::createMethodCall(LOGIN, YONETICI_YOL, YONETICI, QStringLiteral("PowerOff"));
            m << true;
            QDBusConnection::systemBus().asyncCall(m);
        } else {
            kilitle();
        }
    });

    oturuma_baglan();
    mesaj(QStringLiteral("PIN'inizi girin"));
    QTimer::singleShot(1500, this, &KilitEkrani::durum_satiri);
}

void KilitEkrani::oturuma_baglan()
{
    QDBusConnection sistem = QDBusConnection::systemBus();
    QDBusMessage m = QDBusMessage::createMethodCall(LOGIN, YONETICI_YOL, YONETICI, QStringLiteral("GetSessionByPID"));
    m << static_cast<quint32>(QCoreApplication::applicationPid());
    const QDBusReply<QDBusObjectPath> yol = sistem.call(m, QDBus::Block, 3000);
    if (yol.isValid()) {
        oturum_ = yol.value().path();
        sistem.connect(LOGIN, oturum_, OTURUM, QStringLiteral("Lock"), this, SLOT(kilitle()));
        sistem.connect(LOGIN, oturum_, OTURUM, QStringLiteral("Unlock"), this, SLOT(disaridan_ac()));
    } else {
        gunluk(QStringLiteral("PARDUSM-KILIT uyarı: logind oturumu bulunamadı: %1").arg(yol.error().message()));
    }
    // logind güç düğmesini kapatma olarak işlemesin; kararı kilit ekranı verir
    if (guc_->aygit_sayisi() > 0) {
        QDBusMessage e = QDBusMessage::createMethodCall(LOGIN, YONETICI_YOL, YONETICI, QStringLiteral("Inhibit"));
        e << QStringLiteral("handle-power-key") << QStringLiteral("Pardus Mobil kabuğu")
          << QStringLiteral("Güç düğmesi ekranı kilitler, basılı tutmak kapatır") << QStringLiteral("block");
        const QDBusReply<QDBusUnixFileDescriptor> engel = sistem.call(e, QDBus::Block, 3000);
        if (engel.isValid())
            guc_engeli_ = engel.value();
        else
            gunluk(QStringLiteral("PARDUSM-KILIT uyarı: güç düğmesi alınamadı: %1").arg(engel.error().message()));
    }
}

void KilitEkrani::kilit_ipucu(bool kilitli)
{
    if (oturum_.isEmpty())
        return;
    QDBusMessage m = QDBusMessage::createMethodCall(LOGIN, oturum_, OTURUM, QStringLiteral("SetLockedHint"));
    m << kilitli;
    QDBusConnection::systemBus().asyncCall(m);
}

void KilitEkrani::kilitle()
{
    if (kilitli_)
        return;
    kilitli_ = true;
    pin_.clear();
    parola_->clear();
    static_cast<Noktalar *>(noktalar_)->ayarla(0, 0);
    if (ceza_sn_ == 0)
        mesaj(QStringLiteral("PIN'inizi girin"));
    show();
    raise();
    activateWindow();
    setFocus();
    kilit_ipucu(true);
    gunluk(QStringLiteral("PARDUSM-KILIT kilitlendi"));
}

void KilitEkrani::disaridan_ac()
{
    if (kilitli_) {
        gunluk(QStringLiteral("PARDUSM-KILIT dışarıdan açıldı (logind)"));
        ac();
    }
}

void KilitEkrani::ac()
{
    kilitli_ = false;
    hata_ = 0;
    pin_.clear();
    parola_->clear();
    hide();
    kilit_ipucu(false);
}

void KilitEkrani::tus(QChar c)
{
    if (!kilitli_ || bekliyor_ || ceza_sn_ > 0 || pin_.size() >= 32)
        return;
    pin_.append(c);
    static_cast<Noktalar *>(noktalar_)->ayarla(pin_.size(), kayma_.konum);
}

void KilitEkrani::sil()
{
    if (bekliyor_ || pin_.isEmpty())
        return;
    pin_.chop(1);
    static_cast<Noktalar *>(noktalar_)->ayarla(pin_.size(), kayma_.konum);
}

void KilitEkrani::onayla()
{
    if (!kilitli_ || bekliyor_ || ceza_sn_ > 0 || pin_.isEmpty())
        return;
    bekliyor_ = true;
    mesaj(QStringLiteral("Denetleniyor…"));
    const std::string kullanici = dogrulama::kullanici();
    std::string parola = pin_.toStdString();
    QPointer<KilitEkrani> ben(this);
    // PAM yanlış parolada bilerek bekletir: arayüz donmasın diye ayrı iş parçacığı
    std::thread([ben, kullanici, parola]() mutable {
        const bool dogru = dogrulama::dogru_mu(kullanici, parola);
        std::fill(parola.begin(), parola.end(), '\0');
        // Sonuç ana iş parçacığına sıralı bağlantıyla döner (yuva adıyla: işlev nesnesi yok)
        if (ben)
            QMetaObject::invokeMethod(ben.data(), "dogrulandi", Qt::QueuedConnection, Q_ARG(bool, dogru));
    }).detach();
}

void KilitEkrani::dogrulandi(bool dogru)
{
    bekliyor_ = false;
    if (dogru) {
        gunluk(QStringLiteral("PARDUSM-KILIT açıldı"));
        ac();
        return;
    }
    ++hata_;
    pin_.clear();
    parola_->clear();
    salla();
    gunluk(QStringLiteral("PARDUSM-KILIT yanlış parola (%1. deneme)").arg(hata_));
    if (hata_ >= 3) {
        // 5, 10, 20 … sn; en çok 5 dk
        ceza_sn_ = std::min(300, 5 << std::min(hata_ - 3, 6));
        ceza_adim();
        ceza_zamani_.start();
    } else {
        mesaj(harf_ ? QStringLiteral("Yanlış parola") : QStringLiteral("Yanlış PIN"), true);
    }
}

void KilitEkrani::ceza_adim()
{
    if (ceza_sn_ <= 0) {
        ceza_zamani_.stop();
        mesaj(QStringLiteral("PIN'inizi girin"));
        return;
    }
    mesaj(QStringLiteral("Çok fazla yanlış deneme: %1 sn bekleyin").arg(ceza_sn_), true);
    tus_takimi_->setEnabled(false);
    --ceza_sn_;
    if (ceza_sn_ == 0)
        QTimer::singleShot(1000, this, [this] {
            tus_takimi_->setEnabled(true);
            ceza_adim();
        });
}

void KilitEkrani::salla()
{
    kayma_ = kabuk::Deger(0.0, 0.0);
    kayma_.hiz = 1400.0;
    salla_saati_.start();
    salla_zamani_.start();
}

void KilitEkrani::harf_kipi(bool acik)
{
    harf_ = acik;
    pin_.clear();
    static_cast<Noktalar *>(noktalar_)->ayarla(0, 0);
    tus_takimi_->setVisible(!acik);
    noktalar_->setVisible(!acik);
    parola_->setVisible(acik);
    if (acik)
        parola_->setFocus();
    else
        setFocus();
    mesaj(acik ? QStringLiteral("Parolanızı yazın") : QStringLiteral("PIN'inizi girin"));
}

void KilitEkrani::saati_yaz()
{
    const QDateTime s = QDateTime::currentDateTime();
    saat_->setText(QString::fromStdString(kabuk::metin::saat(s.time().hour(), s.time().minute())));
    const QDate g = s.date();
    tarih_->setText(QString::fromStdString(kabuk::metin::tarih(g.dayOfWeek(), g.day(), g.month())));
}

void KilitEkrani::mesaj(const QString &m, bool hata)
{
    mesaj_->setText(m);
    QPalette p = mesaj_->palette();
    p.setColor(QPalette::WindowText, hata ? QColor(0xF2, 0x9C, 0x8F) : cizim::IKINCIL);
    mesaj_->setPalette(p);
}

void KilitEkrani::keyPressEvent(QKeyEvent *olay)
{
    if (harf_) {
        QWidget::keyPressEvent(olay);
        return;
    }
    const int k = olay->key();
    if (k >= Qt::Key_0 && k <= Qt::Key_9)
        tus(QChar(u'0' + (k - Qt::Key_0)));
    else if (k == Qt::Key_Backspace)
        sil();
    else if (k == Qt::Key_Return || k == Qt::Key_Enter)
        onayla();
    else
        QWidget::keyPressEvent(olay);
}

void KilitEkrani::resizeEvent(QResizeEvent *olay)
{
    QWidget::resizeEvent(olay);
    // Tablet ve akıllı tahtada tuşlar ve saat büyür
    const int kisa = std::min(width(), height());
    const int cap = kisa >= 900 ? 104 : (kisa >= 600 ? 90 : 76);
    for (TusDugmesi *t : tus_takimi_->findChildren<TusDugmesi *>())
        t->boyutla(cap);
    QFont fs = saat_->font();
    fs.setPixelSize(kisa >= 900 ? 112 : (kisa >= 600 ? 92 : 76));
    saat_->setFont(fs);
    if (auto *d = qobject_cast<QVBoxLayout *>(layout()))
        d->setContentsMargins(24, std::max(40, height() * 11 / 100), 24, std::max(24, height() * 4 / 100));
}

void KilitEkrani::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    const double w = width(), h = height();
    p.fillRect(rect(), cizim::ZEMIN);
    // Ana ekranın zemininin koyu, sakin hali
    QRadialGradient g(QPointF(0, 0), 1.0);
    g.setColorAt(0.0, QColor(0x24, 0x52, 0x58));
    g.setColorAt(0.55, QColor(0x0E, 0x21, 0x23));
    g.setColorAt(1.0, cizim::ZEMIN);
    QBrush f(g);
    QTransform d = QTransform::fromTranslate(0.5 * w, 0.0);
    d.scale(1.1 * w, 0.75 * h);
    f.setTransform(d);
    p.fillRect(rect(), f);
    // Saatin üstünde küçük kilit işareti
    cizim::glif(p, kabuk::duzen::KILIT_CIZIMI, QRectF(w / 2 - 10, std::max(14.0, h * 0.06) - 10, 20, 20),
                cizim::IKINCIL, 1.8);
}

void KilitEkrani::durum_satiri()
{
    gunluk(QStringLiteral("PARDUSM-KILIT hazır: layer-shell=%1 kilitli=%2 oturum=%3 güç-düğmesi=%4 kullanıcı=%5")
               .arg(katmanli_ ? QStringLiteral("evet") : QStringLiteral("hayır"),
                    kilitli_ ? QStringLiteral("evet") : QStringLiteral("hayır"),
                    oturum_.isEmpty() ? QStringLiteral("-") : oturum_)
               .arg(guc_->aygit_sayisi())
               .arg(QString::fromStdString(dogrulama::kullanici())));
}
