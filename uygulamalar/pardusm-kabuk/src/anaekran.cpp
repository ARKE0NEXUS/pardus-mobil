#include "anaekran.h"

#include "cizim.h"
#include "gunluk.h"
#include "duzen.h"
#include "katman.h"
#include "masaustu.h"
#include "metin.h"
#include "panel.h"
#include "pencereler.h"
#include "simge.h"

#include <QAction>
#include <QDBusConnection>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QGridLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QProcess>
#include <QRadialGradient>
#include <QScreen>
#include <QScrollArea>
#include <QScrollBar>
#include <QScroller>
#include <QScrollerProperties>
#include <QVBoxLayout>
#include <QWindow>

#include <algorithm>
#include <cctype>
#include <cstdio>

namespace {

// Bir çizimin 1×, 2× ve 3× resimlerinden simge: her ekran ölçeğinde keskin
QIcon glif_simgesi(const char *d, int boy, const QColor &renk)
{
    QIcon s;
    for (qreal dpr : {1.0, 2.0, 3.0})
        s.addPixmap(cizim::glif_resmi(d, boy, dpr, renk));
    return s;
}

QRectF ara(const QRectF &a, const QRectF &b, double t)
{
    return {a.x() + (b.x() - a.x()) * t, a.y() + (b.y() - a.y()) * t, a.width() + (b.width() - a.width()) * t,
            a.height() + (b.height() - a.height()) * t};
}

}  // namespace

// ------------------------------------------------------------------ açılış geçişi

AcilisKatmani::AcilisKatmani(QWidget *ebeveyn) : QWidget(ebeveyn)
{
    hide();
    setAttribute(Qt::WA_TransparentForMouseEvents);
    zaman_.setTimerType(Qt::PreciseTimer);
    zaman_.setInterval(16);
    connect(&zaman_, &QTimer::timeout, this, [this] { adim(); });
    bekle_.setSingleShot(true);
    bekle_.setInterval(900);  // uygulama penceresi bu sürede üstte açılır
    connect(&bekle_, &QTimer::timeout, this, [this] {
        sonuyor_ = true;
        saydamlik_.hedef = 0.0;
        saat_.restart();
        zaman_.start();
    });
}

void AcilisKatmani::baslat(const QRectF &kaynak, const QColor &renk, const QPixmap &yuz)
{
    kaynak_ = kaynak;
    renk_ = renk;
    yuz_ = yuz;
    ilerleme_ = kabuk::Deger(0.0, 1.0);
    saydamlik_ = kabuk::Deger(1.0, 1.0);
    sonuyor_ = false;
    bekle_.stop();
    setGeometry(parentWidget()->rect());
    raise();
    show();
    saat_.start();
    zaman_.start();
}

void AcilisKatmani::adim()
{
    const double dt = saat_.restart() / 1000.0;
    const bool yerlesti = yay_.ilerlet(ilerleme_, dt, 0.0008);
    const bool sondu = sonme_.ilerlet(saydamlik_, dt, 0.002);
    if (sonuyor_ && sondu) {
        zaman_.stop();
        hide();
        return;
    }
    if (!sonuyor_ && yerlesti) {
        zaman_.stop();
        bekle_.start();
    }
    update();
}

void AcilisKatmani::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    p.setOpacity(std::clamp(saydamlik_.konum, 0.0, 1.0));
    const double t = ilerleme_.konum;
    const QRectF r = ara(kaynak_, QRectF(rect()), t);
    const double yaricap = std::max(0.0, 18.0 * (1.0 - t));
    QLinearGradient g(r.topLeft(), r.bottomLeft());
    g.setColorAt(0, renk_.lighter(122));
    g.setColorAt(1, renk_.darker(106));
    p.setPen(Qt::NoPen);
    p.setBrush(g);
    p.drawRoundedRect(r, yaricap, yaricap);
    // Simge ortada büyüyerek kalır, sonra silikleşir
    const double taban = yuz_.isNull() ? SimgeDugmesi::KUTU : yuz_.width() / yuz_.devicePixelRatio();
    const double boy = taban * (1.0 + 0.6 * std::clamp(t, 0.0, 1.2));
    p.setOpacity(p.opacity() * std::clamp(1.0 - 0.5 * t, 0.0, 1.0));
    p.drawPixmap(QRectF(r.center().x() - boy / 2, r.center().y() - boy / 2, boy, boy), yuz_, QRectF(yuz_.rect()));
}

// ------------------------------------------------------------------ ana ekran

AnaEkran::AnaEkran(Pencereler *pencereler, QWidget *ebeveyn) : QWidget(ebeveyn), pencereler_(pencereler)
{
    setWindowTitle(QStringLiteral("Pardus Mobil"));
    setAttribute(Qt::WA_OpaquePaintEvent);
    resize(390, 844);
    QPalette pal = palette();
    pal.setColor(QPalette::Window, cizim::ZEMIN);
    pal.setColor(QPalette::WindowText, cizim::YAZI);
    setPalette(pal);

    dikey_ = new QVBoxLayout(this);
    dikey_->setContentsMargins(0, 110, 0, 0);
    dikey_->setSpacing(0);

    // Saat ve tarih (dokununca Saat / Takvim uygulaması)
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
    saat_->installEventFilter(this);
    tarih_->installEventFilter(this);
    dikey_->addWidget(saat_);
    dikey_->addSpacing(10);
    dikey_->addWidget(tarih_);
    dikey_->addSpacing(40);

    // Arama (açılışta otomatik odak alıp ekran klavyesini açmasın)
    arama_ = new QLineEdit(this);
    arama_->setFocusPolicy(Qt::ClickFocus);
    arama_->setPlaceholderText(QStringLiteral("Uygulama ara"));
    arama_->setAccessibleName(QStringLiteral("Uygulama ara"));
    arama_->setStyleSheet(QStringLiteral(
        "QLineEdit { min-height: 46px; border-radius: 24px; padding: 0 10px;"
        " border: 1px solid rgba(195,234,241,56); background: rgba(8,18,19,115);"
        " color: #C3EAF1; font-size: 15px; selection-background-color: #4DA6B2; }"
        "QLineEdit:focus { border: 1px solid rgba(77,166,178,210); background: rgba(8,18,19,170); }"));
    QPalette pa = arama_->palette();
    pa.setColor(QPalette::PlaceholderText, QColor(195, 234, 241, 160));
    arama_->setPalette(pa);
    arama_->addAction(glif_simgesi(kabuk::duzen::ARAMA_CIZIMI, 18, cizim::IKINCIL), QLineEdit::LeadingPosition);
    temizle_ = arama_->addAction(glif_simgesi(kabuk::duzen::TEMIZLE_CIZIMI, 16, cizim::IKINCIL),
                                 QLineEdit::TrailingPosition);
    temizle_->setVisible(false);
    connect(temizle_, &QAction::triggered, arama_, &QLineEdit::clear);
    connect(arama_, &QLineEdit::textChanged, this, [this](const QString &t) {
        temizle_->setVisible(!t.isEmpty());
        yerlestir();
        kaydirma_->verticalScrollBar()->setValue(0);
    });
    connect(arama_, &QLineEdit::returnPressed, this, [this] {
        for (SimgeDugmesi *s : simgeler_)
            if (s->isVisible()) {
                ac(s);
                return;
            }
    });
    auto *satir = new QHBoxLayout;
    satir->setContentsMargins(24, 0, 24, 0);
    // Geniş ekranda arama kutusu ortada ve sınırlı genişlikte kalır
    satir->addStretch(1);
    satir->addWidget(arama_, 12);
    satir->addStretch(1);
    dikey_->addLayout(satir);
    dikey_->addSpacing(18);

    // Uygulama ızgarası: 4 sütun, parmakla kinetik kaydırma (yaylı taşma)
    kaydirma_ = new QScrollArea(this);
    kaydirma_->setFrameShape(QFrame::NoFrame);
    kaydirma_->setWidgetResizable(true);
    kaydirma_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    kaydirma_->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    kaydirma_->setAutoFillBackground(false);
    kaydirma_->viewport()->setAutoFillBackground(false);
    izgara_ = new QWidget;
    izgara_->setAutoFillBackground(false);
    duzen_ = new QGridLayout(izgara_);
    duzen_->setContentsMargins(14, 4, 14, 48);
    duzen_->setHorizontalSpacing(0);
    duzen_->setVerticalSpacing(10);
    duzen_->setAlignment(Qt::AlignTop);
    for (int c = 0; c < 10; ++c)  // uyarla() sütun sayısına göre yeniden ayarlar
        duzen_->setColumnStretch(c, c < 4 ? 1 : 0);
    kaydirma_->setWidget(izgara_);
    QScroller::grabGesture(kaydirma_->viewport(), QScroller::TouchGesture);
    QScrollerProperties ozellik = QScroller::scroller(kaydirma_->viewport())->scrollerProperties();
    ozellik.setScrollMetric(QScrollerProperties::VerticalOvershootPolicy,
                            QVariant::fromValue(QScrollerProperties::OvershootAlwaysOn));
    ozellik.setScrollMetric(QScrollerProperties::HorizontalOvershootPolicy,
                            QVariant::fromValue(QScrollerProperties::OvershootAlwaysOff));
    QScroller::scroller(kaydirma_->viewport())->setScrollerProperties(ozellik);
    dikey_->addWidget(kaydirma_, 1);

    bos_ = new QLabel(this);
    bos_->setAlignment(Qt::AlignHCenter | Qt::AlignTop);
    bos_->setWordWrap(true);
    bos_->setPalette(pt);
    QFont fb = font();
    fb.setPixelSize(15);
    bos_->setFont(fb);
    bos_->hide();
    dikey_->addWidget(bos_, 1);

    // Kısa bildirim (uygulama açılamadı …)
    bildirim_ = new QLabel(this);
    bildirim_->setAlignment(Qt::AlignCenter);
    bildirim_->setStyleSheet(QStringLiteral("QLabel { background: rgba(8,18,19,225); color: #EDF5F7;"
                                            " border: 1px solid rgba(195,234,241,50); border-radius: 18px;"
                                            " padding: 9px 18px; font-size: 14px; }"));
    bildirim_->hide();
    bildirim_zamani_.setSingleShot(true);
    bildirim_zamani_.setInterval(2600);
    connect(&bildirim_zamani_, &QTimer::timeout, bildirim_, &QWidget::hide);

    acilis_ = new AcilisKatmani(this);

    // Uygulamalar kurulup kaldırıldıkça yenilenir
    for (const auto &d : kabuk::masaustu::uygulama_dizinleri())
        if (QFileInfo(QString::fromStdString(d)).isDir())
            izleyici_.addPath(QString::fromStdString(d));
    yenile_.setSingleShot(true);
    yenile_.setInterval(700);
    connect(&izleyici_, &QFileSystemWatcher::directoryChanged, &yenile_, qOverload<>(&QTimer::start));
    connect(&yenile_, &QTimer::timeout, this, [this] { yukle(false); });

    saati_yaz();
    saat_zamani_.setInterval(2000);
    connect(&saat_zamani_, &QTimer::timeout, this, &AnaEkran::saati_yaz);
    saat_zamani_.start();

    if (pencereler_) {
        for (const auto &p : pencereler_->liste().hepsi())
            bilinen_pencereler_.push_back(p.kimlik);
        connect(pencereler_, &Pencereler::degisti, this, &AnaEkran::katmani_guncelle);
    }

    QDBusConnection bus = QDBusConnection::sessionBus();
    if (bus.isConnected()) {
        bus.registerService(QStringLiteral("tr.org.pardus.mobil.Kabuk"));
        bus.registerObject(QStringLiteral("/tr/org/pardus/mobil/Kabuk"), this,
                           QDBusConnection::ExportScriptableSlots);
    }

    yukle(false);
}

void AnaEkran::yukle(bool canlandir)
{
    auto liste = kabuk::masaustu::tara(kabuk::masaustu::uygulama_dizinleri(), kabuk::masaustu::ortamdan());
    std::stable_sort(liste.begin(), liste.end(), [](const auto &a, const auto &b) {
        return kabuk::duzen::sira(a.kimlik, a.ad) < kabuk::duzen::sira(b.kimlik, b.ad);
    });
    while (QLayoutItem *i = duzen_->takeAt(0))
        delete i;
    for (SimgeDugmesi *s : simgeler_) {
        s->hide();
        s->deleteLater();
    }
    simgeler_.clear();
    for (auto &u : liste) {
        auto *s = new SimgeDugmesi(std::move(u), izgara_);
        s->olcekle(olcek_);
        connect(s, &QAbstractButton::clicked, this, [this, s] { ac(s); });
        simgeler_.push_back(s);
    }
    yerlestir();
    if (canlandir) {
        int i = 0;
        for (SimgeDugmesi *s : simgeler_)
            if (s->isVisibleTo(this))
                s->giris(140 + 22 * std::min(i++, 24));
    }
}

void AnaEkran::yerlestir()
{
    while (QLayoutItem *i = duzen_->takeAt(0))
        delete i;
    const std::string q = arama_->text().toStdString();
    int n = 0;
    for (SimgeDugmesi *s : simgeler_) {
        if (kabuk::metin::eslesir(q, s->uygulama().arama_alanlari())) {
            duzen_->addWidget(s, n / sutun_, n % sutun_, Qt::AlignHCenter | Qt::AlignTop);
            s->show();
            ++n;
        } else {
            s->hide();
        }
    }
    bos_->setText(simgeler_.empty() ? QStringLiteral("Kurulu uygulama bulunamadı")
                                    : QStringLiteral("“%1” için uygulama yok").arg(arama_->text().trimmed()));
    bos_->setVisible(n == 0);
    kaydirma_->setVisible(n > 0);
}

void AnaEkran::saati_yaz()
{
    const QDateTime s = QDateTime::currentDateTime();
    const QString saat = QString::fromStdString(kabuk::metin::saat(s.time().hour(), s.time().minute()));
    if (saat_->text() != saat)
        saat_->setText(saat);
    const QDate g = s.date();
    const QString tarih = QString::fromStdString(kabuk::metin::tarih(g.dayOfWeek(), g.day(), g.month()));
    if (tarih_->text() != tarih)
        tarih_->setText(tarih);
}

void AnaEkran::ac(SimgeDugmesi *s)
{
    const auto &u = s->uygulama();
    const QRectF k = s->kutu();
    const QRectF kaynak(s->mapTo(this, k.topLeft()), k.size());

    // Uygulama zaten açıksa (küçültülmüş olabilir) yeni kopya başlatılmaz, öne getirilir
    if (pencereler_ && pencereler_->hazir()) {
        if (const auto p = pencereler_->liste().uygulamanin(u.kimlik, u.wm_sinifi)) {
            UygulamayaDon();
            acilis_->baslat(kaynak, s->renk(), s->yuz(devicePixelRatioF()));
            pencereler_->one_getir(*p);
            gunluk(QStringLiteral("PARDUSM-KABUK öne getiriliyor: %1").arg(QString::fromStdString(u.kimlik)));
            arama_->clear();
            arama_->clearFocus();
            return;
        }
    }

    std::vector<std::string> komut = kabuk::masaustu::komut(u);
    if (komut.empty()) {
        gunluk(QStringLiteral("PARDUSM-KABUK HATA: %1 komutu çözülemedi").arg(QString::fromStdString(u.kimlik)));
        bildir(QStringLiteral("%1 açılamadı").arg(QString::fromStdString(u.ad)));
        return;
    }
    if (u.terminal)
        komut.insert(komut.begin(), {"x-terminal-emulator", "-e"});
    QStringList argumanlar;
    for (std::size_t i = 1; i < komut.size(); ++i)
        argumanlar << QString::fromStdString(komut[i]);
    const QString dizin = u.calisma_dizini.empty() ? QDir::homePath() : QString::fromStdString(u.calisma_dizini);

    qint64 pid = 0;
    const bool tamam = QProcess::startDetached(QString::fromStdString(komut[0]), argumanlar, dizin, &pid);
    if (tamam) {
        UygulamayaDon();
        acilis_->baslat(kaynak, s->renk(), s->yuz(devicePixelRatioF()));
        gunluk(QStringLiteral("PARDUSM-KABUK açılıyor: %1 (pid %2)").arg(QString::fromStdString(u.kimlik)).arg(pid));
    } else {
        gunluk(QStringLiteral("PARDUSM-KABUK HATA: %1 başlatılamadı (%2)")
                   .arg(QString::fromStdString(u.kimlik), QString::fromStdString(komut[0])));
        bildir(QStringLiteral("%1 açılamadı").arg(QString::fromStdString(u.ad)));
    }
    arama_->clear();
    arama_->clearFocus();
}

void AnaEkran::ac_kimlikle(const char *parca)
{
    for (SimgeDugmesi *s : simgeler_) {
        std::string k = s->uygulama().kimlik;
        std::transform(k.begin(), k.end(), k.begin(), [](unsigned char c) { return char(std::tolower(c)); });
        if (k.find(parca) != std::string::npos) {
            ac(s);
            return;
        }
    }
}

void AnaEkran::bildir(const QString &metin)
{
    bildirim_->setText(metin);
    bildirim_->adjustSize();
    bildirim_->move((width() - bildirim_->width()) / 2, height() - bildirim_->height() - 72);
    bildirim_->raise();
    bildirim_->show();
    bildirim_zamani_.start();
}

void AnaEkran::durum_satiri()
{
    SimgeDugmesi *ilk = nullptr;
    int gorunen = 0;
    for (SimgeDugmesi *s : simgeler_)
        if (s->isVisible()) {
            ++gorunen;
            if (!ilk)
                ilk = s;
        }
    QString konum = QStringLiteral("-"), kimlik = QStringLiteral("-");
    if (ilk) {
        const QPoint sol_ust = ilk->mapTo(window(), QPoint(0, 0));
        const int ust_kayma = katmanli_ ? Panel::YUKSEKLIK : 0;
        konum = QStringLiteral("%1,%2,%3,%4")
                    .arg(sol_ust.x())
                    .arg(sol_ust.y() + ust_kayma)
                    .arg(ilk->width())
                    .arg(ilk->height());
        kimlik = QString::fromStdString(ilk->uygulama().kimlik);
    }
    const qreal olcek = windowHandle() ? windowHandle()->devicePixelRatio() : devicePixelRatioF();
    gunluk(QStringLiteral("PARDUSM-KABUK hazır: uygulama=%1 layer-shell=%2 ölçek=%3 pencere=%4x%5 ilk-simge=%6 ilk=%7")
               .arg(gorunen)
               .arg(katmanli_ ? QStringLiteral("evet") : QStringLiteral("hayır"))
               .arg(olcek)
               .arg(width())
               .arg(height())
               .arg(konum, kimlik));
    const QString duzen = olcek_ >= 1.5  ? QStringLiteral("akıllı-tahta")
                          : olcek_ > 1.0 ? QStringLiteral("tablet")
                                         : QStringLiteral("telefon");
    gunluk(QStringLiteral("PARDUSM-KABUK düzen: %1 sütun=%2 simge-ölçeği=%3").arg(duzen).arg(sutun_).arg(olcek_));
}

void AnaEkran::paintEvent(QPaintEvent *)
{
    if (size().isEmpty())
        return;
    const qreal dpr = devicePixelRatioF();
    if (zemin_.isNull() || zemin_.size() != size() * dpr || !qFuzzyCompare(zemin_.devicePixelRatio(), dpr)) {
        // Prototipin zemini: sol üstten yayılan petrol yeşili ışık, sağ altta hafif ikinci ışık
        zemin_ = QPixmap(size() * dpr);
        zemin_.setDevicePixelRatio(dpr);
        QPainter z(&zemin_);
        const double w = width(), h = height();
        z.fillRect(rect(), cizim::ZEMIN);
        QRadialGradient g(QPointF(0, 0), 1.0);
        g.setColorAt(0.0, QColor(0x32, 0x6D, 0x75));
        g.setColorAt(0.48, QColor(0x12, 0x29, 0x2C));
        g.setColorAt(1.0, cizim::ZEMIN);
        QBrush f(g);
        QTransform d = QTransform::fromTranslate(0.15 * w, 0);
        d.scale(1.2 * w, 0.7 * h);
        f.setTransform(d);
        z.fillRect(rect(), f);
        QRadialGradient g2(QPointF(0, 0), 1.0);
        g2.setColorAt(0.0, QColor(0x1E, 0x4A, 0x50, 110));
        g2.setColorAt(1.0, QColor(0x1E, 0x4A, 0x50, 0));
        QBrush f2(g2);
        QTransform d2 = QTransform::fromTranslate(0.95 * w, 1.02 * h);
        d2.scale(0.9 * w, 0.45 * h);
        f2.setTransform(d2);
        z.fillRect(rect(), f2);
    }
    QPainter p(this);
    p.drawPixmap(0, 0, zemin_);
}

void AnaEkran::resizeEvent(QResizeEvent *olay)
{
    QWidget::resizeEvent(olay);
    // Saatin üst boşluğu ekran yüksekliğiyle orantılı (prototipte 844'te ≈ 110)
    dikey_->setContentsMargins(0, std::max(48, height() * 13 / 100), 0, 0);
    uyarla();
    if (acilis_->isVisible())
        acilis_->setGeometry(rect());
    if (bildirim_->isVisible())
        bildirim_->move((width() - bildirim_->width()) / 2, height() - bildirim_->height() - 72);
}

void AnaEkran::showEvent(QShowEvent *olay)
{
    QWidget::showEvent(olay);
    if (!ilk_gosterim_)
        return;
    ilk_gosterim_ = false;
    int i = 0;
    for (SimgeDugmesi *s : simgeler_)
        if (s->isVisibleTo(this))
            s->giris(140 + 22 * std::min(i++, 24));
    // Durum satırı (günlüğe): QEMU denetimi bunu okuyup ilk simgeye dokunur
    QTimer::singleShot(1500, this, &AnaEkran::durum_satiri);
}

void AnaEkran::keyPressEvent(QKeyEvent *olay)
{
    if (olay->key() == Qt::Key_Escape) {
        arama_->clear();
        arama_->clearFocus();
        return;
    }
    // Ana ekranda yazmaya başlamak aramayı başlatır
    const QString t = olay->text();
    if (!t.isEmpty() && t.at(0).isPrint() && !arama_->hasFocus()) {
        arama_->setFocus();
        arama_->insert(t);
        return;
    }
    QWidget::keyPressEvent(olay);
}

bool AnaEkran::eventFilter(QObject *nesne, QEvent *olay)
{
    if (olay->type() == QEvent::MouseButtonRelease) {
        if (nesne == saat_) {
            ac_kimlikle("org.gnome.clocks");
            return true;
        }
        if (nesne == tarih_) {
            ac_kimlikle("org.gnome.calendar");
            return true;
        }
    }
    return QWidget::eventFilter(nesne, olay);
}

void AnaEkran::uyarla()
{
    // Aynı kabuk telefonda, tablette ve akıllı tahtada: ölçek ekranın kısa kenarına göre,
    // sütun sayısı sığdığı kadar (4–10); geniş ekranda içerik ortada kalır.
    // Layer-shell'de çubuklar/ekran klavyesi pencereyi daraltabileceğinden ekran boyutu esas alınır.
    const QScreen *ek = katmanli_ ? (screen() ? screen() : QGuiApplication::primaryScreen()) : nullptr;
    const QSize boy = ek ? ek->size() : size();
    const int kisa = std::min(boy.width(), boy.height());
    const double o = kisa >= 900 ? 1.5 : (kisa >= 600 ? 1.25 : 1.0);
    const int icerik = std::min(width() - 28, static_cast<int>(1100 * o));
    const int sutun = std::clamp(static_cast<int>(icerik / (96 * o)), 4, 10);
    const int yan = std::max(14, (width() - icerik) / 2);
    duzen_->setContentsMargins(yan, 4, yan, static_cast<int>(48 * o));
    arama_->setMaximumWidth(static_cast<int>(560 * o));
    QFont fs = saat_->font();
    fs.setPixelSize(qRound(76 * o));
    saat_->setFont(fs);
    QFont ft = tarih_->font();
    ft.setPixelSize(qRound(17 * o));
    tarih_->setFont(ft);
    if (qFuzzyCompare(o, olcek_) && sutun == sutun_)
        return;
    olcek_ = o;
    sutun_ = sutun;
    for (int c = 0; c < 10; ++c)
        duzen_->setColumnStretch(c, c < sutun_ ? 1 : 0);
    for (SimgeDugmesi *s : simgeler_)
        s->olcekle(olcek_);
    yerlestir();
}

void AnaEkran::AnaEkranaDon()
{
    arama_->clear();
    arama_->clearFocus();
    if (!katmanli_ || ustte_)
        return;
    ustte_ = true;
    katman::one_al(this, true);
    gunluk(QStringLiteral("PARDUSM-KABUK katman: üst"));
}

void AnaEkran::UygulamayaDon()
{
    if (!katmanli_ || !ustte_)
        return;
    ustte_ = false;
    katman::one_al(this, false);
    gunluk(QStringLiteral("PARDUSM-KABUK katman: alt"));
}

void AnaEkran::katmani_guncelle()
{
    if (!katmanli_ || !pencereler_)
        return;
    const auto &liste = pencereler_->liste();
    std::vector<std::uint32_t> simdiki;
    simdiki.reserve(liste.hepsi().size());
    bool yeni_gorunen = false;
    for (const auto &p : liste.hepsi()) {
        simdiki.push_back(p.kimlik);
        if (!p.kucuk
            && std::find(bilinen_pencereler_.begin(), bilinen_pencereler_.end(), p.kimlik)
                   == bilinen_pencereler_.end()) {
            yeni_gorunen = true;
        }
    }
    bilinen_pencereler_ = std::move(simdiki);

    if (liste.hepsi().empty() || yeni_gorunen) {
        UygulamayaDon();
    } else if (liste.gorunenler().empty()) {
        AnaEkranaDon();
    }
}
