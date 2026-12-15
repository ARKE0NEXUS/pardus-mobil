// Durum çubuğu: üst kenarda saat, ağ ve pil; ayrı süreç (pardusm-kabuk --panel).
// Bilgiyi sistem D-Bus'ından okur: NetworkManager (bağlantı türü ve erişim), UPower (pil).
// Okuma beklemeli yapılmaz: yanıtlar zaman uyumsuz gelir, panel donmaz.
#pragma once

#include <QTimer>
#include <QWidget>

class QDBusPendingCallWatcher;

class Panel : public QWidget
{
    Q_OBJECT

public:
    static constexpr int YUKSEKLIK = 30;  // mantıksal px

    explicit Panel(QWidget *ebeveyn = nullptr);
    void katmanli(bool k) { katmanli_ = k; }

protected:
    void paintEvent(QPaintEvent *) override;
    void showEvent(QShowEvent *olay) override;

private:
    enum class Ag { Bilinmiyor, Yok, Kablolu, Kablosuz, Mobil };

    void yenile();
    void ozellik_iste(const QString &servis, const QString &yol, const QString &arayuz, const QString &ad,
                      void (Panel::*isle)(const QVariant &));
    void ag_turu(const QVariant &v);
    void ag_erisimi(const QVariant &v);
    void pil_var(const QVariant &v);
    void pil_yuzde(const QVariant &v);
    void pil_durumu(const QVariant &v);
    void durum_satiri();

    QTimer zaman_;
    QString saat_;
    Ag ag_ = Ag::Bilinmiyor;
    bool tam_erisim_ = true;
    bool pil_var_ = false;
    double pil_yuzde_ = 0.0;
    bool sarj_ = false;
    bool katmanli_ = false;
    bool ilk_ = true;
};
