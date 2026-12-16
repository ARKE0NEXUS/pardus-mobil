#include "bildirim.h"

#include "gunluk.h"
#include "katman.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusVariant>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QProcess>
#include <QPushButton>
#include <QScrollArea>
#include <QSlider>
#include <QVBoxLayout>

#include <algorithm>
#include <utility>

namespace {

const QString NM = QStringLiteral("org.freedesktop.NetworkManager");
const QString NM_YOL = QStringLiteral("/org/freedesktop/NetworkManager");

QString sysfs_oku(const QString &yol)
{
    QFile f(yol);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return QString::fromLatin1(f.readAll()).trimmed();
}

void sysfs_yaz(const QString &yol, const QString &deger)
{
    QFile f(yol);
    if (f.open(QIODevice::WriteOnly))
        f.write(deger.toLatin1());
}

QString ilk_aygit(const QString &kok, const QStringList &desenler)
{
    QDir d(kok);
    if (!d.exists())
        return {};
    const QStringList adlar = d.entryList(desenler, QDir::Dirs | QDir::NoDotAndDotDot);
    return adlar.isEmpty() ? QString() : d.filePath(adlar.first());
}

void duzen_temizle(QLayout *duzen)
{
    while (QLayoutItem *oge = duzen->takeAt(0)) {
        if (QWidget *w = oge->widget())
            w->deleteLater();
        delete oge;
    }
}

QVariant hint_oku(const QVariantMap &hints, const QString &anahtar, const QVariant &varsayilan)
{
    if (!hints.contains(anahtar))
        return varsayilan;
    QVariant v = hints.value(anahtar);
    if (v.canConvert<QDBusVariant>())
        v = v.value<QDBusVariant>().variant();
    return v.isValid() ? v : varsayilan;
}

}  // namespace

// ------------------------------------------------------------------ D-Bus

BildirimSunucusu::BildirimSunucusu(BildirimYoneticisi *yonetici, QObject *ebeveyn)
    : QObject(ebeveyn), yonetici_(yonetici)
{
}

QStringList BildirimSunucusu::GetCapabilities() const
{
    return {QStringLiteral("body"), QStringLiteral("actions"), QStringLiteral("persistence"),
            QStringLiteral("icon-static")};
}

uint BildirimSunucusu::Notify(const QString &app_name, uint replaces_id, const QString &app_icon,
                              const QString &summary, const QString &body, const QStringList &actions,
                              const QVariantMap &hints, int expire_timeout)
{
    kabuk::bildirim::Bildirim b;
    b.uygulama = app_name.toStdString();
    b.simge = app_icon.toStdString();
    b.baslik = summary.toStdString();
    b.govde = body.toStdString();
    b.sure_ms = expire_timeout;
    b.zaman_ms = QDateTime::currentMSecsSinceEpoch();
    b.aciliyet = kabuk::bildirim::aciliyet_coz(hint_oku(hints, QStringLiteral("urgency"), 1).toInt());
    b.kalici = hint_oku(hints, QStringLiteral("resident"), false).toBool();

    std::vector<std::string> ciftler;
    ciftler.reserve(static_cast<std::size_t>(actions.size()));
    for (const QString &s : actions)
        ciftler.push_back(s.toStdString());
    b.eylemler = kabuk::bildirim::eylemleri_coz(ciftler);

    return yonetici_->bildirim_al(std::move(b), replaces_id);
}

void BildirimSunucusu::CloseNotification(uint id)
{
    yonetici_->bildirim_kapat(id, 3);
}

QString BildirimSunucusu::GetServerInformation(QString &vendor, QString &version, QString &spec_version) const
{
    vendor = QStringLiteral("Pardus Mobil");
    version = QStringLiteral(KABUK_SURUM);
    spec_version = QStringLiteral("1.2");
    return QStringLiteral("Pardus Mobil");
}

CekmeceDenetleyici::CekmeceDenetleyici(BildirimYoneticisi *yonetici, QObject *ebeveyn)
    : QObject(ebeveyn), yonetici_(yonetici)
{
}

void CekmeceDenetleyici::CekmeceAc()
{
    yonetici_->cekmece_ac();
}

void CekmeceDenetleyici::CekmeceKapat()
{
    yonetici_->cekmece_kapat();
}

void CekmeceDenetleyici::CekmeceDegistir()
{
    yonetici_->cekmece_degistir();
}

int CekmeceDenetleyici::BildirimSayisi() const
{
    return static_cast<int>(yonetici_->kutu().sayi());
}

bool CekmeceDenetleyici::RahatsizEtme() const
{
    return yonetici_->kutu().rahatsiz_etme();
}

// ------------------------------------------------------------------ Balon

BildirimBalonu::BildirimBalonu(QWidget *ebeveyn) : QWidget(ebeveyn)
{
    setWindowTitle(QStringLiteral("Pardus Mobil bildirim"));
    setAccessibleName(QStringLiteral("Bildirim kartı"));
    setAttribute(Qt::WA_TranslucentBackground);
    setMinimumHeight(76);
    setMaximumHeight(200);
    resize(340, 96);

    auto *kok = new QVBoxLayout(this);
    kok->setContentsMargins(16, 12, 14, 12);
    kok->setSpacing(4);

    auto *ust = new QHBoxLayout;
    uygulama_ = new QLabel(this);
    uygulama_->setStyleSheet(QStringLiteral("color: #8FC8D0; font-size: 12px; font-weight: 600;"));
    auto *kapat = new QPushButton(QStringLiteral("×"), this);
    kapat->setAccessibleName(QStringLiteral("Bildirimi kapat"));
    kapat->setFixedSize(28, 28);
    kapat->setStyleSheet(QStringLiteral(
        "QPushButton { color: #EDF5F7; background: rgba(255,255,255,20); border: none; border-radius: 14px;"
        " font-size: 16px; } QPushButton:pressed { background: rgba(255,255,255,48); }"));
    connect(kapat, &QPushButton::clicked, this, [this] {
        const std::uint32_t id = kimlik_;
        gizle_kart();
        if (id != 0)
            Q_EMIT kapatildi(id, 2);
    });
    ust->addWidget(uygulama_, 1);
    ust->addWidget(kapat);
    kok->addLayout(ust);

    baslik_ = new QLabel(this);
    baslik_->setWordWrap(true);
    baslik_->setStyleSheet(QStringLiteral("color: #EDF5F7; font-size: 15px; font-weight: 600;"));
    kok->addWidget(baslik_);

    govde_ = new QLabel(this);
    govde_->setWordWrap(true);
    govde_->setStyleSheet(QStringLiteral("color: #C3EAF1; font-size: 13px;"));
    kok->addWidget(govde_);

    eylem_satiri_ = new QHBoxLayout;
    eylem_satiri_->setSpacing(8);
    kok->addLayout(eylem_satiri_);

    zaman_.setSingleShot(true);
    connect(&zaman_, &QTimer::timeout, this, [this] {
        const std::uint32_t id = kimlik_;
        gizle_kart();
        if (id != 0)
            Q_EMIT kapatildi(id, 1);
    });
}

void BildirimBalonu::goster(const kabuk::bildirim::Bildirim &b, int sure_ms, bool gizli)
{
    kimlik_ = b.kimlik;
    kritik_ = b.aciliyet == kabuk::bildirim::Aciliyet::Kritik;
    const bool maskele = gizli && !kritik_;
    uygulama_->setText(QString::fromStdString(b.uygulama));
    baslik_->setText(maskele ? QStringLiteral("Yeni bildirim") : QString::fromStdString(b.baslik));
    const QString metin = maskele ? QString() : QString::fromStdString(b.govde);
    govde_->setText(metin);
    govde_->setVisible(!metin.isEmpty());

    duzen_temizle(eylem_satiri_);
    if (!maskele) {
        for (const auto &e : b.eylemler) {
            const QString etiket = QString::fromStdString(e.etiket);
            auto *dugme = new QPushButton(etiket, this);
            dugme->setAccessibleName(etiket);
            dugme->setMinimumHeight(34);
            dugme->setStyleSheet(QStringLiteral(
                "QPushButton { color: #EDF5F7; background: rgba(77,166,178,70); border: 1px solid rgba(77,166,178,150);"
                " border-radius: 10px; padding: 4px 12px; font-size: 13px; }"));
            const QString anahtar = QString::fromStdString(e.anahtar);
            const std::uint32_t id = b.kimlik;
            connect(dugme, &QPushButton::clicked, this, [this, id, anahtar] {
                gizle_kart();
                Q_EMIT eylem_tiklandi(id, anahtar);
            });
            eylem_satiri_->addWidget(dugme);
        }
        if (!b.eylemler.empty())
            eylem_satiri_->addStretch(1);
    }

    adjustSize();
    show();
    update();

    zaman_.stop();
    if (sure_ms > 0)
        zaman_.start(sure_ms);
}

QString BildirimBalonu::gorunen_baslik() const
{
    return baslik_ ? baslik_->text() : QString();
}

void BildirimBalonu::gizle_kart()
{
    zaman_.stop();
    kimlik_ = 0;
    hide();
}

void BildirimBalonu::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF r = QRectF(rect()).adjusted(1.0, 1.0, -1.0, -1.0);
    p.setBrush(kritik_ ? QColor(0x3B, 0x16, 0x18, 244) : QColor(0x10, 0x26, 0x29, 240));
    p.setPen(QPen(kritik_ ? QColor(0xE5, 0x6B, 0x5D, 230) : QColor(0x4D, 0xA6, 0xB2, 160), 1.4));
    p.drawRoundedRect(r, 18.0, 18.0);
}

void BildirimBalonu::mouseReleaseEvent(QMouseEvent *olay)
{
    QWidget::mouseReleaseEvent(olay);
    if (olay->button() == Qt::LeftButton)
        Q_EMIT cekmece_istendi();
}

// ------------------------------------------------------------------ Çekmece

BildirimCekmecesi::BildirimCekmecesi(QWidget *ebeveyn) : QWidget(ebeveyn)
{
    setWindowTitle(QStringLiteral("Pardus Mobil hızlı ayarlar ve bildirimler"));
    setAccessibleName(QStringLiteral("Hızlı ayarlar ve bildirim çekmecesi"));
    setAttribute(Qt::WA_TranslucentBackground);
    resize(390, 720);

    auto *dis = new QHBoxLayout(this);
    dis->setContentsMargins(16, 40, 16, 28);
    dis->addStretch(1);

    auto *sutun_kutusu = new QWidget(this);
    sutun_kutusu->setMaximumWidth(560);
    sutun_kutusu->setMinimumWidth(320);
    auto *kok = new QVBoxLayout(sutun_kutusu);
    kok->setContentsMargins(0, 0, 0, 0);
    kok->setSpacing(14);
    dis->addWidget(sutun_kutusu, 10);
    dis->addStretch(1);

    // Üst başlık
    auto *ust = new QHBoxLayout;
    auto *baslik = new QLabel(QStringLiteral("Hızlı Ayarlar"), sutun_kutusu);
    baslik->setStyleSheet(QStringLiteral("color: #EDF5F7; font-size: 20px; font-weight: 600;"));
    auto *kapat = new QPushButton(QStringLiteral("Kapat"), sutun_kutusu);
    kapat->setAccessibleName(QStringLiteral("Çekmeceyi kapat"));
    kapat->setMinimumHeight(40);
    kapat->setStyleSheet(QStringLiteral(
        "QPushButton { color: #EDF5F7; background: rgba(255,255,255,24); border: none; border-radius: 14px;"
        " padding: 6px 16px; font-size: 14px; }"));
    connect(kapat, &QPushButton::clicked, this, &BildirimCekmecesi::kapat_istendi);
    ust->addWidget(baslik, 1);
    ust->addWidget(kapat);
    kok->addLayout(ust);

    // Hızlı ayar kutuları (K2.03: en az 48px dokunma yüksekliği)
    auto *izgara = new QGridLayout;
    izgara->setSpacing(10);
    wifi_ = kutu_olustur(QStringLiteral("Wi-Fi"), QStringLiteral("Wi-Fi aç veya kapat"));
    bt_ = kutu_olustur(QStringLiteral("Bluetooth"), QStringLiteral("Bluetooth aç veya kapat"));
    ucak_ = kutu_olustur(QStringLiteral("Uçak kipi"), QStringLiteral("Uçak kipi aç veya kapat"));
    rahatsiz_ = kutu_olustur(QStringLiteral("Rahatsız etme"), QStringLiteral("Rahatsız etme kipi"));
    tema_ = kutu_olustur(QStringLiteral("Karanlık tema"), QStringLiteral("Karanlık tema aç veya kapat"));
    fener_ = kutu_olustur(QStringLiteral("El feneri"), QStringLiteral("El feneri aç veya kapat"));

    izgara->addWidget(wifi_, 0, 0);
    izgara->addWidget(bt_, 0, 1);
    izgara->addWidget(ucak_, 0, 2);
    izgara->addWidget(rahatsiz_, 1, 0);
    izgara->addWidget(tema_, 1, 1);
    izgara->addWidget(fener_, 1, 2);
    kok->addLayout(izgara);

    connect(wifi_, &QPushButton::clicked, this, &BildirimCekmecesi::wifi_degistir);
    connect(bt_, &QPushButton::clicked, this, &BildirimCekmecesi::bluetooth_degistir);
    connect(ucak_, &QPushButton::clicked, this, &BildirimCekmecesi::ucak_degistir);
    connect(rahatsiz_, &QPushButton::clicked, this, [this] {
        rahatsiz_acik_ = !rahatsiz_acik_;
        kutu_stili(rahatsiz_, rahatsiz_acik_);
        Q_EMIT rahatsiz_etme_degisti(rahatsiz_acik_);
    });
    connect(tema_, &QPushButton::clicked, this, &BildirimCekmecesi::tema_degistir);
    connect(fener_, &QPushButton::clicked, this, &BildirimCekmecesi::fener_degistir);

    // Donanım yolları: yoksa güvenli biçimde devre dışı
    fener_yolu_ = ilk_aygit(QStringLiteral("/sys/class/leds"),
                            {QStringLiteral("*flash*"), QStringLiteral("*torch*")});
    if (fener_yolu_.isEmpty())
        fener_->setEnabled(false);

    parlaklik_yolu_ = ilk_aygit(QStringLiteral("/sys/class/backlight"), {QStringLiteral("*")});
    if (!parlaklik_yolu_.isEmpty())
        parlaklik_azami_ = sysfs_oku(parlaklik_yolu_ + QStringLiteral("/max_brightness")).toInt();

    const QString surgu_stili = QStringLiteral(
        "QSlider::groove:horizontal { height: 8px; background: rgba(195,234,241,45); border-radius: 4px; }"
        "QSlider::sub-page:horizontal { background: #4DA6B2; border-radius: 4px; }"
        "QSlider::handle:horizontal { width: 22px; height: 22px; margin: -7px 0; border-radius: 11px;"
        " background: #EDF5F7; }");

    if (parlaklik_azami_ > 0) {
        auto *p_satir = new QHBoxLayout;
        auto *p_ad = new QLabel(QStringLiteral("Parlaklık"), sutun_kutusu);
        p_ad->setFixedWidth(74);
        p_ad->setStyleSheet(QStringLiteral("color: #C3EAF1; font-size: 13px;"));
        parlaklik_ = new QSlider(Qt::Horizontal, sutun_kutusu);
        parlaklik_->setRange(5, 100);
        parlaklik_->setAccessibleName(QStringLiteral("Ekran parlaklığı"));
        parlaklik_->setStyleSheet(surgu_stili);
        const int mevcut = sysfs_oku(parlaklik_yolu_ + QStringLiteral("/brightness")).toInt();
        const int yuzde = static_cast<int>(static_cast<std::int64_t>(mevcut) * 100 / parlaklik_azami_);
        parlaklik_->setValue(std::clamp(yuzde, 5, 100));
        connect(parlaklik_, &QSlider::valueChanged, this, &BildirimCekmecesi::parlaklik_ayarla);
        p_satir->addWidget(p_ad);
        p_satir->addWidget(parlaklik_, 1);
        kok->addLayout(p_satir);
    }

    auto *s_satir = new QHBoxLayout;
    auto *s_ad = new QLabel(QStringLiteral("Ses"), sutun_kutusu);
    s_ad->setFixedWidth(74);
    s_ad->setStyleSheet(QStringLiteral("color: #C3EAF1; font-size: 13px;"));
    ses_ = new QSlider(Qt::Horizontal, sutun_kutusu);
    ses_->setRange(0, 100);
    ses_->setValue(70);
    ses_->setAccessibleName(QStringLiteral("Ses düzeyi"));
    ses_->setStyleSheet(surgu_stili);
    connect(ses_, &QSlider::sliderReleased, this, [this] { ses_ayarla(ses_->value()); });
    s_satir->addWidget(s_ad);
    s_satir->addWidget(ses_, 1);
    kok->addLayout(s_satir);

    // Bildirim geçmişi başlığı
    auto *b_ust = new QHBoxLayout;
    bildirim_baslik_ = new QLabel(QStringLiteral("Bildirimler"), sutun_kutusu);
    bildirim_baslik_->setStyleSheet(QStringLiteral("color: #EDF5F7; font-size: 16px; font-weight: 600;"));
    temizle_ = new QPushButton(QStringLiteral("Tümünü temizle"), sutun_kutusu);
    temizle_->setAccessibleName(QStringLiteral("Tüm bildirimleri temizle"));
    temizle_->setMinimumHeight(36);
    temizle_->setStyleSheet(QStringLiteral(
        "QPushButton { color: #8FC8D0; background: transparent; border: 1px solid rgba(143,200,208,90);"
        " border-radius: 12px; padding: 4px 12px; font-size: 13px; }"));
    connect(temizle_, &QPushButton::clicked, this, &BildirimCekmecesi::tumunu_temizle);
    b_ust->addWidget(bildirim_baslik_, 1);
    b_ust->addWidget(temizle_);
    kok->addLayout(b_ust);

    kaydirma_ = new QScrollArea(sutun_kutusu);
    kaydirma_->setFrameShape(QFrame::NoFrame);
    kaydirma_->setWidgetResizable(true);
    kaydirma_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    kaydirma_->setAutoFillBackground(false);
    kaydirma_->viewport()->setAutoFillBackground(false);
    liste_ici_ = new QWidget(kaydirma_);
    liste_ici_->setAutoFillBackground(false);
    liste_duzen_ = new QVBoxLayout(liste_ici_);
    liste_duzen_->setContentsMargins(0, 0, 0, 0);
    liste_duzen_->setSpacing(10);
    kaydirma_->setWidget(liste_ici_);
    kok->addWidget(kaydirma_, 1);

    kutu_stili(wifi_, wifi_acik_);
    kutu_stili(bt_, bt_acik_);
    kutu_stili(ucak_, ucak_acik_);
    kutu_stili(rahatsiz_, rahatsiz_acik_);
    kutu_stili(tema_, karanlik_);
    kutu_stili(fener_, fener_acik_);
}

QPushButton *BildirimCekmecesi::kutu_olustur(const QString &etiket, const QString &erisilebilir_ad)
{
    auto *d = new QPushButton(etiket, this);
    d->setAccessibleName(erisilebilir_ad);
    d->setMinimumHeight(54);
    return d;
}

void BildirimCekmecesi::kutu_stili(QPushButton *dugme, bool etkin)
{
    if (!dugme)
        return;
    if (etkin) {
        dugme->setStyleSheet(QStringLiteral(
            "QPushButton { color: #081213; background: #4DA6B2; border: none; border-radius: 14px;"
            " font-size: 13px; font-weight: 600; padding: 6px; }"));
    } else {
        dugme->setStyleSheet(QStringLiteral(
            "QPushButton { color: #EDF5F7; background: rgba(195,234,241,24);"
            " border: 1px solid rgba(195,234,241,50); border-radius: 14px;"
            " font-size: 13px; font-weight: 500; padding: 6px; }"
            "QPushButton:disabled { color: rgba(237,245,247,80); }"));
    }
}

void BildirimCekmecesi::kilitli_ayarla(bool durum)
{
    kilitli_ = durum;
    // K2.15 / G1.05: kilitliyken uçak kipi ve ağ anahtarları PIN'siz değiştirilemez
    const bool izin = !kilitli_;
    wifi_->setEnabled(izin);
    bt_->setEnabled(izin);
    ucak_->setEnabled(izin);
    wifi_->setAccessibleName(izin ? QStringLiteral("Wi-Fi aç veya kapat")
                                  : QStringLiteral("Wi-Fi (önce kilidi açın)"));
    bt_->setAccessibleName(izin ? QStringLiteral("Bluetooth aç veya kapat")
                                : QStringLiteral("Bluetooth (önce kilidi açın)"));
    ucak_->setAccessibleName(izin ? QStringLiteral("Uçak kipi aç veya kapat")
                                  : QStringLiteral("Uçak kipi (önce kilidi açın)"));
}

bool BildirimCekmecesi::hassas_ayarlar_etkin() const
{
    return wifi_->isEnabled() && bt_->isEnabled() && ucak_->isEnabled();
}

void BildirimCekmecesi::durumlari_tazele()
{
    QDBusConnection bus = QDBusConnection::systemBus();
    if (!bus.isConnected())
        return;
    QDBusMessage m = QDBusMessage::createMethodCall(NM, NM_YOL, QStringLiteral("org.freedesktop.DBus.Properties"),
                                                    QStringLiteral("Get"));
    m << NM << QStringLiteral("WirelessEnabled");
    auto *izle = new QDBusPendingCallWatcher(bus.asyncCall(m, 2000), this);
    bekleyenler_.push_back(izle);
    connect(izle, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *w) {
        bekleyenler_.erase(std::remove(bekleyenler_.begin(), bekleyenler_.end(), w), bekleyenler_.end());
        const QDBusPendingReply<QDBusVariant> y = *w;
        if (!y.isError()) {
            wifi_acik_ = y.value().variant().toBool();
            kutu_stili(wifi_, wifi_acik_);
        }
        w->deleteLater();
    });
}

void BildirimCekmecesi::wifi_degistir()
{
    if (kilitli_)
        return;
    wifi_acik_ = !wifi_acik_;
    kutu_stili(wifi_, wifi_acik_);
    QDBusConnection bus = QDBusConnection::systemBus();
    if (!bus.isConnected())
        return;
    QDBusMessage m = QDBusMessage::createMethodCall(NM, NM_YOL, QStringLiteral("org.freedesktop.DBus.Properties"),
                                                    QStringLiteral("Set"));
    m << NM << QStringLiteral("WirelessEnabled") << QVariant::fromValue(QDBusVariant(wifi_acik_));
    bus.asyncCall(m);
}

void BildirimCekmecesi::bluetooth_degistir()
{
    if (kilitli_)
        return;
    bt_acik_ = !bt_acik_;
    kutu_stili(bt_, bt_acik_);
    QProcess::startDetached(QStringLiteral("bluetoothctl"),
                            {QStringLiteral("power"), bt_acik_ ? QStringLiteral("on") : QStringLiteral("off")});
}

void BildirimCekmecesi::ucak_degistir()
{
    if (kilitli_)
        return;
    ucak_acik_ = !ucak_acik_;
    kutu_stili(ucak_, ucak_acik_);
    QProcess::startDetached(QStringLiteral("nmcli"),
                            {QStringLiteral("radio"), QStringLiteral("all"),
                             ucak_acik_ ? QStringLiteral("off") : QStringLiteral("on")});
}

void BildirimCekmecesi::tema_degistir()
{
    karanlik_ = !karanlik_;
    kutu_stili(tema_, karanlik_);
    QProcess::startDetached(QStringLiteral("gsettings"),
                            {QStringLiteral("set"), QStringLiteral("org.gnome.desktop.interface"),
                             QStringLiteral("color-scheme"),
                             karanlik_ ? QStringLiteral("prefer-dark") : QStringLiteral("default")});
}

void BildirimCekmecesi::fener_degistir()
{
    if (fener_yolu_.isEmpty())
        return;
    fener_acik_ = !fener_acik_;
    kutu_stili(fener_, fener_acik_);
    const int azami = std::max(1, sysfs_oku(fener_yolu_ + QStringLiteral("/max_brightness")).toInt());
    sysfs_yaz(fener_yolu_ + QStringLiteral("/brightness"),
              QString::number(fener_acik_ ? azami : 0));
}

void BildirimCekmecesi::parlaklik_ayarla(int yuzde)
{
    if (parlaklik_yolu_.isEmpty() || parlaklik_azami_ <= 0)
        return;
    const int ham = static_cast<int>(
        std::clamp(static_cast<std::int64_t>(parlaklik_azami_) * yuzde / 100, std::int64_t{1},
                   static_cast<std::int64_t>(parlaklik_azami_)));
    sysfs_yaz(parlaklik_yolu_ + QStringLiteral("/brightness"), QString::number(ham));
}

void BildirimCekmecesi::ses_ayarla(int yuzde)
{
    QProcess::startDetached(QStringLiteral("wpctl"),
                            {QStringLiteral("set-volume"), QStringLiteral("@DEFAULT_AUDIO_SINK@"),
                             QStringLiteral("%1%").arg(std::clamp(yuzde, 0, 100))});
}

void BildirimCekmecesi::listeyi_yenile(const std::vector<kabuk::bildirim::Bildirim> &liste, bool rahatsiz_etme)
{
    rahatsiz_acik_ = rahatsiz_etme;
    kutu_stili(rahatsiz_, rahatsiz_acik_);
    bildirim_baslik_->setText(liste.empty() ? QStringLiteral("Bildirimler")
                                            : QStringLiteral("Bildirimler (%1)").arg(liste.size()));
    temizle_->setVisible(!liste.empty());

    duzen_temizle(liste_duzen_);
    if (liste.empty()) {
        auto *bos = new QLabel(QStringLiteral("Yeni bildirim yok"), liste_ici_);
        bos->setAlignment(Qt::AlignHCenter);
        bos->setStyleSheet(QStringLiteral("color: rgba(195,234,241,140); font-size: 14px; padding: 28px 0;"));
        liste_duzen_->addWidget(bos);
        liste_duzen_->addStretch(1);
        return;
    }

    for (const auto &b : liste) {
        auto *kart = new QFrame(liste_ici_);
        const bool kritik = b.aciliyet == kabuk::bildirim::Aciliyet::Kritik;
        kart->setStyleSheet(kritik
            ? QStringLiteral("QFrame { background: rgba(59,22,24,230); border: 1px solid rgba(229,107,93,180);"
                             " border-radius: 16px; }")
            : QStringLiteral("QFrame { background: rgba(18,41,44,225); border: 1px solid rgba(77,166,178,100);"
                             " border-radius: 16px; }"));
        auto *kd = new QVBoxLayout(kart);
        kd->setContentsMargins(14, 10, 12, 10);
        kd->setSpacing(4);

        auto *kust = new QHBoxLayout;
        auto *u = new QLabel(QString::fromStdString(b.uygulama), kart);
        u->setStyleSheet(QStringLiteral("color: #8FC8D0; font-size: 12px; font-weight: 600; border: none;"));
        auto *sil = new QPushButton(QStringLiteral("×"), kart);
        sil->setAccessibleName(QStringLiteral("Bildirimi sil"));
        sil->setFixedSize(28, 28);
        sil->setStyleSheet(QStringLiteral(
            "QPushButton { color: #EDF5F7; background: rgba(255,255,255,18); border: none; border-radius: 14px; }"));
        const std::uint32_t id = b.kimlik;
        connect(sil, &QPushButton::clicked, this, [this, id] { Q_EMIT bildirim_kapat(id); });
        kust->addWidget(u, 1);
        kust->addWidget(sil);
        kd->addLayout(kust);

        const bool maskele = kilitli_ && !kritik;
        auto *bas = new QLabel(maskele ? QStringLiteral("Kilit ekranında içerik gizli")
                                       : QString::fromStdString(b.baslik),
                               kart);
        bas->setWordWrap(true);
        bas->setStyleSheet(QStringLiteral("color: #EDF5F7; font-size: 14px; font-weight: 600; border: none;"));
        kd->addWidget(bas);

        if (!maskele && !b.govde.empty()) {
            auto *gov = new QLabel(QString::fromStdString(b.govde), kart);
            gov->setWordWrap(true);
            gov->setStyleSheet(QStringLiteral("color: #C3EAF1; font-size: 13px; border: none;"));
            kd->addWidget(gov);
        }

        if (!maskele && !b.eylemler.empty()) {
            auto *es = new QHBoxLayout;
            es->setSpacing(8);
            for (const auto &e : b.eylemler) {
                const QString etiket = QString::fromStdString(e.etiket);
                auto *ed = new QPushButton(etiket, kart);
                ed->setAccessibleName(etiket);
                ed->setMinimumHeight(34);
                ed->setStyleSheet(QStringLiteral(
                    "QPushButton { color: #EDF5F7; background: rgba(77,166,178,65); border: none;"
                    " border-radius: 10px; padding: 4px 12px; font-size: 12px; }"));
                const QString anahtar = QString::fromStdString(e.anahtar);
                connect(ed, &QPushButton::clicked, this, [this, id, anahtar] { Q_EMIT eylem_tiklandi(id, anahtar); });
                es->addWidget(ed);
            }
            es->addStretch(1);
            kd->addLayout(es);
        }
        liste_duzen_->addWidget(kart);
    }
    liste_duzen_->addStretch(1);
}

void BildirimCekmecesi::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.fillRect(rect(), QColor(8, 18, 19, 232));
}

void BildirimCekmecesi::keyPressEvent(QKeyEvent *olay)
{
    if (olay->key() == Qt::Key_Escape) {
        Q_EMIT kapat_istendi();
        return;
    }
    QWidget::keyPressEvent(olay);
}

// ------------------------------------------------------------------ Yönetici

BildirimYoneticisi::BildirimYoneticisi(bool dbus_bagla, QObject *ebeveyn)
    : QObject(ebeveyn), balon_(std::make_unique<BildirimBalonu>()), cekmece_(std::make_unique<BildirimCekmecesi>())
{
    sunucu_ = new BildirimSunucusu(this, this);
    denetleyici_ = new CekmeceDenetleyici(this, this);

    connect(balon_.get(), &BildirimBalonu::kapatildi, this, [this](std::uint32_t id, std::uint32_t neden) {
        if (neden == 2)
            bildirim_kapat(id, 2);
        else
            Q_EMIT sunucu_->NotificationClosed(id, neden);
    });
    connect(balon_.get(), &BildirimBalonu::eylem_tiklandi, this, [this](std::uint32_t id, const QString &anahtar) {
        Q_EMIT sunucu_->ActionInvoked(id, anahtar);
    });
    connect(balon_.get(), &BildirimBalonu::cekmece_istendi, this, &BildirimYoneticisi::cekmece_ac);

    connect(cekmece_.get(), &BildirimCekmecesi::kapat_istendi, this, &BildirimYoneticisi::cekmece_kapat);
    connect(cekmece_.get(), &BildirimCekmecesi::bildirim_kapat, this,
            [this](std::uint32_t id) { bildirim_kapat(id, 2); });
    connect(cekmece_.get(), &BildirimCekmecesi::tumunu_temizle, this, [this] { tumunu_temizle(false); });
    connect(cekmece_.get(), &BildirimCekmecesi::eylem_tiklandi, this,
            [this](std::uint32_t id, const QString &anahtar) {
                Q_EMIT sunucu_->ActionInvoked(id, anahtar);
                cekmece_kapat();
            });
    connect(cekmece_.get(), &BildirimCekmecesi::rahatsiz_etme_degisti, this, &BildirimYoneticisi::rahatsiz_etme);

    cekmece_->listeyi_yenile(kutu_.hepsi(), kutu_.rahatsiz_etme());

    if (dbus_bagla) {
        QDBusConnection bus = QDBusConnection::sessionBus();
        if (bus.isConnected()) {
            const bool fdo = bus.registerService(QStringLiteral("org.freedesktop.Notifications"))
                             && bus.registerObject(QStringLiteral("/org/freedesktop/Notifications"), sunucu_,
                                                   QDBusConnection::ExportScriptableSlots
                                                       | QDBusConnection::ExportScriptableSignals);
            const bool ic = bus.registerService(QStringLiteral("tr.org.pardus.mobil.Bildirim"))
                            && bus.registerObject(QStringLiteral("/tr/org/pardus/mobil/Bildirim"), denetleyici_,
                                                  QDBusConnection::ExportScriptableSlots
                                                      | QDBusConnection::ExportScriptableSignals);
            dbus_hazir_ = fdo && ic;

            const QString kilit_ad = QStringLiteral("tr.org.pardus.mobil.Kilit");
            const QString kilit_yol = QStringLiteral("/tr/org/pardus/mobil/Kilit");
            bus.connect(kilit_ad, kilit_yol, kilit_ad, QStringLiteral("KilitDegisti"), this,
                        SLOT(kilit_durumu(bool)));
            QDBusMessage km = QDBusMessage::createMethodCall(kilit_ad, kilit_yol, kilit_ad,
                                                             QStringLiteral("KilitliMi"));
            auto *kw = new QDBusPendingCallWatcher(bus.asyncCall(km, 2000), this);
            bekleyenler_.push_back(kw);
            connect(kw, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *w) {
                bekleyenler_.erase(std::remove(bekleyenler_.begin(), bekleyenler_.end(), w), bekleyenler_.end());
                const QDBusPendingReply<bool> r = *w;
                if (r.isValid())
                    kilit_durumu(r.value());
                w->deleteLater();
            });
        }
    }
}

void BildirimYoneticisi::kilit_durumu(bool durum)
{
    kilitli_ = durum;
    cekmece_->kilitli_ayarla(kilitli_);
    if (kilitli_)
        balon_->gizle_kart();
    cekmece_->listeyi_yenile(kutu_.hepsi(), kutu_.rahatsiz_etme());
}

BildirimYoneticisi::~BildirimYoneticisi() = default;

void BildirimYoneticisi::katmanlari_kur()
{
    const bool b = katman::kur(balon_.get(), katman::Yuzey::Bildirim);
    const bool c = katman::kur(cekmece_.get(), katman::Yuzey::Cekmece);
    katmanli_ = b && c;
    gunluk(QStringLiteral("PARDUSM-BILDIRIM hazır: layer-shell=%1 dbus=%2")
               .arg(katmanli_ ? QStringLiteral("evet") : QStringLiteral("hayır"),
                    dbus_hazir_ ? QStringLiteral("evet") : QStringLiteral("hayır")));
}

std::uint32_t BildirimYoneticisi::bildirim_al(kabuk::bildirim::Bildirim b, std::uint32_t degistir_id)
{
    const std::uint32_t id = kutu_.ekle(std::move(b), degistir_id);
    const auto kayit = kutu_.bul(id);
    if (kayit) {
        gunluk(QStringLiteral("PARDUSM-BILDIRIM alındı: id=%1 uygulama=%2 aciliyet=%3")
                   .arg(id)
                   .arg(QString::fromStdString(kayit->uygulama))
                   .arg(static_cast<int>(kayit->aciliyet)));
        if (kutu_.balon_goster(*kayit) && !cekmece_->isVisible())
            balon_->goster(*kayit, kutu_.zaman_asimi_ms(*kayit), kilitli_);
    }
    cekmece_->listeyi_yenile(kutu_.hepsi(), kutu_.rahatsiz_etme());
    durum_yayinla();
    return id;
}

void BildirimYoneticisi::bildirim_kapat(std::uint32_t kimlik, std::uint32_t neden)
{
    if (balon_->etkin_kimlik() == kimlik)
        balon_->gizle_kart();
    if (kutu_.kapat(kimlik)) {
        cekmece_->listeyi_yenile(kutu_.hepsi(), kutu_.rahatsiz_etme());
        Q_EMIT sunucu_->NotificationClosed(kimlik, neden);
        durum_yayinla();
    }
}

void BildirimYoneticisi::tumunu_temizle(bool kalicilar_dahil)
{
    kutu_.tumunu_temizle(kalicilar_dahil);
    if (kalicilar_dahil)
        balon_->gizle_kart();
    cekmece_->listeyi_yenile(kutu_.hepsi(), kutu_.rahatsiz_etme());
    durum_yayinla();
}

void BildirimYoneticisi::cekmece_ac()
{
    balon_->gizle_kart();
    cekmece_->durumlari_tazele();
    cekmece_->listeyi_yenile(kutu_.hepsi(), kutu_.rahatsiz_etme());
    cekmece_->show();
    gunluk(QStringLiteral("PARDUSM-BILDIRIM çekmece: açık"));
}

void BildirimYoneticisi::cekmece_kapat()
{
    if (!cekmece_->isVisible())
        return;
    cekmece_->hide();
    gunluk(QStringLiteral("PARDUSM-BILDIRIM çekmece: kapalı"));
}

void BildirimYoneticisi::cekmece_degistir()
{
    if (cekmece_->isVisible())
        cekmece_kapat();
    else
        cekmece_ac();
}

void BildirimYoneticisi::rahatsiz_etme(bool acik)
{
    kutu_.rahatsiz_etme(acik);
    if (acik)
        balon_->gizle_kart();
    cekmece_->listeyi_yenile(kutu_.hepsi(), kutu_.rahatsiz_etme());
    durum_yayinla();
}

void BildirimYoneticisi::durum_yayinla()
{
    Q_EMIT denetleyici_->DurumDegisti(static_cast<int>(kutu_.sayi()), kutu_.rahatsiz_etme());
}
