// Durum çubuğu: üst kenarda saat, ağ ve pil; ayrı süreç (pardusm-kabuk --panel).
// Bilgiyi sistem D-Bus'ından okur: NetworkManager (bağlantı türü ve erişim), UPower (pil).
// Okuma beklemeli yapılmaz: yanıtlar zaman uyumsuz gelir, panel donmaz.
#pragma once

#include <QTimer>
#include <QWidget>

#include <vector>

class QDBusPendingCallWatcher;
class QMouseEvent;

class Panel : public QWidget
{
    Q_OBJECT

public:
    static constexpr int YUKSEKLIK = 30;  // mantıksal px

    explicit Panel(QWidget *ebeveyn = nullptr);
    void katmanli(bool k) { katmanli_ = k; }
    int bildirim_sayisi() const { return bildirim_sayisi_; }
    bool rahatsiz_etme() const { return rahatsiz_etme_; }

public Q_SLOTS:
    void bildirim_durumu(int sayi, bool sessiz);

protected:
    bool event(QEvent *olay) override;
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *olay) override;
    void mouseReleaseEvent(QMouseEvent *olay) override;
    void showEvent(QShowEvent *olay) override;

private:
    enum class Ag { Bilinmiyor, Yok, Kablolu, Kablosuz, Mobil };

    void yenile();
    void bildirim_bagla();
    void cekmece_degistir();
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
    std::vector<QDBusPendingCallWatcher *> bekleyenler_;
    Ag ag_ = Ag::Bilinmiyor;
    bool tam_erisim_ = true;
    bool pil_var_ = false;
    double pil_yuzde_ = 0.0;
    bool sarj_ = false;
    int bildirim_sayisi_ = 0;
    bool rahatsiz_etme_ = false;
    bool basili_ = false;
    bool katmanli_ = false;
    bool ilk_ = true;
};
