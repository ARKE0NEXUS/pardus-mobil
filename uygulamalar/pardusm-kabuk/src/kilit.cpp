#include "kilit.h"

#include "cizim.h"
#include "dogrulama.h"
#include "duzen.h"
#include "guc.h"
#include "gunluk.h"
#include "kilit_durumu.h"
#include "metin.h"

#include <QCloseEvent>
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDateTime>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QRadialGradient>
#include <QVBoxLayout>

#include <algorithm>
#include <strings.h>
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

KilitEkrani::KilitEkrani(QWidget *ebeveyn) : QWidget(ebeveyn), paylasilan_(std::make_shared<Paylasilan>())
{
    paylasilan_->hedef = this;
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
    parola_->setMaximumWidth(360);
    parola_->setPlaceholderText(QStringLiteral("Parola"));
    parola_->setAccessibleName(QStringLiteral("Parola"));
    parola_->setStyleSheet(QStringLiteral(
        "QLineEdit { min-height: 46px; border-radius: 24px; padding: 0 18px;"
        " border: 1px solid rgba(77,166,178,210); background: rgba(8,18,19,170);"
        " color: #EDF5F7; font-size: 17px; }"));
    parola_->hide();
    connect(parola_, &QLineEdit::returnPressed, this, [this] {
        if (bekliyor_ || ceza_sn_ > 0)
            return;
        pin_ = parola_->text();
        onayla();
    });
    auto *parola_satir = new QHBoxLayout;
    parola_satir->addStretch(1);
    parola_satir->addWidget(parola_, 1);
    parola_satir->addStretch(1);
    dikey->addLayout(parola_satir);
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
    harf_etiket_ = new QLabel(QStringLiteral("<a href='#' style='color:#C3EAF1; text-decoration:none'>"
                                             "Harfli parola</a>"),
                              this);
    harf_etiket_->setAlignment(Qt::AlignHCenter);
    harf_etiket_->setFont(fm);
    connect(harf_etiket_, &QLabel::linkActivated, this, [this] { harf_kipi(!harf_); });
    dikey->addWidget(harf_etiket_);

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
            m << !kilitli_;
            QDBusConnection::systemBus().asyncCall(m);
        } else {
            kilitle();
        }
    });

    durum_yolu_ = kabuk::kilit::varsayilan_durum_yolu();
    const kabuk::kilit::CezaDurumu kayitli = kabuk::kilit::dosyadan_oku(durum_yolu_);
    hata_ = kayitli.hata_sayisi;
    ceza_sn_ = kabuk::kilit::kalan_ceza_sn(kayitli, QDateTime::currentSecsSinceEpoch());
    if (ceza_sn_ > 0) {
        girdi_etkin(false);
        mesaj(QStringLiteral("Çok fazla yanlış deneme: %1 sn bekleyin").arg(ceza_sn_), true);
        ceza_zamani_.start();
    } else {
        mesaj(QStringLiteral("PIN'inizi girin"));
    }

    QDBusConnection oturum_bus = QDBusConnection::sessionBus();
    if (oturum_bus.isConnected()) {
        oturum_bus.registerService(QStringLiteral("tr.org.pardus.mobil.Kilit"));
        oturum_bus.registerObject(QStringLiteral("/tr/org/pardus/mobil/Kilit"), this,
                                  QDBusConnection::ExportScriptableSlots | QDBusConnection::ExportScriptableSignals);
    }

    // Oturuma D-Bus bağlantısı asenkron ve kilit yüzeyi gösterildikten sonra yapılır
    QTimer::singleShot(0, this, &KilitEkrani::oturuma_baglan);
    QTimer::singleShot(1500, this, &KilitEkrani::durum_satiri);
}

KilitEkrani::~KilitEkrani()
{
    {
        const std::lock_guard<std::mutex> g(paylasilan_->kilit);
        paylasilan_->hedef = nullptr;
    }
    pin_temizle();
}

void KilitEkrani::pin_temizle()
{
    if (!pin_.isEmpty()) {
        ::explicit_bzero(static_cast<void *>(pin_.data()), static_cast<std::size_t>(pin_.size()) * sizeof(QChar));
        pin_.clear();
    }
    if (parola_) {
        QString t = parola_->text();
        if (!t.isEmpty())
            ::explicit_bzero(static_cast<void *>(t.data()), static_cast<std::size_t>(t.size()) * sizeof(QChar));
        parola_->clear();
    }
}

void KilitEkrani::girdi_etkin(bool acik)
{
    tus_takimi_->setEnabled(acik);
    parola_->setEnabled(acik);
}

void KilitEkrani::oturuma_baglan()
{
    QDBusConnection sistem = QDBusConnection::systemBus();
    if (!sistem.isConnected())
        return;
    QDBusMessage m = QDBusMessage::createMethodCall(LOGIN, YONETICI_YOL, YONETICI, QStringLiteral("GetSessionByPID"));
    m << static_cast<quint32>(QCoreApplication::applicationPid());
    auto *bekleyen = new QDBusPendingCallWatcher(sistem.asyncCall(m, 3000), this);
    connect(bekleyen, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *w) {
        const QDBusPendingReply<QDBusObjectPath> yol = *w;
        w->deleteLater();
        if (yol.isValid()) {
            oturum_ = yol.value().path();
            QDBusConnection bus = QDBusConnection::systemBus();
            bus.connect(LOGIN, oturum_, OTURUM, QStringLiteral("Lock"), this, SLOT(kilitle()));
            bus.connect(LOGIN, oturum_, OTURUM, QStringLiteral("Unlock"), this, SLOT(disaridan_ac()));
            kilit_ipucu(kilitli_);
        } else {
            gunluk(QStringLiteral("PARDUSM-KILIT uyarı: logind oturumu bulunamadı: %1").arg(yol.error().message()));
        }
    });
    // logind güç düğmesini kapatma olarak işlemesin; kararı kilit ekranı verir
    if (guc_->aygit_sayisi() > 0) {
        QDBusMessage e = QDBusMessage::createMethodCall(LOGIN, YONETICI_YOL, YONETICI, QStringLiteral("Inhibit"));
        e << QStringLiteral("handle-power-key") << QStringLiteral("Pardus Mobil kabuğu")
          << QStringLiteral("Güç düğmesi ekranı kilitler, basılı tutmak kapatır") << QStringLiteral("block");
        auto *engel_bek = new QDBusPendingCallWatcher(sistem.asyncCall(e, 3000), this);
        connect(engel_bek, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *w) {
            const QDBusPendingReply<QDBusUnixFileDescriptor> engel = *w;
            w->deleteLater();
            if (engel.isValid())
                guc_engeli_ = engel.value();
            else
                gunluk(QStringLiteral("PARDUSM-KILIT uyarı: güç düğmesi alınamadı: %1").arg(engel.error().message()));
        });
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
    ++deneme_id_;
    kilitli_ = true;
    bekliyor_ = false;
    harf_kipi(false);
    girdi_etkin(ceza_sn_ == 0);
    if (ceza_sn_ == 0)
        mesaj(QStringLiteral("PIN'inizi girin"));
    show();
    raise();
    activateWindow();
    setFocus();
    kilit_ipucu(true);
    Q_EMIT KilitDegisti(true);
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
    ++deneme_id_;
    kilitli_ = false;
    bekliyor_ = false;
    hata_ = 0;
    ceza_sn_ = 0;
    ceza_zamani_.stop();
    kabuk::kilit::dosyayi_temizle(durum_yolu_);
    girdi_etkin(true);
    pin_temizle();
    static_cast<Noktalar *>(noktalar_)->ayarla(0, 0);
    hide();
    kilit_ipucu(false);
    Q_EMIT KilitDegisti(false);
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
    girdi_etkin(false);
    mesaj(QStringLiteral("Denetleniyor…"));
    const std::uint64_t kimlik = ++deneme_id_;
    const std::string kullanici = dogrulama::kullanici();
    std::string parola = pin_.toStdString();
    pin_temizle();
    static_cast<Noktalar *>(noktalar_)->ayarla(0, 0);
    auto paylasilan = paylasilan_;
    // PAM yanlış parolada bilerek bekletir: arayüz donmasın diye ayrı iş parçacığı;
    // mutex korumalı paylasilan_ ile kapanışta yarış (UAF) ve eski yanıt yarışı engellenir.
    std::thread([paylasilan = std::move(paylasilan), kimlik, kullanici, parola = std::move(parola)]() mutable {
        const bool dogru = dogrulama::dogru_mu(kullanici, parola);
        if (!parola.empty())
            ::explicit_bzero(parola.data(), parola.size());
        const std::lock_guard<std::mutex> g(paylasilan->kilit);
        if (paylasilan->hedef)
            QMetaObject::invokeMethod(paylasilan->hedef, "dogrulandi", Qt::QueuedConnection,
                                      Q_ARG(quint64, static_cast<quint64>(kimlik)), Q_ARG(bool, dogru));
    }).detach();
}

void KilitEkrani::dogrulandi(quint64 deneme_id, bool dogru)
{
    if (!kilitli_ || deneme_id != deneme_id_)
        return;
    bekliyor_ = false;
    if (dogru) {
        gunluk(QStringLiteral("PARDUSM-KILIT açıldı"));
        ac();
        return;
    }
    const std::int64_t simdi = QDateTime::currentSecsSinceEpoch();
    const kabuk::kilit::CezaDurumu yeni = kabuk::kilit::yanlis_deneme_ekle({hata_, 0}, simdi);
    hata_ = yeni.hata_sayisi;
    kabuk::kilit::dosyaya_yaz(durum_yolu_, yeni);
    pin_temizle();
    salla();
    gunluk(QStringLiteral("PARDUSM-KILIT yanlış parola (%1. deneme)").arg(hata_));
    const int sure = kabuk::kilit::kalan_ceza_sn(yeni, simdi);
    if (sure > 0) {
        ceza_sn_ = sure;
        girdi_etkin(false);
        mesaj(QStringLiteral("Çok fazla yanlış deneme: %1 sn bekleyin").arg(ceza_sn_), true);
        ceza_zamani_.start();
    } else {
        girdi_etkin(true);
        mesaj(harf_ ? QStringLiteral("Yanlış parola") : QStringLiteral("Yanlış PIN"), true);
        if (harf_)
            parola_->setFocus();
    }
}

void KilitEkrani::ceza_adim()
{
    if (ceza_sn_ > 0)
        --ceza_sn_;
    if (ceza_sn_ <= 0) {
        ceza_sn_ = 0;
        ceza_zamani_.stop();
        girdi_etkin(!bekliyor_);
        mesaj(harf_ ? QStringLiteral("Parolanızı yazın") : QStringLiteral("PIN'inizi girin"));
        if (harf_ && !bekliyor_)
            parola_->setFocus();
        return;
    }
    mesaj(QStringLiteral("Çok fazla yanlış deneme: %1 sn bekleyin").arg(ceza_sn_), true);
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
    pin_temizle();
    static_cast<Noktalar *>(noktalar_)->ayarla(0, 0);
    tus_takimi_->setVisible(!acik);
    noktalar_->setVisible(!acik);
    parola_->setVisible(acik);
    if (harf_etiket_)
        harf_etiket_->setText(QStringLiteral("<a href='#' style='color:#C3EAF1; text-decoration:none'>%1</a>")
                                  .arg(acik ? QStringLiteral("PIN tuşları") : QStringLiteral("Harfli parola")));
    if (acik && ceza_sn_ == 0 && !bekliyor_)
        parola_->setFocus();
    else if (!acik)
        setFocus();
    if (ceza_sn_ == 0 && !bekliyor_)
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

void KilitEkrani::closeEvent(QCloseEvent *olay)
{
    if (kilitli_) {
        olay->ignore();
        return;
    }
    QWidget::closeEvent(olay);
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
