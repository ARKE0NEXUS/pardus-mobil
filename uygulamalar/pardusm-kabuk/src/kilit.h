// Kilit ekranı: ayrı süreç (pardusm-kabuk --kilit), "overlay" katmanında, klavyeyi tek
// başına alır. Açılışta kilitli başlar; logind "Lock" sinyali (loginctl lock-session) ve
// güç düğmesinin kısa basışı kilitler, 2 sn basılı tutmak kapatır. PIN (ya da harfli
// parola) PAM ile ayrı iş parçacığında doğrulanır; yanlışta tuşlar yayla sallanır, art arda
// yanlışlarda bekleme süresi katlanır. Süreç çökerse oturum onu yeniden ve KİLİTLİ başlatır.
#pragma once

#include "yay.h"

#include <QAbstractButton>
#include <QDBusUnixFileDescriptor>
#include <QElapsedTimer>
#include <QTimer>
#include <QWidget>

#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

class GucDugmesi;
class QCloseEvent;
class QLabel;
class QLineEdit;

// Yuvarlak tuş: basınca yayla küçülür
class TusDugmesi : public QAbstractButton
{
    Q_OBJECT

public:
    TusDugmesi(const QString &metin, const char *cizim, int cap, QWidget *ebeveyn = nullptr);
    QSize sizeHint() const override { return {cap_, cap_}; }
    void boyutla(int c)
    {
        cap_ = c;
        setFixedSize(c, c);
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override;

private:
    const char *cizim_;
    int cap_;
    kabuk::Yay yay_;
    kabuk::Deger olcek_{1.0, 1.0};
    QTimer zaman_;
    QElapsedTimer saat_;
};

class KilitEkrani : public QWidget
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "tr.org.pardus.mobil.Kilit")

public:
    explicit KilitEkrani(QWidget *ebeveyn = nullptr);
    ~KilitEkrani() override;
    void katmanli(bool k) { katmanli_ = k; }
    bool kilitli() const { return kilitli_; }

public Q_SLOTS:
    void kilitle();
    // logind "Unlock" (loginctl unlock-session): yönetici kilidi açtı
    void disaridan_ac();
    Q_SCRIPTABLE bool KilitliMi() const { return kilitli_; }

Q_SIGNALS:
    Q_SCRIPTABLE void KilitDegisti(bool durum);

protected:
    void paintEvent(QPaintEvent *) override;
    void keyPressEvent(QKeyEvent *olay) override;
    void resizeEvent(QResizeEvent *olay) override;
    void closeEvent(QCloseEvent *olay) override;

private Q_SLOTS:
    void dogrulandi(quint64 deneme_id, bool dogru);

private:
    struct Paylasilan {
        std::mutex kilit;
        KilitEkrani *hedef = nullptr;
    };

    void oturuma_baglan();
    void kilit_ipucu(bool kilitli);
    void tus(QChar c);
    void sil();
    void onayla();
    void ac();
    void pin_temizle();
    void girdi_etkin(bool acik);
    void harf_kipi(bool acik);
    void saati_yaz();
    void mesaj(const QString &m, bool hata = false);
    void ceza_adim();
    void salla();
    void durum_satiri();

    std::shared_ptr<Paylasilan> paylasilan_;
    std::uint64_t deneme_id_ = 0;
    QString pin_;
    bool kilitli_ = false;
    bool bekliyor_ = false;
    bool katmanli_ = false;
    bool harf_ = false;
    int hata_ = 0;
    int ceza_sn_ = 0;
    std::string durum_yolu_;
    QString oturum_;  // logind oturum nesnesinin yolu
    QDBusUnixFileDescriptor guc_engeli_;

    QLabel *saat_ = nullptr;
    QLabel *tarih_ = nullptr;
    QLabel *mesaj_ = nullptr;
    QLabel *harf_etiket_ = nullptr;
    QWidget *noktalar_ = nullptr;
    QWidget *tus_takimi_ = nullptr;
    QLineEdit *parola_ = nullptr;
    GucDugmesi *guc_ = nullptr;
    QTimer saat_zamani_, ceza_zamani_, salla_zamani_;
    QElapsedTimer salla_saati_;
    kabuk::Yay sallanma_{900.0, 0.16};
    kabuk::Deger kayma_;
};
