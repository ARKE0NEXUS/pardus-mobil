// Bildirim sunucusu (org.freedesktop.Notifications 1.2) ve hızlı ayarlar / bildirim
// çekmecesi (K2.01, K2.02, K2.03). Ayrı süreç: pardusm-kabuk --bildirim.
#pragma once

#include "cekirdek/bildirim.h"

#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QVariantMap>
#include <QWidget>

#include <cstdint>
#include <memory>

class QDBusPendingCallWatcher;
class QHBoxLayout;
class QLabel;
class QPushButton;
class QScrollArea;
class QSlider;
class QVBoxLayout;
class BildirimYoneticisi;

// org.freedesktop.Notifications 1.2 D-Bus yüzü
class BildirimSunucusu : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.Notifications")

public:
    explicit BildirimSunucusu(BildirimYoneticisi *yonetici, QObject *ebeveyn = nullptr);

public Q_SLOTS:
    Q_SCRIPTABLE QStringList GetCapabilities() const;
    Q_SCRIPTABLE uint Notify(const QString &app_name, uint replaces_id, const QString &app_icon,
                             const QString &summary, const QString &body, const QStringList &actions,
                             const QVariantMap &hints, int expire_timeout);
    Q_SCRIPTABLE void CloseNotification(uint id);
    Q_SCRIPTABLE QString GetServerInformation(QString &vendor, QString &version, QString &spec_version) const;

Q_SIGNALS:
    Q_SCRIPTABLE void NotificationClosed(uint id, uint reason);
    Q_SCRIPTABLE void ActionInvoked(uint id, const QString &action_key);

private:
    BildirimYoneticisi *yonetici_;
};

// Durum çubuğunun ve testlerin çekmeceyi yönettiği iç D-Bus yüzü
class CekmeceDenetleyici : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "tr.org.pardus.mobil.Bildirim")

public:
    explicit CekmeceDenetleyici(BildirimYoneticisi *yonetici, QObject *ebeveyn = nullptr);

public Q_SLOTS:
    Q_SCRIPTABLE void CekmeceAc();
    Q_SCRIPTABLE void CekmeceKapat();
    Q_SCRIPTABLE void CekmeceDegistir();
    Q_SCRIPTABLE int BildirimSayisi() const;
    Q_SCRIPTABLE bool RahatsizEtme() const;

Q_SIGNALS:
    Q_SCRIPTABLE void DurumDegisti(int sayi, bool rahatsiz_etme);

private:
    BildirimYoneticisi *yonetici_;
};

// Üst kenarda beliren geçici bildirim kartı
class BildirimBalonu : public QWidget
{
    Q_OBJECT

public:
    explicit BildirimBalonu(QWidget *ebeveyn = nullptr);
    void goster(const kabuk::bildirim::Bildirim &b, int sure_ms, bool gizli = false);
    void gizle_kart();
    std::uint32_t etkin_kimlik() const { return kimlik_; }
    QString gorunen_baslik() const;

Q_SIGNALS:
    void kapatildi(std::uint32_t kimlik, std::uint32_t neden);
    void eylem_tiklandi(std::uint32_t kimlik, const QString &anahtar);
    void cekmece_istendi();

protected:
    void paintEvent(QPaintEvent *) override;
    void mouseReleaseEvent(QMouseEvent *olay) override;

private:
    std::uint32_t kimlik_ = 0;
    bool kritik_ = false;
    QLabel *uygulama_ = nullptr;
    QLabel *baslik_ = nullptr;
    QLabel *govde_ = nullptr;
    QHBoxLayout *eylem_satiri_ = nullptr;
    QTimer zaman_;
};

// Hızlı ayarlar ızgarası + parlaklık/ses sürgüleri + bildirim geçmişi çekmecesi
class BildirimCekmecesi : public QWidget
{
    Q_OBJECT

public:
    explicit BildirimCekmecesi(QWidget *ebeveyn = nullptr);
    void listeyi_yenile(const std::vector<kabuk::bildirim::Bildirim> &liste, bool rahatsiz_etme);
    void kilitli_ayarla(bool durum);
    bool kilitli() const { return kilitli_; }
    bool hassas_ayarlar_etkin() const;
    void durumlari_tazele();

Q_SIGNALS:
    void kapat_istendi();
    void bildirim_kapat(std::uint32_t kimlik);
    void tumunu_temizle();
    void eylem_tiklandi(std::uint32_t kimlik, const QString &anahtar);
    void rahatsiz_etme_degisti(bool acik);

protected:
    void paintEvent(QPaintEvent *) override;
    void keyPressEvent(QKeyEvent *olay) override;

private:
    QPushButton *kutu_olustur(const QString &etiket, const QString &erisilebilir_ad);
    void kutu_stili(QPushButton *dugme, bool etkin);
    void wifi_degistir();
    void bluetooth_degistir();
    void ucak_degistir();
    void tema_degistir();
    void fener_degistir();
    void parlaklik_ayarla(int yuzde);
    void ses_ayarla(int yuzde);

    QPushButton *wifi_ = nullptr;
    QPushButton *bt_ = nullptr;
    QPushButton *ucak_ = nullptr;
    QPushButton *rahatsiz_ = nullptr;
    QPushButton *tema_ = nullptr;
    QPushButton *fener_ = nullptr;
    QSlider *parlaklik_ = nullptr;
    QSlider *ses_ = nullptr;
    QLabel *bildirim_baslik_ = nullptr;
    QPushButton *temizle_ = nullptr;
    QWidget *liste_ici_ = nullptr;
    QVBoxLayout *liste_duzen_ = nullptr;
    QScrollArea *kaydirma_ = nullptr;
    QString fener_yolu_;
    QString parlaklik_yolu_;
    int parlaklik_azami_ = 0;
    bool wifi_acik_ = true;
    bool bt_acik_ = false;
    bool ucak_acik_ = false;
    bool rahatsiz_acik_ = false;
    bool karanlik_ = true;
    bool fener_acik_ = false;
    bool kilitli_ = false;
    std::vector<QDBusPendingCallWatcher *> bekleyenler_;
};

// Süreci koordine eden ana yönetici
class BildirimYoneticisi : public QObject
{
    Q_OBJECT

public:
    explicit BildirimYoneticisi(bool dbus_bagla = true, QObject *ebeveyn = nullptr);
    ~BildirimYoneticisi() override;

    void katmanlari_kur();
    std::uint32_t bildirim_al(kabuk::bildirim::Bildirim b, std::uint32_t degistir_id = 0);
    void bildirim_kapat(std::uint32_t kimlik, std::uint32_t neden);
    void tumunu_temizle(bool kalicilar_dahil = false);
    void cekmece_ac();
    void cekmece_kapat();
    void cekmece_degistir();
    void rahatsiz_etme(bool acik);

    const kabuk::bildirim::BildirimKutusu &kutu() const { return kutu_; }
    BildirimBalonu *balon() const { return balon_.get(); }
    BildirimCekmecesi *cekmece() const { return cekmece_.get(); }
    bool katmanli() const { return katmanli_; }
    bool dbus_hazir() const { return dbus_hazir_; }
    bool kilitli() const { return kilitli_; }

public Q_SLOTS:
    void kilit_durumu(bool durum);

private:
    void durum_yayinla();

    kabuk::bildirim::BildirimKutusu kutu_;
    BildirimSunucusu *sunucu_ = nullptr;
    CekmeceDenetleyici *denetleyici_ = nullptr;
    std::unique_ptr<BildirimBalonu> balon_;
    std::unique_ptr<BildirimCekmecesi> cekmece_;
    std::vector<QDBusPendingCallWatcher *> bekleyenler_;
    bool katmanli_ = false;
    bool dbus_hazir_ = false;
    bool kilitli_ = false;
};
